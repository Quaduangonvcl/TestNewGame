#include <Client/Ui/Ui.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Client/Assets/RenderFunctions.h>
#include <Client/Game.h>
#include <Client/InputData.h>
#include <Client/Renderer/Renderer.h>
#include <Client/Simulation.h>
#include <Client/Ui/Engine.h>
#include <Shared/StaticData.h>
#include <Shared/Utilities.h>

#define RR_WAVE_MOB_ICON_SIZE 60
// Sub-icon (rarity thap hon, nam duoi icon chinh) gio bang icon chinh, khong con size rieng nua
#define RR_WAVE_SUB_ICON_SIZE 55
#define RR_WAVE_MOB_H_SPACING -8 // khoang cach ngang giua 2 nhom mob khac loai
#define RR_WAVE_MOB_V_SPACING -12 // khoang cach doc giua cac rarity TRONG CUNG 1 nhom mob (overlap co chu dich)
#define RR_WAVE_ROW_GAP 6 // khoang cach DUONG giua 2 HANG khac nhau (KHONG dung chung voi V_SPACING)
// FIX: truoc gioi han 8 cot lam mob thu 9, 10... bi day xuong hang 2 du con du cho ngang (xem anh bug).
// Tang len 16 de 1 hang chua duoc nhieu mob hon truoc khi phai xuong hang moi.
#define RR_WAVE_MOB_COLS 16

struct mob_rarity_entry
{
    uint8_t rarity;
    uint32_t count;
};

struct mob_group
{
    uint8_t id;
    struct mob_rarity_entry rarities[rr_rarity_id_max];
    uint8_t rarity_count;
    uint32_t total_count;
};

static int group_sort(const void *a, const void *b)
{
    const struct mob_group *ea = a, *eb = b;
    uint8_t ha = ea->rarity_count ? ea->rarities[0].rarity : 0;
    uint8_t hb = eb->rarity_count ? eb->rarities[0].rarity : 0;
    if (ha != hb) return hb - ha;
    return (int)ea->id - (int)eb->id;
}

static uint8_t wave_timer_should_show(struct rr_ui_element *this,
                                       struct rr_game *game)
{
    return game->squad.squad_is_wave && game->simulation_ready &&
           game->squad.wave_state != rr_wave_state_lobby;
}

static void draw_mob_icon(struct rr_renderer *renderer, uint8_t id,
                           uint8_t rarity, float size)
{
    rr_renderer_scale(renderer, size / 60 * renderer->scale);
    rr_renderer_draw_background(renderer, rarity, 1);
    float mob_radius = RR_MOB_DATA[id].radius;
    float scale = 0.65f * 25.0f / (mob_radius > 25 ? mob_radius : 25);
    rr_renderer_scale(renderer, scale);
    rr_renderer_rotate(renderer, -0.78539816339f);
    rr_renderer_draw_mob(renderer, id, 0, 0, 1);
    if (id == rr_mob_id_house_centipede)
    {
        rr_renderer_translate(renderer, -2 * RR_MOB_DATA[id].radius, 0);
        rr_renderer_draw_mob(renderer, id, 0, 0, 1 | 4);
    }
}

static void draw_count(struct rr_renderer *renderer, uint32_t count,
                        float size, float ox, float oy)
{
    rr_renderer_scale(renderer, size / 60);
    rr_renderer_translate(renderer, ox, oy);
    rr_renderer_rotate(renderer, 0.5f);
    rr_renderer_set_fill(renderer, 0xffffffff);
    rr_renderer_set_stroke(renderer, 0xff222222);
    rr_renderer_set_text_align(renderer, 1);
    rr_renderer_set_text_baseline(renderer, 1);
    // Tang manh tu 16 -> 34 theo yeu cau, line width tang tuong ung de vien khong bi mong qua so voi chu
    rr_renderer_set_text_size(renderer, 34);
    rr_renderer_set_line_width(renderer, 34 * 0.16f);
    char ctext[12] = "x";
    sprintf(&ctext[1], "%u", count);
    rr_renderer_stroke_text(renderer, ctext, 0, 0);
    rr_renderer_fill_text(renderer, ctext, 0, 0);
}

// FIX (bug chong hang): tra ve khoang cach tu tam icon chinh (gy) toi mep duoi cung
// cua nhom nay (mep duoi icon chinh neu chi co 1 rarity, hoac mep duoi sub-icon cuoi
// cung neu co nhieu rarity). Ham nay PHAI mo phong dung logic vong lap ve sub-icon
// ben duoi (wave_timer_on_render) de khong bao gio bi lech so voi vi tri thuc te.
static float group_bottom_extent(uint8_t rarity_count, float icon_size,
                                  float sub_size, float v_spacing)
{
    if (rarity_count <= 1)
        return icon_size / 2.0f;

    float sub_y = icon_size + v_spacing; // vi tri sub-icon dau tien, tinh tu gy
    float bottom = sub_y + sub_size / 2.0f;
    for (uint8_t ri = 2; ri < rarity_count; ++ri)
    {
        sub_y += sub_size + v_spacing;
        bottom = sub_y + sub_size / 2.0f;
    }
    return bottom;
}

