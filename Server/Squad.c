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

#include <Server/Squad.h>

#include <stdlib.h>
#include <string.h>

#include <Server/Server.h>
#include <Shared/pb.h>

static uint32_t get_buffer(uint32_t rw)
{
    if (rw <= 19)   return 5;
    if (rw <= 39)   return 6;
    if (rw <= 79)   return 8;
    if (rw <= 139)  return 10;
    if (rw <= 204)  return 13;
    if (rw <= 219)  return 16;
    if (rw <= 239)  return 20;
    return 25;
}

void rr_squad_init(struct rr_squad *this, struct rr_server *server, uint8_t pos)
{
    memset(this, 0, sizeof *this);
    this->expose_code = 1;
    this->selected_wave = RR_WAVE_FIRST;
    this->max_wave = RR_WAVE_FIRST;
    memcpy(this->squad_code, "Biome_", 6);
    for (uint32_t i = 6; i < 12; ++i)
        this->squad_code[i] = (char)(97 + rand() % 26);
    this->squad_code[12] = 0;
    for (uint32_t i = 0; i < RR_MAX_CLIENT_COUNT; ++i)
        rr_bitset_unset(server->clients[i].joined_squad_before, pos);
}

uint8_t rr_squad_has_space(struct rr_squad *this)
{
    return this->member_count < RR_SQUAD_MEMBER_COUNT;
}

void rr_squad_update_wave_limit(struct rr_squad *this)
{
    if (!this->is_wave)
        return;

    uint64_t total_wave = 0;
    uint8_t member_count = 0;
    for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
    {
        struct rr_squad_member *member = &this->members[i];
        if (!member->in_use || member->client == NULL)
            continue;
        uint32_t rw = member->client->record_wave[this->biome];
        if (rw < RR_WAVE_FIRST)
            rw = RR_WAVE_FIRST;
        total_wave += rw;
        ++member_count;
    }

    uint32_t avg_wave;
    if (member_count == 0)
    {
        avg_wave = RR_WAVE_FIRST;
    }
    else
    {
        avg_wave = (uint32_t)(total_wave / member_count);
        if (avg_wave < RR_WAVE_FIRST)
            avg_wave = RR_WAVE_FIRST;
    }

    uint32_t buffer = get_buffer(avg_wave);
    this->max_wave = avg_wave > buffer ? avg_wave - buffer : RR_WAVE_FIRST;
}

