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

#include <Client/Ui/Engine.h>

#include <Client/Game.h>
#include <Client/InputData.h>
#include <Client/Simulation.h>
#include <Client/Socket.h>
#include <Shared/pb.h>

static uint8_t dead_last_tick = 1;
static uint8_t chosen_text = 1;
static uint8_t dismissed = 0;

static void continue_to_squad_event(struct rr_ui_element *this,
                                    struct rr_game *game)
{
    struct rr_ui_labeled_button_metadata *data = this->data;
    if (game->input_data->mouse_buttons_up_this_tick & 1)
    {
        if (game->squad.squad_is_wave &&
            game->squad.wave_state == rr_wave_state_active)
        {
            dismissed = 1;
            uint8_t member_count = 0;
            for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
                member_count += game->squad.squad_members[i].in_use;
            if (member_count <= 1)
            {
                struct proto_bug encoder;
                proto_bug_init(&encoder, RR_OUTGOING_PACKET);
                proto_bug_write_uint8(&encoder, game->socket.quick_verification,
                                      "qv");
                proto_bug_write_uint8(&encoder, rr_serverbound_squad_join,
                                      "header");
                proto_bug_write_uint8(&encoder, 3, "join type");
                rr_websocket_send(&game->socket,
                                  encoder.current - encoder.start);
                game->last_wave_biome = game->selected_biome;
                game->pending_wave_join = 30;
            }
        }
        else
        {
            struct proto_bug encoder;
            proto_bug_init(&encoder, RR_OUTGOING_PACKET);
            proto_bug_write_uint8(&encoder, game->socket.quick_verification, "qv");
            proto_bug_write_uint8(&encoder, rr_serverbound_squad_ready, "header");
            rr_websocket_send(&game->socket, encoder.current - encoder.start);
        }
    }
    game->cursor = rr_game_cursor_pointer;
    data->clickable = 1;
}

static uint8_t game_over(struct rr_ui_element *this, struct rr_game *game)
{
    uint8_t dead = game->flower_dead;
    if (dead && !dead_last_tick)
    {
        chosen_text = rr_frand() >= 0.001;
        dismissed = 0;
    }
    dead_last_tick = dead;
    if (!game->cache.hide_ui && game->simulation_ready && dead)
    {
        if (game->squad.squad_is_wave &&
            game->squad.wave_state == rr_wave_state_active)
            return !dismissed;
        return 1;
    }
    return 0;
}

static uint8_t text_choose(struct rr_ui_element *this, struct rr_game *game)
{
    return chosen_text;
}

struct rr_ui_element *rr_ui_finished_game_screen_init()
{
    struct rr_ui_element *leave_game =
        rr_ui_labeled_button_init("Continue", 36, NULL);
    rr_ui_set_background(leave_game, 0xff45a8a8);
    leave_game->on_event = continue_to_squad_event;
    struct rr_ui_element *this = rr_ui_v_container_init(
        rr_ui_container_init(), 10, 10,
        rr_ui_choose_element_init(
            rr_ui_text_init("You Died", 48, 0xffffffff),
            // easter egg
            rr_ui_text_init("Skill Issue", 48, 0xffffffff),
            text_choose
        ),
        rr_ui_static_space_init(150),
        leave_game,
        NULL);
    this->should_show = game_over;
    return this;
}