static void wave_timer_on_render(struct rr_ui_element *this,
                                  struct rr_game *game)
{
    struct rr_renderer *renderer = game->renderer;
    struct rr_simulation *sim = game->simulation;

    struct mob_group groups[rr_mob_id_max];
    uint32_t group_count = 0;
    uint32_t total_alive = 0;

    for (uint32_t e = 0; e < RR_MAX_ENTITY_COUNT; ++e)
    {
        EntityIdx idx = (EntityIdx)e;
        if (!(sim->entity_tracker[idx] & 1) || !rr_simulation_has_mob(sim, idx))
            continue;
        struct rr_component_mob *mob = rr_simulation_get_mob(sim, idx);
        if (!mob || mob->player_spawned) continue;
        uint32_t gi;
        for (gi = 0; gi < group_count; ++gi)
            if (groups[gi].id == mob->id) break;
        if (gi == group_count)
        {
            if (group_count >= rr_mob_id_max) continue;
            memset(&groups[group_count], 0, sizeof(struct mob_group));
            groups[group_count].id = mob->id;
            ++group_count;
            gi = group_count - 1;
        }
        uint8_t ri;
        struct mob_group *g = &groups[gi];
        for (ri = 0; ri < g->rarity_count; ++ri)
            if (g->rarities[ri].rarity == mob->rarity) break;
        if (ri == g->rarity_count)
        {
            if (g->rarity_count >= rr_rarity_id_max) continue;
            g->rarities[ri].rarity = mob->rarity;
            g->rarities[ri].count = 0;
            ++g->rarity_count;
        }
        ++g->rarities[ri].count;
        ++g->total_count;
        ++total_alive;
    }

    // Sap xep rarity trong tung nhom: cao -> thap, mob rarity thap hon se
    // nam duoi sub-icon cua cung 1 loai mob
    for (uint32_t gi = 0; gi < group_count; ++gi)
    {
        struct mob_group *g = &groups[gi];
        for (uint8_t ri = 0; ri < g->rarity_count; ++ri)
            for (uint8_t rj = ri + 1; rj < g->rarity_count; ++rj)
                if (g->rarities[rj].rarity > g->rarities[ri].rarity)
                {
                    struct mob_rarity_entry tmp = g->rarities[ri];
                    g->rarities[ri] = g->rarities[rj];
                    g->rarities[rj] = tmp;
                }
    }

    qsort(groups, group_count, sizeof(struct mob_group), group_sort);

    float cx = 0;
    float y = -280;

    rr_renderer_set_text_align(renderer, 1);
    rr_renderer_set_text_baseline(renderer, 1);
    rr_renderer_set_fill(renderer, 0xffffffff);
    rr_renderer_set_stroke(renderer, 0xff222222);
    rr_renderer_set_text_size(renderer, 30);
    rr_renderer_set_line_width(renderer, 30 * 0.12);
    char wave_text[32];
    sprintf(wave_text, "Wave %u", game->squad.selected_wave);
    rr_renderer_stroke_text(renderer, wave_text, cx, y);
    rr_renderer_fill_text(renderer, wave_text, cx, y);
    y += 34;

    if (game->squad.special_wave_active)
    {
        rr_renderer_set_text_align(renderer, 1);
        rr_renderer_set_text_baseline(renderer, 1);
        rr_renderer_set_fill(renderer, 0xffff4444);
        rr_renderer_set_stroke(renderer, 0xff222222);
        rr_renderer_set_text_size(renderer, 16);
        rr_renderer_set_line_width(renderer, 16 * 0.12f);
        rr_renderer_stroke_text(renderer, "SPECIAL", cx, y);
        rr_renderer_fill_text(renderer, "SPECIAL", cx, y);
        y += 20;
    }

