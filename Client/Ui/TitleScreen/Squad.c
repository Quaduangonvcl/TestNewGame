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

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Client/Assets/RenderFunctions.h>
#include <Client/DOM.h>
#include <Client/Game.h>
#include <Client/InputData.h>
#include <Client/Renderer/Renderer.h>
#include <Client/Simulation.h>
#include <Client/Ui/Engine.h>

#include <Shared/Api.h>
#include <Shared/Rivet.h>
#include <Shared/Squad.h>
#include <Shared/Utilities.h>
#include <Shared/pb.h>

struct squad_flower_metadata
{
    float mouth;
    struct rr_squad_member *member;
};

struct squad_member_metadata
{
    struct rr_game_squad *squad;
    uint8_t pos;
    struct rr_squad_member *member;
};

void render_flower(struct rr_ui_element *element, struct rr_game *game)
{
    struct rr_renderer *renderer = game->renderer;
    struct squad_flower_metadata *data = element->data;
    if (data->member->is_dev)
        rr_renderer_rotate(renderer, -M_PI);
    rr_renderer_scale(renderer, renderer->scale);
    rr_renderer_set_stroke(renderer, 0xffcfbb50);
    rr_renderer_set_fill(renderer, 0xffffe763);
    rr_renderer_set_line_width(renderer, 3);
    rr_renderer_begin_path(renderer);
    rr_renderer_arc(renderer, 0, 0, 25);
    rr_renderer_fill(renderer);
    rr_renderer_stroke(renderer);
    struct rr_renderer_context_state state;
    rr_renderer_context_state_init(renderer, &state);
    rr_renderer_set_fill(renderer, 0xff222222);
    rr_renderer_begin_path(renderer);
    rr_renderer_ellipse(renderer, -7, -5, 3.25, 6.5);
    rr_renderer_fill(renderer);
    rr_renderer_begin_path(renderer);
    rr_renderer_ellipse(renderer, 7, -5, 3.25, 6.5);
    rr_renderer_fill(renderer);
    rr_renderer_begin_path(renderer);
    rr_renderer_ellipse(renderer, -7, -5, 3, 6);
    rr_renderer_ellipse(renderer, 7, -5, 3, 6);
    rr_renderer_clip(renderer);
    rr_renderer_set_fill(renderer, 0xffffffff);
    rr_renderer_begin_path(renderer);
    rr_renderer_arc(renderer, -7 + 3, -5 + 0, 3);
    rr_renderer_fill(renderer);
    rr_renderer_begin_path(renderer);
    rr_renderer_arc(renderer, 7 + 3, -5 + 0, 3);
    rr_renderer_fill(renderer);
    rr_renderer_context_state_free(renderer, &state);
    rr_renderer_set_stroke(renderer, 0xff222222);
    rr_renderer_set_line_width(renderer, 1.5);
    rr_renderer_set_line_cap(renderer, 1);
    rr_renderer_begin_path(renderer);
    rr_renderer_move_to(renderer, -6, 10);
    rr_renderer_quadratic_curve_to(renderer, 0, 5 + data->mouth * 10, 6, 10);
    rr_renderer_stroke(renderer);
}

static void flower_animate(struct rr_ui_element *this, struct rr_game *game)
{
    struct squad_flower_metadata *data = this->data;
    data->mouth = rr_lerp(data->mouth,
                          data->member->playing && !data->member->disconnected,
                          24 * game->lerp_delta);
}

static uint8_t choose(struct rr_ui_element *this, struct rr_game *game)
{
    struct rr_ui_choose_element_metadata *data = this->data;
    struct rr_squad_member *member = data->data;
    return member->in_use;
}

static struct rr_ui_element *rr_ui_flower_init(struct rr_squad_member *member,
                                               float size)
{
    struct rr_ui_element *this = rr_ui_element_init();
    struct squad_flower_metadata *data = malloc(sizeof *data);
    data->mouth = 0;
    data->member = member;
    this->data = data;
    this->width = this->abs_width = this->height = this->abs_height = size;

    this->on_render = render_flower;
    this->animate = flower_animate;
    return this;
}

struct squad_loadout_button_metadata
{
    struct rr_id_rarity_pair *petal;
    uint8_t prev_id;
    uint8_t prev_rarity;
};

static uint8_t squad_loadout_button_should_show(struct rr_ui_element *this,
                                                struct rr_game *game)
{
    struct squad_loadout_button_metadata *data = this->data;
    return data->petal->id;
}

static void squad_loadout_button_animate(struct rr_ui_element *this,
                                         struct rr_game *game)
{
    struct squad_loadout_button_metadata *data = this->data;
    if (data->petal->id != 0)
    {
        data->prev_id = data->petal->id;
        data->prev_rarity = data->petal->rarity;
    }
    rr_renderer_scale(game->renderer, (1 - this->animation));
}

static void squad_loadout_button_on_render(struct rr_ui_element *this,
                                           struct rr_game *game)
{
    struct squad_loadout_button_metadata *data = this->data;
    struct rr_renderer *renderer = game->renderer;
    rr_renderer_scale(renderer, renderer->scale * this->width / 60);
    rr_renderer_draw_background(renderer, data->prev_rarity, 1);
    rr_renderer_draw_static_petal(renderer, data->prev_id, data->prev_rarity,
                                  1);
}

