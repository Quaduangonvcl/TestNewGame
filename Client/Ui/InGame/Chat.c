// Copyright (C) 2024 Paul Johnson
// Copyright (C) 2024-2025 Maxim Nesterov

// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU Affero General Public License as
// published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version.

// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU Affero General Public License for more details.

// You should have received a copy of the GNU Affero General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.

#include <Client/Ui/Ui.h>

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include <Client/Game.h>
#include <Client/InputData.h>
#include <Client/Simulation.h>
#include <Client/Socket.h>
#include <Client/Ui/Engine.h>
#include <Shared/Bitset.h>
#include <Shared/pb.h>
#include <ctype.h>
#include <Shared/StaticData.h>
#include <Client/DOM.h>

static uint8_t min_level_to_chat = 0;
static struct rr_ui_element *chat_log_scroll = NULL;
static struct rr_ui_element *chat_rows[CHAT_MAX_MESSAGES];

static void add_online_player_suggestions(struct rr_game *game,
                                          const char *partial, int plen);

static uint8_t chat_row_should_show(struct rr_ui_element *this,
                                    struct rr_game *game)
{
    for (uint8_t i = 0; i < CHAT_MAX_MESSAGES; ++i)
        if (chat_rows[i] == this)
            return game->chat.messages[i].text[0] != 0;
    return 1;
}

static int str_nicmp(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++)
    {
        if (a[i] == 0 || b[i] == 0) return a[i] - b[i];
        int ca = tolower((unsigned char)a[i]);
        int cb = tolower((unsigned char)b[i]);
        if (ca != cb) return ca - cb;
    }
    return 0;
}