    float bar_w = 360;
    // Timer / Countdown status
    if (game->squad.wave_state == rr_wave_state_active && game->squad.wave_timer_ticks > 0)
    {
        uint32_t secs = game->squad.wave_timer_ticks / 25;
        uint32_t mins = secs / 60;
        secs %= 60;
        char timer_text[16];
        sprintf(timer_text, "%02u:%02u", mins, secs);
        rr_renderer_set_text_align(renderer, 1);
        rr_renderer_set_text_baseline(renderer, 1);
        rr_renderer_set_fill(renderer, 0xffffcc44);
        rr_renderer_set_stroke(renderer, 0xff222222);
        rr_renderer_set_text_size(renderer, 18);
        rr_renderer_set_line_width(renderer, 18 * 0.12f);
        rr_renderer_stroke_text(renderer, timer_text, cx + bar_w / 2 + 50, y - 8);
        rr_renderer_fill_text(renderer, timer_text, cx + bar_w / 2 + 50, y - 8);
    }
    else if (game->squad.wave_state == rr_wave_state_countdown && game->squad.wave_countdown > 0)
    {
        char timer_text[32];
        sprintf(timer_text, "Next in %us", game->squad.wave_countdown);
        rr_renderer_set_text_align(renderer, 1);
        rr_renderer_set_text_baseline(renderer, 1);
        rr_renderer_set_fill(renderer, 0xff44ff44);
        rr_renderer_set_stroke(renderer, 0xff222222);
        rr_renderer_set_text_size(renderer, 18);
        rr_renderer_set_line_width(renderer, 18 * 0.12f);
        rr_renderer_stroke_text(renderer, timer_text, cx + bar_w / 2 + 60, y - 8);
        rr_renderer_fill_text(renderer, timer_text, cx + bar_w / 2 + 60, y - 8);
    }

    float bar_h = 18;
    float bar_r = bar_h / 2;
    float bar_x = cx - bar_w / 2;
    float bar_y = y - bar_h / 2 - 8;

    uint32_t mobs_total =
        game->squad.wave_mobs_to_spawn + game->squad.wave_mobs_spawned;
    uint32_t mobs_spawned = game->squad.wave_mobs_spawned;
    uint32_t killed = 0;
    if (mobs_spawned > total_alive)
        killed = mobs_spawned - total_alive;
    if (killed > mobs_total)
        killed = mobs_total;
    float kill_ratio = mobs_total > 0 ? (float)killed / (float)mobs_total : 0.0f;
    if (kill_ratio > 1.0f) kill_ratio = 1.0f;

    rr_renderer_set_fill(renderer, 0xff444444);
    rr_renderer_begin_path(renderer);
    rr_renderer_round_rect(renderer, bar_x, bar_y, bar_w, bar_h, bar_r);
    rr_renderer_fill(renderer);

    float fill_w = bar_w * kill_ratio;
    if (fill_w > 0.5f)
    {
        float fill_r = fill_w < bar_h ? fill_w / 2 : bar_r;
        rr_renderer_set_fill(renderer, 0xff44bb44);
        rr_renderer_begin_path(renderer);
        rr_renderer_round_rect(renderer, bar_x, bar_y, fill_w, bar_h, fill_r);
        rr_renderer_fill(renderer);
    }

    char mob_count_text[32];
    sprintf(mob_count_text, "%u/%u", killed, mobs_total);
    rr_renderer_set_text_align(renderer, 1);
    rr_renderer_set_text_baseline(renderer, 1);
    rr_renderer_set_fill(renderer, 0xffffffff);
    rr_renderer_set_stroke(renderer, 0xff222222);
    rr_renderer_set_text_size(renderer, 13);
    rr_renderer_set_line_width(renderer, 13 * 0.12f);
    rr_renderer_stroke_text(renderer, mob_count_text, cx, y);
    rr_renderer_fill_text(renderer, mob_count_text, cx, y);

    y += bar_h / 2 + 6 + RR_WAVE_MOB_ICON_SIZE / 2;
    if (group_count == 0) return;

    float icon_size = RR_WAVE_MOB_ICON_SIZE;
    float sub_size = RR_WAVE_SUB_ICON_SIZE;
    float h_spacing = RR_WAVE_MOB_H_SPACING;
    float v_spacing = RR_WAVE_MOB_V_SPACING;
    float cell_w = icon_size + h_spacing;

    float mx = game->input_data->mouse_x;
    float my = game->input_data->mouse_y;

    int hovered_group = -1;
    int hovered_sub = -1;

    uint32_t cols = RR_WAVE_MOB_COLS < group_count ? RR_WAVE_MOB_COLS : group_count;
    uint32_t rows = (group_count + cols - 1) / cols;
    float grid_w = cols * cell_w - h_spacing;
    float start_x = cx - grid_w / 2 + icon_size / 2;