static struct rr_ui_element *
squad_loadout_button_init(struct rr_id_rarity_pair *petal)
{
    struct rr_ui_element *this = rr_ui_element_init();
    struct squad_loadout_button_metadata *data = malloc(sizeof *data);
    data->petal = petal;
    data->prev_id = 0;
    this->data = data;
    this->abs_width = this->width = 16;
    this->abs_height = this->height = 16;
    this->on_render = squad_loadout_button_on_render;
    this->animate = squad_loadout_button_animate;
    this->should_show = squad_loadout_button_should_show;
    return this;
}

static void background_change_animate(struct rr_ui_element *this,
                                      struct rr_game *game)
{
    struct rr_ui_choose_element_metadata *data = this->data;
    if (data->choose(this, game))
    {
        struct rr_squad_member *member = data->data;
        if (member->disconnected)
            this->container->fill = 0x40000000;
        else if (member->playing)
            this->container->fill = 0x4023ff45;
        else
            this->container->fill = 0x40ff4523;
    }
    else
        this->container->fill = 0x40000000;
}

static void squad_container_on_event(struct rr_ui_element *this,
                                     struct rr_game *game)
{
    struct rr_ui_container_metadata *data = this->data;
    struct rr_squad_member *member = data->data;
    rr_ui_render_tooltip_right(this, member->tooltip, game);
}

static uint8_t kick_player_should_slow(struct rr_ui_element *this,
                                       struct rr_game *game)
{
    struct squad_member_metadata *data = this->data;
    uint8_t index = data->squad->squad_index;
    uint8_t pos = data->pos;
    if (game->is_dev)
        return 1;
    if (!game->joined_squad)
        return 0;
    if (game->squad.squad_index != index)
        return 0;
    if (game->squad.squad_pos == pos)
        return 0;
    if (game->squad.squad_private)
    {
        if (game->squad.squad_pos != game->squad.squad_owner)
            return 0;
    }
    else if (game->kick_vote_pos != -1)
        return 0;
    return 1;
}

static uint8_t member_kick_text_should_slow(struct rr_ui_element *this,
                                            struct rr_game *game)
{
    struct rr_ui_text_metadata *data = this->data;
    struct rr_squad_member *member = data->data;
    return member->kick_vote_count > 0;
}

static uint8_t block_player_should_slow(struct rr_ui_element *this,
                                        struct rr_game *game)
{
    struct squad_member_metadata *data = this->data;
    uint8_t index = data->squad->squad_index;
    uint8_t pos = data->pos;
    if (game->is_dev)
        return 1;
    if (!game->joined_squad)
        return 1;
    if (game->squad.squad_index != index)
        return 1;
    if (game->squad.squad_pos != pos)
        return 1;
    return 0;
}

static uint8_t transfer_ownership_should_slow(struct rr_ui_element *this,
                                              struct rr_game *game)
{
    struct squad_member_metadata *data = this->data;
    uint8_t index = data->squad->squad_index;
    uint8_t pos = data->pos;
    if (!data->squad->squad_private)
        return 0;
    if (game->is_dev)
        return 1;
    if (data->squad->squad_owner == pos)
        return 1;
    if (!game->joined_squad)
        return 0;
    if (game->squad.squad_index != index)
        return 0;
    if (game->squad.squad_owner == game->squad.squad_pos)
        return 1;
    return 0;
}

static void block_player_animate(struct rr_ui_element *this,
                                 struct rr_game *game)
{
    rr_ui_default_animate(this, game);
    struct squad_member_metadata *data = this->data;
    if (!data->member->blocked)
        rr_ui_set_background(this, 0x80fc3434);
    else
        rr_ui_set_background(this, 0x800080ff);
}

static void transfer_ownership_animate(struct rr_ui_element *this,
                                       struct rr_game *game)
{
    rr_ui_default_animate(this, game);
    struct squad_member_metadata *data = this->data;
    if (data->squad->squad_owner != data->pos)
        rr_ui_set_background(this, 0x80fc3434);
    else
        rr_ui_set_background(this, 0x800080ff);
}

static void kick_player_on_event(struct rr_ui_element *this,
                                 struct rr_game *game)
{
    struct squad_member_metadata *data = this->data;
    if (game->input_data->mouse_buttons_up_this_tick & 1)
    {
        struct proto_bug encoder;
        proto_bug_init(&encoder, RR_OUTGOING_PACKET);
        proto_bug_write_uint8(&encoder, game->socket.quick_verification, "qv");
        proto_bug_write_uint8(&encoder, rr_serverbound_squad_kick, "header");
        proto_bug_write_uint8(&encoder, data->squad->squad_index, "kick index");
        proto_bug_write_uint8(&encoder, data->pos, "kick pos");
        rr_websocket_send(&game->socket, encoder.current - encoder.start);
    }
    if (data->squad->squad_private || game->is_dev)
        rr_ui_render_tooltip_above(this, game->kick_from_squad_tooltip, game);
    else
        rr_ui_render_tooltip_above(this, game->vote_for_kick_tooltip, game);
    game->cursor = rr_game_cursor_pointer;
}

