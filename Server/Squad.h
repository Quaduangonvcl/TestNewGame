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

#pragma once

#include <stdint.h>

#include <Server/Simulation.h>

#include <Shared/Squad.h>

#define RR_ERROR_CODE_INVALID_SQUAD 255
#define RR_ERROR_CODE_FULL_SQUAD 254
#define RR_ERROR_CODE_KICKED_FROM_SQUAD 253
#define RR_ERROR_CODE_WAVE_STARTED 252

struct rr_server_client;
struct rr_server;

struct rr_squad
{
    struct rr_squad_member members[RR_SQUAD_MEMBER_COUNT];
    uint8_t member_count;
    uint8_t owner;
    uint8_t private;
    uint8_t expose_code;
    uint8_t biome;
    uint8_t is_wave;
    uint8_t wave_state;
    uint16_t wave_countdown_ticks;
    uint32_t selected_wave;
    uint32_t max_wave;
    char squad_code[32];
    uint16_t wave_spawn_timer;
    uint16_t wave_mobs_to_spawn;
    uint16_t wave_mobs_spawned;
    uint16_t wave_timer_ticks;
    uint16_t wave_dead_ticks;
    EntityIdx wave_arena_id;
    uint8_t force_special_wave;
    uint8_t forced_special_type;
    uint8_t special_wave_active;
    uint8_t special_wave_type;
    uint8_t special_wave_mobs_left;
    uint8_t special_wave_mob_index;
};

void rr_squad_init(struct rr_squad *, struct rr_server *, uint8_t);

uint8_t rr_squad_has_space(struct rr_squad *);

void rr_squad_add_client(struct rr_squad *, struct rr_server_client *);
void rr_squad_remove_client(struct rr_squad *, struct rr_server_client *);
void rr_squad_update_wave_limit(struct rr_squad *);

uint8_t rr_client_create_squad(struct rr_server *, struct rr_server_client *,
                               uint8_t biome, uint8_t is_wave);
uint8_t rr_client_find_squad(struct rr_server *, struct rr_server_client *,
                             uint8_t biome, uint8_t is_wave);