static void compute_chat_suggestions(struct rr_game *game, int cursor_pos)
{
    game->chat.suggestion_count = 0;
    game->chat.selected_suggestion = 0;
    memset(game->chat.suggestion_has_id, 0, CHAT_MAX_SUGGESTIONS);
    char *text = game->chat.sending;
    if (text[0] != '/') return;

    int text_len = strlen(text);
    if (cursor_pos < 1 || cursor_pos > text_len)
        cursor_pos = text_len;

    char *active_end = text + cursor_pos;
    int spaces = 0;
    for (char *p = text + 1; p < active_end; p++)
        if (*p == ' ') spaces++;

    char cmd[32] = {0};
    if (spaces == 0)
    {
        int len = active_end - (text + 1);
        if (len < 0) len = 0;
        if (len > 31) len = 31;
        strncpy(cmd, text + 1, len);
        cmd[len] = 0;
    }
    else
    {
        char *space = strchr(text + 1, ' ');
        int len;
        if (space == NULL || space >= active_end)
        {
            len = active_end - (text + 1);
            if (len < 0) len = 0;
        }
        else
        {
            len = space - (text + 1);
        }
        if (len > 31) len = 31;
        strncpy(cmd, text + 1, len);
        cmd[len] = 0;
    }

    static const char *all_cmds[] = {"admin", "login", "logout", "give", "summon",
        "kill", "speed", "fov", "flags", "lv", "allpetal", "wave", "tp", "help"};
    int cmd_count = 14;

    if (spaces == 0)
    {
        int cmd_len = strlen(cmd);
        for (int i = 0; i < cmd_count && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
        {
            if (strncmp(cmd, all_cmds[i], cmd_len) == 0)
            {
                snprintf(game->chat.suggestions[game->chat.suggestion_count], 64, "%s", all_cmds[i]);
                game->chat.suggestion_count++;
            }
        }
        return;
    }

    char *rest = strchr(text + 1, ' ') + 1;
    int arg_spaces = 0;
    char *word_start = rest;
    for (char *p = rest; p < active_end; p++)
        if (*p == ' ') { arg_spaces++; word_start = p + 1; }

    char partial[32] = {0};
    int plen = active_end - word_start;
    if (plen > 31) plen = 31;
    strncpy(partial, word_start, plen);
    partial[plen] = 0;

    if (strcmp(cmd, "give") == 0)
    {
        if (arg_spaces == 0)
        {
            for (uint8_t i = 1; i < rr_petal_id_max && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
            {
                char label[16];
                snprintf(label, 16, "%d", i);
                if (plen == 0 || strncmp(label, partial, plen) == 0 ||
                    str_nicmp(RR_PETAL_NAMES[i], partial, plen) == 0)
                {
                    uint8_t idx = game->chat.suggestion_count;
                    snprintf(game->chat.suggestions[idx], 64, "%s (%d)", RR_PETAL_NAMES[i], i);
                    game->chat.suggestion_has_id[idx] = 1;
                    game->chat.suggestion_ids[idx] = i;
                    game->chat.suggestion_count++;
                }
            }
        }
        else if (arg_spaces == 1)
        {
            for (uint8_t i = 0; i < rr_rarity_id_max && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
            {
                char label[16];
                snprintf(label, 16, "%d", i);
                if (plen == 0 || strncmp(label, partial, plen) == 0 ||
                    str_nicmp(RR_RARITY_NAMES[i], partial, plen) == 0 ||
                    (i == rr_rarity_id_supernova && str_nicmp("sv", partial, plen) == 0))
                {
                    uint8_t idx = game->chat.suggestion_count;
                    // FIX: doi "%d (%s)" (id truoc) thanh "%s (%d)" (ten
                    // truoc), dong bo voi petal/mob ben tren. insert_chat_suggestion
                    // luon lay phan chu TRUOC dau '(' de chen vao chat, nen
                    // doi thu tu nay se khien click gui ten rarity (vd
                    // "Legendary") thay vi so id (vd "3").
                    snprintf(game->chat.suggestions[idx], 64, "%s (%d)", RR_RARITY_NAMES[i], i);
                    game->chat.suggestion_has_id[idx] = 1;
                    game->chat.suggestion_ids[idx] = i;
                    game->chat.suggestion_count++;
                }
            }
        }
        else
        {
            static const char *counts[] = {"1", "10", "100", "999"};
            for (int i = 0; i < 4 && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
            {
                if (plen == 0 || strncmp(counts[i], partial, plen) == 0)
                {
                    strcpy(game->chat.suggestions[game->chat.suggestion_count], counts[i]);
                    game->chat.suggestion_count++;
                }
            }
        }
    }
    else if (strcmp(cmd, "summon") == 0)
    {
        uint8_t max_mob = rr_mob_id_max;
        if (arg_spaces == 0)
        {
            for (uint8_t i = 0; i < max_mob && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
            {
                char label[16];
                snprintf(label, 16, "%d", i);
                if (plen == 0 || strncmp(label, partial, plen) == 0 ||
                    str_nicmp(RR_MOB_NAMES[i], partial, plen) == 0)
                {
                    uint8_t idx = game->chat.suggestion_count;
                    snprintf(game->chat.suggestions[idx], 64, "%s (%d)", RR_MOB_NAMES[i], i);
                    game->chat.suggestion_has_id[idx] = 1;
                    game->chat.suggestion_ids[idx] = i;
                    game->chat.suggestion_count++;
                }
            }
        }
        else if (arg_spaces == 1)
        {
            for (uint8_t i = 0; i < rr_rarity_id_max && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
            {
                char label[16];
                snprintf(label, 16, "%d", i);
                if (plen == 0 || strncmp(label, partial, plen) == 0 ||
                    str_nicmp(RR_RARITY_NAMES[i], partial, plen) == 0 ||
                    (i == rr_rarity_id_supernova && str_nicmp("sv", partial, plen) == 0))
                {
                    uint8_t idx = game->chat.suggestion_count;
                    // FIX: giong /give, doi sang "%s (%d)" de click chen
                    // ten rarity thay vi so id.
                    snprintf(game->chat.suggestions[idx], 64, "%s (%d)", RR_RARITY_NAMES[i], i);
                    game->chat.suggestion_has_id[idx] = 1;
                    game->chat.suggestion_ids[idx] = i;
                    game->chat.suggestion_count++;
                }
            }
        }
        else
        {
            static const char *counts[] = {"1", "10", "100"};
            for (int i = 0; i < 3 && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
            {
                if (plen == 0 || strncmp(counts[i], partial, plen) == 0)
                {
                    strcpy(game->chat.suggestions[game->chat.suggestion_count], counts[i]);
                    game->chat.suggestion_count++;
                }
            }
        }
    }
    else if (strcmp(cmd, "kill") == 0)
    {
        if (arg_spaces == 0)
        {
            if (plen == 0 || strncmp("all", partial, plen) == 0)
            {
                strcpy(game->chat.suggestions[game->chat.suggestion_count], "all");
                game->chat.suggestion_count++;
            }
        }
        else if (arg_spaces == 1)
        {
            static const char *kill_targets[] = {"mobs", "player"};
            for (int i = 0; i < 2 && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
            {
                if (plen == 0 || strncmp(kill_targets[i], partial, plen) == 0)
                {
                    strcpy(game->chat.suggestions[game->chat.suggestion_count], kill_targets[i]);
                    game->chat.suggestion_count++;
                }
            }
        }
        add_online_player_suggestions(game, partial, plen);
    }
    else if (strcmp(cmd, "speed") == 0 || strcmp(cmd, "fov") == 0)
    {
        if (arg_spaces == 0)
        {
            static const char *vals[] = {"0", "25", "50", "75", "100"};
            for (int i = 0; i < 5 && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
            {
                if (plen == 0 || strncmp(vals[i], partial, plen) == 0)
                {
                    strcpy(game->chat.suggestions[game->chat.suggestion_count], vals[i]);
                    game->chat.suggestion_count++;
                }
            }
        }
    }
    else if (strcmp(cmd, "flags") == 0)
    {
        if (arg_spaces == 0)
        {
            static const char *flag_names[] = {"all", "invisible", "invulnerable", "no_aggro",
                                               "no_wall_collision", "no_collision", "no_grid_influence"};
            for (int i = 0; i < 7 && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
            {
                if (plen == 0 || strncmp(flag_names[i], partial, plen) == 0)
                {
                    strcpy(game->chat.suggestions[game->chat.suggestion_count], flag_names[i]);
                    game->chat.suggestion_count++;
                }
            }
        }
        else if (arg_spaces == 1)
        {
            static const char *tf[] = {"true", "false"};
            for (int i = 0; i < 2 && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
            {
                if (plen == 0 || strncmp(tf[i], partial, plen) == 0)
                {
                    strcpy(game->chat.suggestions[game->chat.suggestion_count], tf[i]);
                    game->chat.suggestion_count++;
                }
            }
        }
    }
    else if (strcmp(cmd, "lv") == 0)
    {
        if (arg_spaces == 0)
        {
            static const char *lv_vals[] = {"1", "5", "10", "15", "20"};
            for (int i = 0; i < 5 && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
            {
                if (plen == 0 || strncmp(lv_vals[i], partial, plen) == 0)
                {
                    strcpy(game->chat.suggestions[game->chat.suggestion_count], lv_vals[i]);
                    game->chat.suggestion_count++;
                }
            }
        }
    }
    else if (strcmp(cmd, "wave") == 0)
    {
        if (arg_spaces == 0)
        {
            static const char *spec_vals[] = {"spec"};
            for (int i = 0; i < 1 && game->chat.suggestion_count < CHAT_MAX_SUGGESTIONS; i++)
            {
                strcpy(game->chat.suggestions[game->chat.suggestion_count], spec_vals[i]);
                game->chat.suggestion_count++;
            }
        }
    }
    else if (strcmp(cmd, "tp") == 0)
    {
        if (arg_spaces == 0)
        {
            if (plen == 0 || strncmp("all", partial, plen) == 0)
            {
                strcpy(game->chat.suggestions[game->chat.suggestion_count], "all");
                game->chat.suggestion_count++;
            }
        }
        add_online_player_suggestions(game, partial, plen);
    }
    else if (strcmp(cmd, "help") == 0)
    {
        if (arg_spaces == 0)
        {
            strcpy(game->chat.suggestions[0], "(lists all commands)");
            game->chat.suggestion_count = 1;
        }
    }
}

static void add_online_player_suggestions(struct rr_game *game,
                                          const char *partial, int plen)
{
    if (game->chat.suggestion_count >= CHAT_MAX_SUGGESTIONS)
        return;
    for (uint8_t m = 0; m < CHAT_MAX_MESSAGES; ++m)
    {
        char *p = strstr(game->chat.messages[m].text, "online: ");
        if (!p)
            continue;
        p += 8;
        while (*p)
        {
            while (*p == ' ')
                p++;
            if (*p == 0)
                break;
            char name[32];
            int i = 0;
            while (*p && *p != ' ' && i < 31)
                name[i++] = *p++;
            name[i] = 0;
            if (i == 0)
                continue;
            if (plen == 0 || strncmp(name, partial, plen) == 0 ||
                str_nicmp(name, partial, plen) == 0)
            {
                if (game->chat.suggestion_count >= CHAT_MAX_SUGGESTIONS)
                    return;
                snprintf(game->chat.suggestions[game->chat.suggestion_count],
                         64, "%s", name);
                game->chat.suggestion_count++;
            }
        }
    }
}

static void insert_chat_suggestion(struct rr_game *game)
{
    if (game->chat.suggestion_count == 0) return;
    if (game->chat.selected_suggestion >= game->chat.suggestion_count) return;
    uint8_t sel = game->chat.selected_suggestion;
    char insert_val[64] = {0};
    char *sug = game->chat.suggestions[sel];
    char *paren = strchr(sug, '(');
    if (paren)
    {
        size_t len = paren - sug;
        while (len > 0 && sug[len - 1] == ' ') len--;
        if (len > 15) len = 15;
        strncpy(insert_val, sug, len);
        insert_val[len] = 0;
    }
    else
        strncpy(insert_val, sug, 63);

    // FIX: mot so goi y (vd dong ghi chu "(lists all commands)" cua /help)
    // bat dau ngay bang dau '(' -> len o tren = 0 -> insert_val rong ->
    // chen chuoi rong se xoa mat lenh dang go cua nguoi choi. Truong hop
    // nay fallback ve dung nguyen ca chuoi goi y.
    if (insert_val[0] == 0)
        strncpy(insert_val, sug, 63);

    char new_text[128] = {0};
    char *text = game->chat.sending;
    char *space = strrchr(text, ' ');
    if (space == NULL)
    {
        new_text[0] = '/';
        strcpy(new_text + 1, insert_val);
        strcat(new_text, " ");
    }
    else
    {
        size_t plen = space - text + 1;
        strncpy(new_text, text, plen);
        new_text[plen] = 0;
        strcat(new_text, insert_val);
        strcat(new_text, " ");
    }
    // FIX: game->chat.sending gioi han thuc su la 64 ky tu (xem
    // rr_ui_text_input_init(200, 18, game->chat.sending, 64, ...) va
    // proto_bug_write_string(&encoder, game->chat.sending, 64, "chat")
    // khi gui len server), trong khi new_text la buffer 128 byte. strcpy
    // khong kiem tra do dai -> neu chuoi ghep ra dai hon 63 ky tu se tran
    // bo dem, de ghi de len cac field ke tiep trong struct game->chat
    // (suggestions, history...) hoac lam crash client. Gioi han do dai
    // truoc khi copy vao sending.
    strncpy(game->chat.sending, new_text, 63);
    game->chat.sending[63] = 0;
    rr_dom_set_text("_0x4523", game->chat.sending);
    uint32_t new_cursor = strlen(game->chat.sending);
    rr_dom_set_selection_start("_0x4523", new_cursor);
    rr_dom_focus("_0x4523");
}

static void chat_bar_on_event(struct rr_ui_element *this, struct rr_game *game)
{
    if ((game->input_data->mouse_buttons_up_this_tick & 1) &&
        level_from_xp(game->cache.experience) >= min_level_to_chat)
    {
        game->chat.chat_active = 1;
        game->menu_open = 0;
    }
    if (game->chat.chat_active == 0)
        game->cursor = rr_game_cursor_pointer;
}

static void chat_bar_render(struct rr_ui_element *this, struct rr_game *game)
{
    struct rr_renderer *renderer = game->renderer;
    if (!game->chat.chat_active || game->chat.suggestion_count == 0)
        return;

    if (game->chat.selected_suggestion >= game->chat.suggestion_count)
        game->chat.selected_suggestion = 0;

    float row_h = 20;
    float pad = 2;

    float total_h = game->chat.suggestion_count * row_h;

    float sx = this->abs_x - this->abs_width / 2;
    float sy = this->abs_y - this->abs_height / 2 - total_h - pad;

    // Tinh vi tri chuot 1 lan truoc vong lap (dung chung cho highlight va
    // click), thay vi tinh lai trong than vong lap nhu ban cu.
    // FIX: ham nay ve truc tiep bang this->abs_x/abs_y/abs_width/abs_height
    // ma KHONG goi rr_renderer_scale(renderer, renderer->scale) truoc do
    // (khac chat_line_on_render co goi) -> chung to abs_x/abs_y da la toa
    // do pixel TUYET DOI cuoi cung tren canvas roi. Ban cu lai chia them
    // mouse_x/mouse_y cho renderer->scale truoc khi so sanh, dua chuot ve
    // MOT HE DON VI KHAC voi abs_x/abs_y -> sai lech tang dan theo khoang
    // cach toi goc toa do, dung nhu trieu chung "tro vao 1 o, no sang o
    // khac ben duoi". Bo phep chia nay, dung thang toa do chuot goc.
    float mx = game->input_data->mouse_x;
    float my = game->input_data->mouse_y;

    for (uint8_t i = 0; i < game->chat.suggestion_count; i++)
    {
        float box_y = sy + i * row_h;
        uint8_t hovered = mx >= sx && mx <= sx + this->abs_width &&
                          my >= box_y && my <= box_y + row_h;

        // FIX: ban cu chi doi mau theo selected_suggestion (dieu khien boi
        // phim Tab/mui ten), ren-hover chuot khong lam gi ca nen di chuot
        // qua khong thay doi mau. Gio hover toi dong nao thi cap nhat
        // selected_suggestion NGAY truoc khi ve mau, nen dong dang hover se
        // doi mau tuc thi, dung y ban muon.
        if (hovered)
            game->chat.selected_suggestion = i;

        uint32_t bg = (i == game->chat.selected_suggestion) ? 0x404040ff : 0xb3232323;

        rr_renderer_set_fill(renderer, bg);
        rr_renderer_begin_path(renderer);
        rr_renderer_rect(renderer, -this->abs_width / 2, -this->abs_height / 2 - total_h - pad + i * row_h,
            this->abs_width, row_h);
        rr_renderer_fill(renderer);

        rr_renderer_set_fill(renderer, 0xffffffff);
        rr_renderer_set_text_align(renderer, 0);
        rr_renderer_set_text_baseline(renderer, 1);
        rr_renderer_set_text_size(renderer, 14);
        rr_renderer_fill_text(renderer, game->chat.suggestions[i],
            -this->abs_width / 2 + 4, -this->abs_height / 2 - total_h - pad + i * row_h + row_h / 2);

        if (hovered)
        {
            game->cursor = rr_game_cursor_pointer;
            if (game->input_data->mouse_buttons_up_this_tick & 1)
            {
                insert_chat_suggestion(game);
                // Reset + thoat ngay sau khi chen, tranh vong lap xu ly
                // them cac dong con lai voi danh sach goi y da cu (giong
                // nhanh phim Tab da lam).
                game->chat.suggestion_count = 0;
                return;
            }
        }
    }
}

static void chat_bar_animate(struct rr_ui_element *this, struct rr_game *game)
{
    rr_ui_default_animate(this, game);
    if (level_from_xp(game->cache.experience) < min_level_to_chat)
        game->chat.chat_active = 0;
    this->fill = 0x80000000;
    if (!game->chat.chat_active)
        game->chat.suggestion_count = 0;

    if (chat_log_scroll != NULL)
    {
        if (game->input_data->scroll_delta != 0 &&
            rr_ui_mouse_over(this, game))
        {
            game->chat.chat_follow_bottom = 0;
            rr_ui_scroll_container_scroll(chat_log_scroll,
                game->input_data->scroll_delta * 1.2);
        }
        if (game->chat.chat_follow_bottom)
        {
            rr_ui_scroll_container_scroll_to_bottom(chat_log_scroll);
            game->chat.chat_follow_bottom = 0;
        }
    }

    uint8_t error = 0;
    if (game->chat.chat_active)
    {
        int cursor_pos = rr_dom_get_selection_start("_0x4523");

        if (game->chat.sending[0] == '/')
        {
            compute_chat_suggestions(game, cursor_pos);

            if (game->chat.suggestion_count == 0)
                error = 1;

            if (rr_bitset_get_bit(game->input_data->keys_pressed_this_tick, 9))
            {
                if (game->chat.suggestion_count > 0)
                {
                    insert_chat_suggestion(game);
                    game->chat.suggestion_count = 0;
                }
            }
            if (rr_bitset_get_bit(game->input_data->keys_pressed_this_tick, 27))
            {
                game->chat.suggestion_count = 0;
            }
        }
        else
        {
            game->chat.suggestion_count = 0;
        }
        if (rr_bitset_get_bit(game->input_data->keys_pressed_this_tick, 38))
        {
            if (game->chat.suggestion_count > 0)
            {
                game->chat.selected_suggestion = (game->chat.selected_suggestion == 0) ?
                    game->chat.suggestion_count - 1 : game->chat.selected_suggestion - 1;
            }
            else if (game->chat.history_count > 0)
            {
                if (game->chat.history_cursor == game->chat.history_count)
                    strcpy(game->chat.history_saved, game->chat.sending);
                if (game->chat.history_cursor > 0)
                {
                    game->chat.history_cursor--;
                    strcpy(game->chat.sending, game->chat.history[game->chat.history_cursor]);
                    rr_dom_set_text("_0x4523", game->chat.sending);
                    uint32_t nc = (uint32_t)strlen(game->chat.sending);
                    rr_dom_set_selection_start("_0x4523", nc);
                }
            }
        }
        if (rr_bitset_get_bit(game->input_data->keys_pressed_this_tick, 40))
        {
            if (game->chat.suggestion_count > 0)
            {
                game->chat.selected_suggestion = (game->chat.selected_suggestion + 1) %
                    game->chat.suggestion_count;
            }
            else if (game->chat.history_cursor < game->chat.history_count)
            {
                game->chat.history_cursor++;
                if (game->chat.history_cursor == game->chat.history_count)
                    strcpy(game->chat.sending, game->chat.history_saved);
                else
                    strcpy(game->chat.sending, game->chat.history[game->chat.history_cursor]);
                rr_dom_set_text("_0x4523", game->chat.sending);
                uint32_t nc = (uint32_t)strlen(game->chat.sending);
                rr_dom_set_selection_start("_0x4523", nc);
            }
        }
    }

    if (error)
        rr_dom_set_style("_0x4523", "color", "#ff4444");
    else
        rr_dom_set_style("_0x4523", "color", "");

    if (rr_bitset_get_bit(game->input_data->keys_pressed_this_tick, 13) &&
        level_from_xp(game->cache.experience) >= min_level_to_chat)
    {
        if (game->chat.chat_active)
        {
            if (game->chat.sending[0] != 0)
            {
                uint8_t hc = game->chat.history_count;
                if (hc < 15)
                {
                    strcpy(game->chat.history[hc], game->chat.sending);
                    game->chat.history_count++;
                }
                else
                {
                    for (uint8_t i = 0; i < 14; i++)
                        strcpy(game->chat.history[i], game->chat.history[i + 1]);
                    strcpy(game->chat.history[14], game->chat.sending);
                }
                game->chat.history_cursor = game->chat.history_count;

                struct proto_bug encoder;
                proto_bug_init(&encoder, RR_OUTGOING_PACKET);
                proto_bug_write_uint8(&encoder, game->socket.quick_verification, "qv");
                proto_bug_write_uint8(&encoder, rr_serverbound_chat, "header");
                proto_bug_write_string(&encoder, game->chat.sending, 64, "chat");
                rr_websocket_send(&game->socket, encoder.current - encoder.start);
            }
            memset(game->chat.sending, 0, sizeof game->chat.sending);
            rr_dom_set_text("_0x4523", "");
            game->chat.suggestion_count = 0;
        }
        else
            game->menu_open = 0;
        game->chat.chat_active ^= 1;
    }
    if (game->menu_open != 0)
        game->chat.chat_active = 0;
    if (game->chat.chat_active)
        rr_dom_focus("_0x4523");
    else
        rr_dom_blur("_0x4523");
};

static uint8_t chat_bar_choose(struct rr_ui_element *this, struct rr_game *game)
{
    if (level_from_xp(game->cache.experience) < min_level_to_chat)
        return 2;
    return !(game->chat.chat_active || game->chat.sending[0]);
}

static uint8_t chat_should_show(struct rr_ui_element *this,
                                struct rr_game *game)
{
    uint8_t r = game->simulation_ready &&
                !game->cache.disable_chat &&
                !game->cache.hide_ui &&
                game->menu_open != rr_game_menu_inventory &&
                game->menu_open != rr_game_menu_gallery &&
                game->menu_open != rr_game_menu_crafting;
    if (!r)
        game->chat.chat_active = 0;
    return r;
}

#define CHAT_LINE_LENGTH 36
#define CHAT_MAX_LINES 28

struct rr_ui_chat_line
{
    struct rr_game_chat_message *message;
    uint8_t line;
    char buf[CHAT_LINE_LENGTH + 1];
};

static size_t chat_line_wrap_end(char const *text, size_t start, size_t len)
{
    size_t end = start + CHAT_LINE_LENGTH;
    if (end > len)
        return len;
    for (size_t i = end; i > start; --i)
        if (text[i] == ' ')
        {
            end = i;
            break;
        }
    return end;
}

static size_t chat_line_start(char const *text, size_t line, size_t len)
{
    size_t start = 0;
    for (size_t l = 0; l < line; ++l)
        start = chat_line_wrap_end(text, start, len) + 1;
    return start;
}

static void chat_line_on_render(struct rr_ui_element *this,
                                struct rr_game *game)
{
    struct rr_ui_chat_line *meta = this->data;
    char const *text = meta->message->text;
    size_t len = strlen(text);
    size_t start = chat_line_start(text, meta->line, len);
    if (start >= len)
        return;
    size_t end = chat_line_wrap_end(text, start, len);
    memcpy(meta->buf, text + start, end - start);
    meta->buf[end - start] = 0;
    this->fill = meta->message->type == 1 ? 0xffffdd00 : 0xffffffff;
    struct rr_renderer *renderer = game->renderer;
    rr_renderer_scale(renderer, renderer->scale);
    this->abs_width = this->width =
        rr_renderer_get_text_size(meta->buf) * this->height;
    rr_renderer_set_text_baseline(renderer, 1);
    rr_renderer_set_text_align(renderer, 1);
    rr_renderer_set_fill(renderer, this->fill);
    rr_renderer_set_stroke(renderer, 0xff222222);
    rr_renderer_set_text_size(renderer, this->height);
    rr_renderer_set_line_width(renderer, this->height * 0.12);
    rr_renderer_stroke_text(renderer, meta->buf, 0, 0);
    rr_renderer_fill_text(renderer, meta->buf, 0, 0);
}

static uint8_t chat_line_should_show(struct rr_ui_element *this,
                                     struct rr_game *game)
{
    struct rr_ui_chat_line *meta = this->data;
    char const *text = meta->message->text;
    return chat_line_start(text, meta->line, strlen(text)) <
           strlen(text);
}

static struct rr_ui_element *rr_ui_chat_text_init(struct rr_game_chat_message
*message)
{
    struct rr_ui_element *col =
        rr_ui_set_justify(
            rr_ui_v_container_init(rr_ui_container_init(), 0, 2, NULL), -1,
            -1);
    for (uint8_t line = 0; line < CHAT_MAX_LINES; ++line)
    {
        struct rr_ui_element *el = rr_ui_element_init();
        struct rr_ui_chat_line *meta = malloc(sizeof *meta);
        meta->message = message;
        meta->line = line;
        el->data = meta;
        el->abs_height = el->height = 16;
        el->abs_width = el->width = 50;
        el->on_render = chat_line_on_render;
        el->should_show = chat_line_should_show;
        rr_ui_container_add_element(
            col,
            rr_ui_set_justify(
                rr_ui_h_container_init(rr_ui_container_init(), 0, 10, el, NULL),
                -1, -1));
    }
    return col;
}

struct rr_ui_element *rr_ui_message_box_init(struct rr_game *game)
{
    struct rr_ui_element *messages =
        rr_ui_v_container_init(rr_ui_container_init(), 0, 10, NULL);
    for (uint8_t i = 0; i < CHAT_MAX_MESSAGES; ++i)
    {
        struct rr_ui_element *row =
            rr_ui_chat_text_init(&game->chat.messages[i]);
        chat_rows[i] = row;
        row->should_show = chat_row_should_show;
        rr_ui_container_add_element(messages, row);
    }
    return messages;
}

struct rr_ui_element *rr_ui_chat_bar_init(struct rr_game *game)
{
    struct rr_ui_element *input = rr_ui_text_input_init(200, 18, game->chat.sending, 64, "_0x4523");
    struct rr_ui_element *text1 = rr_ui_text_init("Press [Enter] or click here to chat", 14, 0xffffffff);
    char *buf = malloc((sizeof *buf) * 24);
    sprintf(buf, "Reach level %u to chat", min_level_to_chat);
    struct rr_ui_element *text2 = rr_ui_text_init(buf, 14, 0xffffffff);
    struct rr_ui_element *inner = rr_ui_multi_choose_element_init(
        chat_bar_choose,
        rr_ui_flex_container_init(
            rr_ui_text_init("[Global]", 14, 0xffffffff),
            input,
            10
        ),
        text1,
        text2,
        NULL
    );
    inner->prevent_on_event = 1;
    struct rr_ui_element *this = rr_ui_set_background(
        rr_ui_h_container_init(rr_ui_container_init(), 10, 0, inner, NULL),
    0x80000000);
    this->animate = chat_bar_animate;
    this->on_event = chat_bar_on_event;
    this->on_secondary_render = chat_bar_render;
    struct rr_ui_element *messages = rr_ui_message_box_init(game);
    messages->prevent_on_event = 1;
    chat_log_scroll = rr_ui_scroll_container_init(messages, 290);
    struct rr_ui_element *chat = rr_ui_v_container_init(rr_ui_container_init(), 10, 10,
        rr_ui_set_justify(chat_log_scroll, -1, -1),
        rr_ui_set_justify(this, -1, -1),
        NULL
    );
    chat->pass_on_event = 1;
    chat->should_show = chat_should_show;
    game->chat.chat_follow_bottom = 1;
    return chat;
}