static void block_player_on_event(struct rr_ui_element *this,
                                  struct rr_game *game)
{
    struct squad_member_metadata *data = this->data;
    if (game->input_data->mouse_buttons_up_this_tick & 1)
    {
        struct proto_bug encoder;
        proto_bug_init(&encoder, RR_OUTGOING_PACKET);
        proto_bug_write_uint8(&encoder, game->socket.quick_verification, "qv");
        proto_bug_write_uint8(&encoder, rr_serverbound_chat_block, "header");
        proto_bug_write_uint8(&encoder, data->squad->squad_index, "block index");
        proto_bug_write_uint8(&encoder, data->pos, "block pos");
        rr_websocket_send(&game->socket, encoder.current - encoder.start);
    }
    if (!data->member->blocked)
        rr_ui_render_tooltip_below(this, game->block_in_chat_tooltip, game);
    else
        rr_ui_render_tooltip_below(this, game->unblock_in_chat_tooltip, game);
    game->cursor = rr_game_cursor_pointer;
}

static void transfer_ownership_on_event(struct rr_ui_element *this,
                                        struct rr_game *game)
{
    struct squad_member_metadata *data = this->data;
    if (game->input_data->mouse_buttons_up_this_tick & 1 &&
        data->squad->squad_owner != data->pos)
    {
        struct proto_bug encoder;
        proto_bug_init(&encoder, RR_OUTGOING_PACKET);
        proto_bug_write_uint8(&encoder, game->socket.quick_verification, "qv");
        proto_bug_write_uint8(&encoder, rr_serverbound_squad_transfer_ownership,
                              "header");
        proto_bug_write_uint8(&encoder, data->squad->squad_index,
                              "transfer index");
        proto_bug_write_uint8(&encoder, data->pos, "transfer pos");
        rr_websocket_send(&game->socket, encoder.current - encoder.start);
    }
    if (data->squad->squad_owner != data->pos)
    {
        rr_ui_render_tooltip_above(this, game->transfer_ownership_tooltip,
                                   game);
        game->cursor = rr_game_cursor_pointer;
    }
    else
        rr_ui_render_tooltip_above(this, game->squad_owner_tooltip, game);
}

static struct rr_ui_element *kick_player_button_init(struct rr_game_squad *squad,
                                                     uint8_t pos)
{
    struct rr_ui_element *this =
        rr_ui_close_button_init(20, kick_player_on_event);
    this->should_show = kick_player_should_slow;
    struct squad_member_metadata *data = malloc(sizeof *data);
    data->squad = squad;
    data->pos = pos;
    data->member = &squad->squad_members[pos];
    this->data = data;
    return this;
}

static struct rr_ui_element *
member_kick_text_init(struct rr_squad_member *member)
{
    struct rr_ui_element *this =
        rr_ui_text_init(member->kick_text, 10, 0xffffffff);
    this->should_show = member_kick_text_should_slow;
    struct rr_ui_text_metadata *data = this->data;
    data->data = member;
    return this;
}

static struct rr_ui_element *
block_player_button_init(struct rr_game_squad *squad, uint8_t pos)
{
    struct rr_ui_element *this =
        rr_ui_message_button_init(20, block_player_on_event);
    this->should_show = block_player_should_slow;
    this->animate = block_player_animate;
    struct squad_member_metadata *data = malloc(sizeof *data);
    data->squad = squad;
    data->pos = pos;
    data->member = &squad->squad_members[pos];
    this->data = data;
    return this;
}

static struct rr_ui_element *
transfer_ownership_button_init(struct rr_game_squad *squad, uint8_t pos)
{
    struct rr_ui_element *this =
        rr_ui_owner_button_init(20, transfer_ownership_on_event);
    this->should_show = transfer_ownership_should_slow;
    this->animate = transfer_ownership_animate;
    struct squad_member_metadata *data = malloc(sizeof *data);
    data->squad = squad;
    data->pos = pos;
    data->member = &squad->squad_members[pos];
    this->data = data;
    return this;
}

static void copy_player_data(struct rr_ui_element *this, struct rr_game *game)
{
    struct rr_ui_text_metadata *data = this->data;
    struct rr_squad_member *member = data->data;
    if (game->input_data->mouse_buttons_up_this_tick & 1) {
        char buf[100];
        if (member->discord[0])
            sprintf(buf, "%s <@%s> - %s", member->uuid, member->discord, member->nickname);
        else
            sprintf(buf, "%s - %s", member->uuid, member->nickname);
        rr_copy_string(buf);
    }
    rr_ui_render_tooltip_right(this, game->click_to_copy_tooltip, game);
    game->cursor = rr_game_cursor_pointer;
}