    // FIX (chong hang): moi hang gio duoc do dung theo "diem cuc duoi thuc te" cua
    // nhom sau khi da xep het sub-icon (dung group_bottom_extent, ham nay mo phong
    // 1:1 logic ve sub-icon ben duoi nen luon khop). Khoang cach GIUA 2 hang dung
    // RR_WAVE_ROW_GAP (duong) thay vi tai su dung v_spacing (am, chi danh cho
    // overlap co chu dich giua icon chinh va sub-icon TRONG CUNG 1 nhom).
    float row_heights[rr_mob_id_max];
    float row_offsets[rr_mob_id_max];
    for (uint32_t r = 0; r < rows; ++r)
    {
        float max_bottom = icon_size / 2.0f;
        for (uint32_t gi = r * cols; gi < group_count && gi < (r + 1) * cols; ++gi)
        {
            float bottom = group_bottom_extent(groups[gi].rarity_count, icon_size,
                                                 sub_size, v_spacing);
            if (bottom > max_bottom) max_bottom = bottom;
        }
        // top cua hang luon la nua tren cua icon chinh (icon_size / 2)
        row_heights[r] = icon_size / 2.0f + max_bottom;
    }
    row_offsets[0] = 0;
    for (uint32_t r = 1; r < rows; ++r)
        row_offsets[r] = row_offsets[r - 1] + row_heights[r - 1] + RR_WAVE_ROW_GAP;

    for (uint32_t gi = 0; gi < group_count; ++gi)
    {
        struct mob_group *g = &groups[gi];
        uint32_t col = gi % RR_WAVE_MOB_COLS;
        uint32_t row = gi / RR_WAVE_MOB_COLS;
        float gx = start_x + col * cell_w;
        float gy = y + row_offsets[row];

        float sx = renderer->width / 2 + gx * renderer->scale;
        float sy = renderer->height / 2 + gy * renderer->scale;
        float hs = icon_size / 2 * renderer->scale;
        if (mx >= sx - hs && mx <= sx + hs && my >= sy - hs && my <= sy + hs)
        {
            hovered_group = (int)gi;
            hovered_sub = 0;
        }

        struct rr_renderer_context_state state;
        rr_renderer_context_state_init(renderer, &state);
        rr_renderer_translate(renderer, gx, gy);
        draw_mob_icon(renderer, g->id, g->rarities[0].rarity, icon_size);
        // FIX: truoc day dung g->total_count (cong don tat ca rarity cua loai mob nay lai),
        // nen icon chi co 1 con van hien "x2" neu con lai la rarity khac (hien o sub-icon rieng).
        // Gio chi hien dung so con CUA RIENG rarity dang ve tren icon nay.
        draw_count(renderer, g->rarities[0].count, icon_size, 16, -20);
        rr_renderer_context_state_free(renderer, &state);

        float sub_y = gy + icon_size + v_spacing;
        for (uint8_t ri = 1; ri < g->rarity_count; ++ri)
        {
            float si = renderer->width / 2 + (gx + (icon_size - sub_size) / 2) * renderer->scale;
            float sj = renderer->height / 2 + (sub_y + sub_size / 2) * renderer->scale;
            float sh = sub_size / 2 * renderer->scale;
            if (mx >= si - sh && mx <= si + sh && my >= sj - sh && my <= sj + sh)
            {
                hovered_group = (int)gi;
                hovered_sub = (int)ri;
            }

            struct rr_renderer_context_state s2;
            rr_renderer_context_state_init(renderer, &s2);
            rr_renderer_translate(renderer, gx + (icon_size - sub_size) / 2, sub_y);
            draw_mob_icon(renderer, g->id, g->rarities[ri].rarity, sub_size);
            draw_count(renderer, g->rarities[ri].count, sub_size, 16, -20);
            rr_renderer_context_state_free(renderer, &s2);
            sub_y += sub_size + v_spacing;
        }
    }

    if (hovered_group >= 0)
    {
        struct mob_group *g = &groups[hovered_group];
        uint8_t hi = hovered_sub >= 0 ? (uint8_t)hovered_sub : 0;
        uint8_t id = g->id;
        uint8_t rarity = g->rarities[hi].rarity;
        uint32_t cnt = g->rarities[hi].count;
        struct rr_ui_element *tooltip = game->mob_tooltips[id][rarity];
        if (tooltip)
        {
            // Pattern nay khop voi mob_button_on_event trong Ui_MobToggle.c
            // (set_tooltip_metadata(tooltip, count, 255) roi moi render)
            rr_ui_set_tooltip_metadata(tooltip, cnt, 255);
            rr_ui_render_tooltip_at(tooltip, game, mx, my);
        }
    }
}

struct rr_ui_element *rr_ui_wave_timer_init(void)
{
    struct rr_ui_element *this = rr_ui_element_init();
    this->should_show = wave_timer_should_show;
    this->on_render = wave_timer_on_render;
    return this;
}