void rr_squad_add_client(struct rr_squad *this, struct rr_server_client *client)
{
    for (uint32_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
    {
        if (this->members[i].in_use)
            continue;
        memset(&this->members[i], 0, sizeof this->members[i]);
        client->squad_pos = i;
        this->members[i].client = client;
        this->member_count += 1;
        this->members[i].in_use = 1;
        this->members[i].is_dev = client->dev;
        this->members[i].level = level_from_xp(client->experience);
        this->members[i].kick_vote_pos = -1;
        rr_squad_update_wave_limit(this);
        return;
    }
}

void rr_squad_remove_client(struct rr_squad *this,
                            struct rr_server_client *client)
{
    if (this->is_wave)
    {
        struct rr_server *server = client->server;
        if (this->wave_state == rr_wave_state_countdown)
        {
            this->wave_state = rr_wave_state_lobby;
            this->wave_countdown_ticks = 0;
            if (client->player_info != NULL)
            {
                rr_simulation_request_entity_deletion(
                    &server->simulations[client->simulation_index],
                    client->player_info->parent_id);
                client->player_info = NULL;
            }
        }
        else if (this->wave_state == rr_wave_state_active)
        {
            for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
            {
                if (!this->members[i].in_use || this->members[i].client == NULL)
                    continue;
                struct rr_server_client *c = this->members[i].client;
                if (c->player_info != NULL)
                {
                    rr_simulation_request_entity_deletion(
                        &server->simulations[c->simulation_index],
                        c->player_info->parent_id);
                    c->player_info = NULL;
                }
                c->squad = 0;
                c->squad_pos = 0;
                c->in_squad = 0;
                if (c != client)
                {
                    struct proto_bug msg;
                    proto_bug_init(&msg, outgoing_message);
                    proto_bug_write_uint8(&msg, rr_clientbound_squad_leave,
                                           "header");
                    rr_server_client_write_message(c, msg.start,
                                                    msg.current - msg.start);
                }
            }
            if (this->wave_arena_id != 0)
            {
                uint8_t wave_sim_idx = rr_biome_to_wave_sim(this->biome);
                struct rr_simulation *sim = &server->simulations[wave_sim_idx];
                rr_destroy_wave_arena(sim, this->wave_arena_id);
                this->wave_arena_id = 0;
            }
            rr_squad_init(this, server, client->squad);
            return;
        }
    }
    uint8_t squad_pos = client->squad_pos;
    struct rr_squad_member *member = &this->members[squad_pos];
    if (member->kick_vote_pos != -1)
        this->members[member->kick_vote_pos].kick_vote_count -= 1;
    for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
    {
        member = &this->members[i];
        if (member->in_use && member->kick_vote_pos == squad_pos)
            member->kick_vote_pos = -1;
    }
    this->member_count -= 1;
    memset(&this->members[squad_pos], 0,
           sizeof(struct rr_squad_member));
    if (this->member_count == 0)
        rr_squad_init(this, client->server, client->squad);
    else
    {
        if (this->private && this->owner == client->squad_pos)
        {
            uint8_t seed = rand() % this->member_count;
            for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
            {
                member = &this->members[i];
                if (member->in_use && seed-- == 0)
                {
                    this->owner = i;
                    break;
                }
            }
        }
        rr_squad_update_wave_limit(this);
    }
    client->squad_pos = 0;
    client->in_squad = 0;
}

void rr_client_can_rejoin_squads(struct rr_server *this,
                                 struct rr_server_client *member,
                                 uint8_t chosen)
{
    for (uint8_t i = chosen; i < RR_SQUAD_COUNT; ++i)
    {
        if (this->squads[i].private)
            continue;
        if (this->squads[i].member_count > 0)
            return;
    }

    for (uint8_t i = 0; i < RR_SQUAD_COUNT; ++i)
        if (!this->squads[i].private)
            rr_bitset_unset(member->joined_squad_before, i);
}

uint8_t rr_client_find_squad(struct rr_server *this,
                             struct rr_server_client *member,
                             uint8_t biome, uint8_t is_wave)
{
    for (uint8_t i = 0; i < RR_SQUAD_COUNT; ++i)
        if (rr_squad_has_space(&this->squads[i]) && !this->squads[i].private &&
            !rr_bitset_get(member->joined_squad_before, i) &&
            this->squads[i].biome == biome &&
            this->squads[i].is_wave == is_wave &&
            (!this->squads[i].is_wave ||
             this->squads[i].wave_state == rr_wave_state_lobby))
        {
            rr_client_can_rejoin_squads(this, member, i);
            return i;
        }
    return RR_ERROR_CODE_INVALID_SQUAD;
}

uint8_t rr_client_create_squad(struct rr_server *this,
                               struct rr_server_client *member,
                               uint8_t biome, uint8_t is_wave)
{
    for (uint8_t i = 0; i < RR_SQUAD_COUNT; ++i)
        if (this->squads[i].member_count == 0)
        {
            this->squads[i].private = 1;
            this->squads[i].expose_code = 0;
            this->squads[i].owner = 0;
            this->squads[i].biome = biome;
            this->squads[i].is_wave = is_wave;
            this->squads[i].wave_state = rr_wave_state_lobby;
            this->squads[i].wave_countdown_ticks = 0;
            if (is_wave)
            {
                uint32_t start = member->record_wave[biome];
                if (start < RR_WAVE_FIRST)
                    start = RR_WAVE_FIRST;
                uint32_t buffer = get_buffer(start);
                uint32_t max_start = start > buffer ? start - buffer : RR_WAVE_FIRST;
                this->squads[i].selected_wave = max_start;
                this->squads[i].max_wave = max_start;
            }
            else
            {
                this->squads[i].selected_wave = RR_WAVE_FIRST;
                this->squads[i].max_wave = RR_WAVE_FIRST;
            }

            char prefix[20];
            switch (biome)
            {
            case rr_biome_id_hell_creek:
                strcpy(prefix, is_wave ? "Wave_HellCreek_" : "Biome_HellCreek_");
                break;
            case rr_biome_id_garden:
                strcpy(prefix, is_wave ? "Wave_Garden_" : "Biome_Garden_");
                break;
            case rr_biome_id_ocean:
                strcpy(prefix, is_wave ? "Wave_Ocean_" : "Biome_Ocean_");
                break;
            default:
                strcpy(prefix, is_wave ? "Wave_" : "Biome_");
                break;
            }
            uint32_t prefix_len = strlen(prefix);
            memcpy(this->squads[i].squad_code, prefix, prefix_len);
            for (uint32_t j = 0; j < 6; ++j)
                this->squads[i].squad_code[prefix_len + j] =
                    (char)(97 + rand() % 26);
            this->squads[i].squad_code[prefix_len + 6] = 0;
            for (uint32_t j = 0; j < RR_MAX_CLIENT_COUNT; ++j)
                rr_bitset_unset(this->clients[j].joined_squad_before, i);
            return i;
        }
    return RR_ERROR_CODE_INVALID_SQUAD;
}

uint8_t rr_client_join_squad_with_code(struct rr_server *this,
                                       struct rr_server_client *member,
                                       char *code)
{
    for (uint8_t i = 0; i < RR_SQUAD_COUNT; ++i)
        if (strcmp(this->squads[i].squad_code, code) == 0)
        {
            if (!member->dev && this->squads[i].private &&
                rr_bitset_get(member->joined_squad_before, i))
                return RR_ERROR_CODE_KICKED_FROM_SQUAD;
            if (!rr_squad_has_space(&this->squads[i]))
                return RR_ERROR_CODE_FULL_SQUAD;
            if (this->squads[i].is_wave &&
                this->squads[i].wave_state != rr_wave_state_lobby)
                return RR_ERROR_CODE_WAVE_STARTED;
            return i;
        }
    return RR_ERROR_CODE_INVALID_SQUAD;
}

uint8_t rr_client_join_squad(struct rr_server *this,
                             struct rr_server_client *member, uint8_t pos)
{
    if (!rr_squad_has_space(&this->squads[pos]))
        return 0;
    rr_squad_add_client(&this->squads[pos], member);
    member->squad = pos;
    member->simulation_index = this->squads[pos].is_wave
        ? rr_biome_to_wave_sim(this->squads[pos].biome)
        : this->squads[pos].biome;
    member->in_squad = 1;
    rr_squad_update_wave_limit(&this->squads[pos]);
    if (!this->squads[pos].private)
        rr_bitset_set(member->joined_squad_before, pos);
    return 1;
}

void rr_client_leave_squad(struct rr_server *this,
                           struct rr_server_client *member)
{
    if (!member->in_squad)
        return;
    rr_squad_remove_client(&this->squads[member->squad], member);
    member->squad = 0;
    member->simulation_index = 0;
    member->in_squad = 0;
}

struct rr_squad_member *
rr_squad_get_client_slot(struct rr_server *this,
                         struct rr_server_client *member)
{
    if (!member->in_squad)
        return NULL;
    return &this->squads[member->squad].members[member->squad_pos];
}

struct rr_squad *rr_client_get_squad(struct rr_server *this,
                                     struct rr_server_client *member)
{
    if (!member->in_squad)
        return NULL;
    return &this->squads[member->squad];
}