struct rr_ui_element *squad_player_container_init(struct rr_game_squad *squad,
                                                  uint8_t pos)
{
    struct rr_squad_member *member = &squad->squad_members[pos];
    struct rr_ui_element *b = rr_ui_text_init("Empty", 15, 0xffffffff);
    struct rr_ui_element *loadout = rr_ui_2d_container_init(5, 5, 0, 5);
    for (uint8_t i = 0; i < RR_MAX_SLOT_COUNT * 2; ++i)
        rr_ui_container_add_element(
            loadout,
            rr_ui_set_justify(squad_loadout_button_init(&member->loadout[i]),
                              -1, -1));
    struct rr_ui_element *nickname = rr_ui_text_init(member->nickname, 14, 0xffffffff);
    nickname->on_event = copy_player_data;
    struct rr_ui_text_metadata *p_data = nickname->data;
    p_data->data = member;
    struct rr_ui_element *flower = rr_ui_flower_init(member, 50);
    struct rr_ui_element *top = rr_ui_v_container_init(
        rr_ui_container_init(), 0, 10, flower, nickname, NULL);
    member->kick_text_el = member_kick_text_init(member);
    struct rr_ui_element *right_options =
        rr_ui_v_container_init(rr_ui_container_init(), 0, 5,
                               kick_player_button_init(squad, pos),
                               member->kick_text_el,
                               block_player_button_init(squad, pos),
                               NULL);
    struct rr_ui_element *left_options =
        rr_ui_v_container_init(rr_ui_container_init(), 0, 5,
                               transfer_ownership_button_init(squad, pos),
                               NULL);
    rr_ui_v_pad(rr_ui_set_justify(top, 0, -1), 10);
    rr_ui_v_pad(rr_ui_set_justify(loadout, 0, 1), 10);
    rr_ui_pad(rr_ui_set_justify(right_options, 1, -1), 5);
    rr_ui_pad(rr_ui_set_justify(left_options, -1, -1), 5);
    loadout->prevent_on_event = 1;
    top->pass_on_event = flower->pass_on_event =
        right_options->pass_on_event = left_options->pass_on_event =
        member->kick_text_el->pass_on_event = 1;
    struct rr_ui_element *squad_container = rr_ui_container_init();
    squad_container->abs_width = squad_container->width = 120;
    squad_container->abs_height = squad_container->height = 120;
    rr_ui_container_add_element(squad_container, loadout);
    rr_ui_container_add_element(squad_container, top);
    rr_ui_container_add_element(squad_container, right_options);
    rr_ui_container_add_element(squad_container, left_options);
    squad_container->on_event = squad_container_on_event;
    squad_container->resizeable = 0;
    struct rr_ui_container_metadata *d_data = squad_container->data;
    d_data->data = member;
    struct rr_ui_element *this =
        rr_ui_choose_element_init(squad_container, b, choose);
    rr_ui_choose_container_set(this);
    struct rr_ui_choose_element_metadata *data = this->data;
    data->data = member;
    this->animate = background_change_animate;

    return rr_ui_set_background(
        rr_ui_v_container_init(rr_ui_container_init(), 0, 10, this, NULL),
        0x40ffffff);
}

static uint8_t squad_container_should_show(struct rr_ui_element *this,
                                           struct rr_game *game)
{
    struct rr_game_squad *squad = this->data;
    for (uint32_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
        if (squad->squad_members[i].in_use)
            return 1;
    return 0;
}

static void copy_code(struct rr_ui_element *this, struct rr_game *game)
{
    struct rr_ui_text_metadata *data = this->data;
    struct rr_game_squad *squad = data->data;
    if (game->is_dev || squad->squad_expose_code ||
        (game->joined_squad &&
         squad->squad_index == game->squad.squad_index)) {
        if (game->input_data->mouse_buttons_up_this_tick & 1)
            rr_copy_string(squad->squad_code);
        rr_ui_render_tooltip_right(this, game->click_to_copy_tooltip, game);
        game->cursor = rr_game_cursor_pointer;
    }
}

static void squad_code_on_render(struct rr_ui_element *this,
                                  struct rr_game *game)
{
    struct rr_ui_text_metadata *data = this->data;
    struct rr_game_squad *squad = data->data;
    struct rr_renderer *renderer = game->renderer;
    rr_renderer_set_text_align(renderer, 0);
    rr_renderer_set_text_baseline(renderer, 1);
    rr_renderer_set_fill(renderer, 0xffffffff);
    rr_renderer_set_stroke(renderer, 0xff222222);
    rr_renderer_set_text_size(renderer, 14);
    rr_renderer_set_line_width(renderer, 14 * 0.12f);
    rr_renderer_stroke_text(renderer, squad->squad_code, 0, 0);
    rr_renderer_fill_text(renderer, squad->squad_code, 0, 0);
}

static struct rr_ui_element *squad_code_init(struct rr_game_squad *squad)
{
    struct rr_ui_element *this = rr_ui_element_init();
    this->on_render = squad_code_on_render;
    this->on_event = copy_code;
    struct rr_ui_text_metadata *data = calloc(1, sizeof *data);
    this->data = data;
    data->data = squad;
    return this;
}

static uint8_t wave_controls_should_show(struct rr_ui_element *this,
                                         struct rr_game *game)
{
    struct rr_game_squad *squad = this->data;
    return squad->squad_is_wave;
}

static uint8_t is_local_wave_owner(struct rr_game *game)
{
    return game->joined_squad && game->squad.squad_is_wave &&
           game->squad.squad_pos == game->squad.squad_owner &&
           game->squad.wave_state == rr_wave_state_lobby;
}

static void get_wave_status_text(struct rr_ui_element *this,
                                 struct rr_game *game)
{
    struct rr_ui_dynamic_text_metadata *data = this->data;
    struct rr_game_squad *squad = data->data;
    if (squad->wave_state == rr_wave_state_countdown)
        sprintf(data->text, "Wave %u starts in %us", squad->selected_wave,
                squad->wave_countdown);
    else if (squad->wave_state == rr_wave_state_active)
        sprintf(data->text, "Wave %u active", squad->selected_wave);
    else
    {
        uint32_t range = squad->max_wave - RR_WAVE_FIRST;
        float slider = squad->wave_slider;
        if (slider < 0) slider = 0;
        if (slider > 1) slider = 1;
        uint32_t display_wave = RR_WAVE_FIRST +
            (uint32_t)floorf(slider * range + 0.5f);
        sprintf(data->text, "Wave %u", display_wave);
    }
}

static void wave_slider_animate(struct rr_ui_element *this,
                                struct rr_game *game)
{
    rr_ui_default_animate(this, game);
    this->stop_event_propagation = is_local_wave_owner(game);
    rr_ui_set_background(this, this->stop_event_propagation ? 0xff8d6a28 :
                                                            0xff555555);
}

static void wave_slider_on_event(struct rr_ui_element *this,
                                 struct rr_game *game)
{
    if (!(game->input_data->mouse_buttons_up_this_tick & 1) ||
        !is_local_wave_owner(game) || game->squad.max_wave < RR_WAVE_FIRST)
        return;

    uint32_t range = game->squad.max_wave - RR_WAVE_FIRST;
    float slider = game->squad.wave_slider;
    if (slider < 0)
        slider = 0;
    if (slider > 1)
        slider = 1;
    uint32_t selected_wave = RR_WAVE_FIRST +
        (uint32_t)floorf(slider * range + 0.5f);
    if (selected_wave == game->squad.selected_wave)
        return;

    struct proto_bug encoder;
    proto_bug_init(&encoder, RR_OUTGOING_PACKET);
    proto_bug_write_uint8(&encoder, game->socket.quick_verification, "qv");
    proto_bug_write_uint8(&encoder, rr_serverbound_wave_select, "header");
    proto_bug_write_varuint(&encoder, selected_wave, "selected_wave");
    rr_websocket_send(&game->socket, encoder.current - encoder.start);
}

static uint8_t wave_start_should_show(struct rr_ui_element *this,
                                      struct rr_game *game)
{
    return is_local_wave_owner(game);
}

static void wave_start_button_animate(struct rr_ui_element *this,
                                      struct rr_game *game)
{
    rr_ui_default_animate(this, game);
    struct rr_ui_labeled_button_metadata *data = this->data;
    uint8_t member_count = 0;
    for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
        member_count += game->squad.squad_members[i].in_use;
    data->clickable = game->socket_ready && member_count >= 1;
    rr_ui_set_background(this, data->clickable ? 0xff2e8b57 : 0xff777777);
}

static void wave_start_button_on_event(struct rr_ui_element *this,
                                       struct rr_game *game)
{
    struct rr_ui_labeled_button_metadata *data = this->data;
    if (!data->clickable || !(game->input_data->mouse_buttons_up_this_tick & 1))
        return;
    struct proto_bug encoder;
    proto_bug_init(&encoder, RR_OUTGOING_PACKET);
    proto_bug_write_uint8(&encoder, game->socket.quick_verification, "qv");
    proto_bug_write_uint8(&encoder, rr_serverbound_wave_start, "header");
    rr_websocket_send(&game->socket, encoder.current - encoder.start);
}

static struct rr_ui_element *wave_controls_init(struct rr_game_squad *squad)
{
    struct rr_ui_element *status =
        rr_ui_dynamic_text_init(16, 0xffffffff, get_wave_status_text);
    ((struct rr_ui_dynamic_text_metadata *)status->data)->data = squad;

    struct rr_ui_element *slider =
        rr_ui_h_slider_init(280, 24, &squad->wave_slider, 0);
    slider->animate = wave_slider_animate;
    slider->on_event = wave_slider_on_event;

    struct rr_ui_element *start =
        rr_ui_labeled_button_init("Start Wave", 28, 0);
    start->animate = wave_start_button_animate;
    start->on_event = wave_start_button_on_event;
    start->should_show = wave_start_should_show;

    struct rr_ui_element *this = rr_ui_v_container_init(
        rr_ui_container_init(), 0, 8, rr_ui_set_justify(status, 0, -1),
        slider, rr_ui_set_justify(start, 0, -1), NULL);
    this->data = squad;
    this->should_show = wave_controls_should_show;
    return this;
}

struct rr_ui_element *rr_ui_squad_container_init(struct rr_game_squad *squad)
{
    struct rr_ui_element *this = rr_ui_v_container_init(
        rr_ui_container_init(), 0, 10,
        rr_ui_h_container_init(rr_ui_container_init(), 0, 10,
                               squad_player_container_init(squad, 0),
                               squad_player_container_init(squad, 1),
                               squad_player_container_init(squad, 2),
                               squad_player_container_init(squad, 3),
                               squad_player_container_init(squad, 4), NULL),
        wave_controls_init(squad),
        rr_ui_set_justify(
            rr_ui_h_container_init(
                rr_ui_container_init(), 5, 0,
                rr_ui_text_init("Code: ", 16, 0xffffffff),
                squad_code_init(squad), NULL),
            -1, -1),
        NULL);
    this->data = squad;
    this->should_show = squad_container_should_show;
    return this;
}

static void ready_button_animate(struct rr_ui_element *this,
                                 struct rr_game *game)
{
    rr_ui_default_animate(this, game);
    struct rr_ui_labeled_button_metadata *data = this->data;
    if (data->title_button_kind == 1)
        data->text = game->wave_mode ? "Find Wave Squad" : "Find Squad";
    else if (data->title_button_kind == 2)
        data->text = game->wave_mode ? "Create Wave Squad" : "Create Squad";
    if (!game->socket_ready)
        rr_ui_set_background(this, 0x80999999);
    else
        rr_ui_set_background(this, 0x80d4b30c);
}

static void join_code_button_animate(struct rr_ui_element *this,
                                     struct rr_game *game)
{
    rr_ui_default_animate(this, game);
    struct rr_ui_labeled_button_metadata *data = this->data;
    if (game->socket_pending || game->connect_code[0] == 0)
        rr_ui_set_background(this, 0x80999999);
    else
        rr_ui_set_background(this, 0x80d4b30c);
}

static void join_button_on_event(struct rr_ui_element *this,
                                  struct rr_game *game)
{
    struct rr_ui_labeled_button_metadata *data = this->data;
    if (game->socket_ready)
    {
        if (game->input_data->mouse_buttons_up_this_tick & 1)
        {
            if (!game->joined_squad)
            {
                struct proto_bug encoder;
                proto_bug_init(&encoder, RR_OUTGOING_PACKET);
                proto_bug_write_uint8(&encoder, game->socket.quick_verification, "qv");
                proto_bug_write_uint8(&encoder, rr_serverbound_squad_join, "header");
                proto_bug_write_uint8(&encoder, 2, "join type");
                proto_bug_write_uint8(&encoder, game->selected_biome, "biome");
                proto_bug_write_uint8(&encoder, game->wave_mode, "is_wave");
                rr_websocket_send(&game->socket, encoder.current - encoder.start);
            }
            else if (game->squad.squad_is_wave)
            {
                struct proto_bug encoder;
                proto_bug_init(&encoder, RR_OUTGOING_PACKET);
                proto_bug_write_uint8(&encoder, game->socket.quick_verification, "qv");
                proto_bug_write_uint8(&encoder, rr_serverbound_wave_start, "header");
                rr_websocket_send(&game->socket, encoder.current - encoder.start);
            }
            else
            {
                rr_write_dev_cheat_packets(game, 1);
                struct proto_bug encoder;
                proto_bug_init(&encoder, RR_OUTGOING_PACKET);
                proto_bug_write_uint8(&encoder, game->socket.quick_verification, "qv");
                proto_bug_write_uint8(&encoder, rr_serverbound_squad_ready,
                                      "header");
                rr_websocket_send(&game->socket, encoder.current - encoder.start);
            }
        }
        game->cursor = rr_game_cursor_pointer;
        data->clickable = 1;
    }
    else
        data->clickable = 0;
}

static void copy_code_on_event(struct rr_ui_element *this, struct rr_game *game)
{
    struct rr_ui_labeled_button_metadata *data = this->data;
    if (game->socket_ready)
    {
        if (game->input_data->mouse_buttons_up_this_tick & 1)
            rr_copy_string(game->squad.squad_code);
        game->cursor = rr_game_cursor_pointer;
        data->clickable = 1;
    }
    else
        data->clickable = 0;
}

static void toggle_private_on_event(struct rr_ui_element *this,
                                    struct rr_game *game)
{
    if (!game->socket_error && (game->is_dev ||
        (game->squad.squad_private &&
         game->squad.squad_pos == game->squad.squad_owner)))
    {
        if (game->input_data->mouse_buttons_up_this_tick & 1)
        {
            struct proto_bug encoder;
            proto_bug_init(&encoder, RR_OUTGOING_PACKET);
            proto_bug_write_uint8(&encoder, game->socket.quick_verification,
                                  "qv");
            proto_bug_write_uint8(&encoder, rr_serverbound_private_update,
                                  "header");
            rr_websocket_send(&game->socket, encoder.current - encoder.start);
        }
        game->cursor = rr_game_cursor_pointer;
    }
}

static void toggle_expose_code_on_event(struct rr_ui_element *this,
                                        struct rr_game *game)
{
    if (!game->socket_error && game->squad.squad_private &&
        (game->is_dev || game->squad.squad_pos == game->squad.squad_owner))
    {
        if (game->input_data->mouse_buttons_up_this_tick & 1)
        {
            struct proto_bug encoder;
            proto_bug_init(&encoder, RR_OUTGOING_PACKET);
            proto_bug_write_uint8(&encoder, game->socket.quick_verification,
                                  "qv");
            proto_bug_write_uint8(&encoder, rr_serverbound_expose_code_update,
                                  "header");
            rr_websocket_send(&game->socket, encoder.current - encoder.start);
        }
        game->cursor = rr_game_cursor_pointer;
    }
}

static void join_code_on_event(struct rr_ui_element *this, struct rr_game *game)
{
    struct rr_ui_labeled_button_metadata *data = this->data;
    if (!game->socket_pending && game->connect_code[0] != 0)
    {
        if (game->input_data->mouse_buttons_up_this_tick & 1)
        {
#ifdef RIVET_BUILD
            {
                game->socket_pending = 1;
                if (game->socket_ready)
                    rr_websocket_disconnect(&game->socket, game);
                char server[16] = {0};
                char *link = server;
                char *code = game->connect_code;
                while (*code != 0 && *code != '-')
                    *link++ = *code++;
                rr_api_get_server_alias(server, game);
            }
#endif
            struct proto_bug encoder2;
            proto_bug_init(&encoder2, RR_OUTGOING_PACKET);
            proto_bug_write_uint8(&encoder2, game->socket.quick_verification, "qv");
            proto_bug_write_uint8(&encoder2, rr_serverbound_squad_join, "header");
            proto_bug_write_uint8(&encoder2, 1, "join type");
            char *code = game->connect_code;
            while (*code != 0 && *code != '-')
                ++code;
            ++code;
            uint8_t is_wave = strncmp(code, "Wave_", 5) == 0 ? 1 : game->wave_mode;
            proto_bug_write_uint8(&encoder2, 0, "biome");
            proto_bug_write_uint8(&encoder2, is_wave, "is_wave");
            proto_bug_write_string(&encoder2, code, 32, "connect link");

            rr_websocket_queue_send(&game->socket,
                                    encoder2.current - encoder2.start);
            game->connect_code[0] = 0;
            rr_dom_set_text("_0x4347", "");
        }
        game->cursor = rr_game_cursor_pointer;
        data->clickable = 1;
    }
    else
        data->clickable = 0;
}

static void squad_join_button_on_event(struct rr_ui_element *this,
                                        struct rr_game *game)
{
    struct rr_ui_labeled_button_metadata *data = this->data;
    if (game->socket_ready)
    {
        if (game->input_data->mouse_buttons_up_this_tick & 1)
        {
            struct proto_bug encoder2;
            proto_bug_init(&encoder2, RR_OUTGOING_PACKET);
            proto_bug_write_uint8(&encoder2, game->socket.quick_verification, "qv");
            proto_bug_write_uint8(&encoder2, rr_serverbound_squad_join,
                                  "header");
            proto_bug_write_uint8(&encoder2, 0, "join type");
            proto_bug_write_uint8(&encoder2, game->selected_biome, "biome");
            proto_bug_write_uint8(&encoder2, game->wave_mode, "is_wave");

            rr_websocket_send(&game->socket, encoder2.current - encoder2.start);
        }
        game->cursor = rr_game_cursor_pointer;
        data->clickable = 1;
    }
    else
        data->clickable = 0;
}

static void squad_create_button_on_event(struct rr_ui_element *this,
                                         struct rr_game *game)
{
    struct rr_ui_labeled_button_metadata *data = this->data;
    if (game->socket_ready)
    {
        if (game->input_data->mouse_buttons_up_this_tick & 1)
        {
            struct proto_bug encoder2;
            proto_bug_init(&encoder2, RR_OUTGOING_PACKET);
            proto_bug_write_uint8(&encoder2, game->socket.quick_verification, "qv");
            proto_bug_write_uint8(&encoder2, rr_serverbound_squad_join,
                                  "header");
            proto_bug_write_uint8(&encoder2, 2, "join type");
            proto_bug_write_uint8(&encoder2, game->selected_biome, "biome");
            proto_bug_write_uint8(&encoder2, game->wave_mode, "is_wave");

            rr_websocket_send(&game->socket, encoder2.current - encoder2.start);
        }
        game->cursor = rr_game_cursor_pointer;
        data->clickable = 1;
    }
    else
        data->clickable = 0;
}

static void biome_squad_create_button_on_event(struct rr_ui_element *this,
                                               struct rr_game *game)
{
    struct rr_ui_labeled_button_metadata *data = this->data;
    if (game->socket_ready)
    {
        if (game->input_data->mouse_buttons_up_this_tick & 1)
        {
            game->selected_biome = data->biome;
            struct proto_bug encoder2;
            proto_bug_init(&encoder2, RR_OUTGOING_PACKET);
            proto_bug_write_uint8(&encoder2, game->socket.quick_verification, "qv");
            proto_bug_write_uint8(&encoder2, rr_serverbound_squad_join,
                                  "header");
            proto_bug_write_uint8(&encoder2, 2, "join type");
            proto_bug_write_uint8(&encoder2, data->biome, "biome");
            proto_bug_write_uint8(&encoder2, game->wave_mode, "is_wave");

            rr_websocket_send(&game->socket, encoder2.current - encoder2.start);
        }
        game->cursor = rr_game_cursor_pointer;
        data->clickable = 1;
    }
    else
        data->clickable = 0;
}

static uint8_t copy_button_should_show(struct rr_ui_element *this,
                                       struct rr_game *game)
{
    return !game->socket_error;
}

struct rr_ui_element *rr_ui_squad_button_init()
{
    struct rr_ui_element *this = rr_ui_labeled_button_init("Find Squad", 36, 0);
    this->animate = ready_button_animate;
    this->on_event = squad_join_button_on_event;
    ((struct rr_ui_labeled_button_metadata *)this->data)->title_button_kind = 1;
    return this;
}

struct rr_ui_element *rr_ui_create_squad_button_init()
{
    struct rr_ui_element *this =
        rr_ui_labeled_button_init("Create Squad", 36, 0);
    this->animate = ready_button_animate;
    this->on_event = squad_create_button_on_event;
    ((struct rr_ui_labeled_button_metadata *)this->data)->title_button_kind = 2;
    return this;
}

struct rr_ui_element *rr_ui_join_button_init()
{
    struct rr_ui_element *this = rr_ui_labeled_button_init("Enter Game", 36, 0);
    this->animate = ready_button_animate;
    this->on_event = join_button_on_event;
    return this;
}

struct rr_ui_element *rr_ui_copy_squad_code_button_init()
{
    struct rr_ui_element *this = rr_ui_labeled_button_init("Copy Code", 24, 0);
    this->animate = ready_button_animate;
    this->on_event = copy_code_on_event;
    this->should_show = copy_button_should_show;
    return this;
}

struct rr_ui_element *rr_ui_join_squad_code_button_init()
{
    struct rr_ui_element *this = rr_ui_labeled_button_init("Join", 24, 0);
    this->animate = join_code_button_animate;
    this->on_event = join_code_on_event;
    return this;
}

struct rr_ui_element *rr_ui_toggle_private_button_init(struct rr_game *game)
{
    struct rr_ui_element *this =
        rr_ui_toggle_box_init(&game->squad.squad_private);
    this->on_event = toggle_private_on_event;
    return this;
}

struct rr_ui_element *rr_ui_toggle_expose_code_button_init(struct rr_game *game)
{
    struct rr_ui_element *this =
        rr_ui_toggle_box_init(&game->squad.squad_expose_code);
    this->on_event = toggle_expose_code_on_event;
    return this;
}

struct rr_ui_element *
rr_ui_squad_toggle_buttons_container_init(struct rr_game *game)
{
    return rr_ui_h_container_init(rr_ui_container_init(), 0, 10, 
        rr_ui_text_init("Private", 14, 0xffffffff),
        rr_ui_toggle_private_button_init(game),
        rr_ui_static_space_init(10),
        rr_ui_text_init("Reveal code", 14, 0xffffffff),
        rr_ui_toggle_expose_code_button_init(game),
        NULL
    );
}

static void biome_button_animate(struct rr_ui_element *this,
                                 struct rr_game *game)
{
    rr_ui_default_animate(this, game);
    struct rr_ui_labeled_button_metadata *data = this->data;
    switch (data->biome)
    {
    case rr_biome_id_hell_creek:
        data->text = game->wave_mode ? "Hell Creek Wave" : "Hell Creek";
        break;
    case rr_biome_id_garden:
        data->text = game->wave_mode ? "Garden Wave" : "Garden";
        break;
    case rr_biome_id_ocean:
        data->text = game->wave_mode ? "Ocean Wave" : "Ocean";
        break;
    default:
        break;
    }
}

static void wave_mode_button_on_event(struct rr_ui_element *this,
                                      struct rr_game *game)
{
    struct rr_ui_labeled_button_metadata *data = this->data;
    if (game->input_data->mouse_buttons_up_this_tick & 1)
        game->wave_mode ^= 1;
    data->clickable = 1;
    game->cursor = rr_game_cursor_pointer;
}

static void wave_mode_button_animate(struct rr_ui_element *this,
                                     struct rr_game *game)
{
    rr_ui_default_animate(this, game);
    struct rr_ui_labeled_button_metadata *data = this->data;
    data->text = game->wave_mode ? "Wave: ON" : "Wave";
    rr_ui_set_background(this, game->wave_mode ? 0xff7a3fb2 : 0xff555555);
}

struct rr_ui_element *rr_ui_create_squad_biome_button_init(char *text,
                                                           uint32_t fill,
                                                           uint8_t biome)
{
    struct rr_ui_element *this =
        rr_ui_labeled_button_init(text, 36, 0);
    this->animate = biome_button_animate;
    this->on_event = biome_squad_create_button_on_event;
    rr_ui_set_background(this, fill);
    ((struct rr_ui_labeled_button_metadata *)this->data)->biome = biome;
    return this;
}

struct rr_ui_element *rr_ui_wave_mode_button_init()
{
    struct rr_ui_element *this = rr_ui_labeled_button_init("Wave", 36, 0);
    this->animate = wave_mode_button_animate;
    this->on_event = wave_mode_button_on_event;
    return this;
}
