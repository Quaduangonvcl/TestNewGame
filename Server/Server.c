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

#include <Server/Server.h>

#include <assert.h>
#include <ctype.h>
#include <math.h>
#include <pthread.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#include <libwebsockets.h>

#include <Server/Client.h>
#include <Server/EntityAllocation.h>
#include <Server/Logs.h>
#include <Server/Simulation.h>
#include <Server/SpatialHash.h>
#include <Server/UpdateProtocol.h>
#include <Server/Waves.h>
#include <Shared/Api.h>
#include <Shared/Binary.h>
#include <Shared/Bitset.h>
#include <Shared/Component/Physical.h>
#include <Shared/Crypto.h>
#include <Shared/Rivet.h>
#include <Shared/Utilities.h>
#include <Shared/Vector.h>
#include <Shared/cJSON.h>
#include <Shared/pb.h>

uint8_t lws_message_data[MESSAGE_BUFFER_SIZE];
uint8_t *outgoing_message = lws_message_data + LWS_PRE;

struct connected_captures
{
    char *token;
    struct rr_server_client *client;
};

struct dev_cheat_captures
{
    struct rr_simulation *simulation;
    struct rr_component_player_info *player_info;
};

static void *rivet_connected_endpoint(void *_captures)
{
    struct connected_captures *captures = _captures;
    struct rr_server_client *this = captures->client;
    char *token = captures->token;
    if (!rr_rivet_players_connected(getenv("RIVET_TOKEN"), token))
        if (strcmp(token, this->rivet_account.token) == 0)
            this->pending_kick = 1;
    free(token);
    free(captures);
    return NULL;
}

static void *rivet_disconnected_endpoint(void *_captures)
{
    char *token = _captures;
    rr_rivet_players_disconnected(getenv("RIVET_TOKEN"), token);
    free(_captures);
    return NULL;
}

static void rr_server_client_create_player_info(struct rr_server *server,
                                                struct rr_server_client *client)
{
    puts("creating player info");
    uint8_t biome = client->in_squad ? server->squads[client->squad].biome : 0;
    if (client->in_squad && server->squads[client->squad].is_wave)
        biome = rr_biome_to_wave_sim(biome);
    client->simulation_index = biome;
    struct rr_simulation *simulation = &server->simulations[biome];
    struct rr_component_player_info *player_info = client->player_info =
        rr_simulation_add_player_info(
            simulation,
            rr_simulation_alloc_entity(simulation));
    player_info->client = client;
    player_info->squad = client->squad;
    if (client->in_squad && server->squads[client->squad].is_wave)
    {
        EntityIdx wave_arena = server->squads[client->squad].wave_arena_id;
        if (wave_arena != 0)
            player_info->arena = wave_arena;
        client->checkpoint = 0;
    }
    if (player_info->arena == 0)
        player_info->arena = 1;
    struct rr_squad_member *member = player_info->squad_member =
        rr_squad_get_client_slot(server, client);
    rr_component_player_info_set_squad_pos(player_info, client->squad_pos);
    rr_component_player_info_set_slot_count(player_info, RR_MAX_SLOT_COUNT);
    player_info->level = level_from_xp(client->experience);
    rr_component_player_info_set_slot_count(
        client->player_info, RR_SLOT_COUNT_FROM_LEVEL(player_info->level));
    for (uint64_t i = 0; i < player_info->slot_count; ++i)
    {
        uint8_t id = member->loadout[i].id;
        uint8_t rarity = member->loadout[i].rarity;
        player_info->slots[i].id = id;
        player_info->slots[i].rarity = rarity;
        player_info->slots[i].count = RR_PETAL_DATA[id].count[rarity];
        for (uint64_t j = 0; j < player_info->slots[i].count; ++j)
            player_info->slots[i].petals[j].cooldown_ticks =
                RR_PETAL_DATA[id].cooldown;

        id = member->loadout[i + RR_MAX_SLOT_COUNT].id;
        rarity = member->loadout[i + RR_MAX_SLOT_COUNT].rarity;
        player_info->secondary_slots[i].id = id;
        player_info->secondary_slots[i].rarity = rarity;
    }
}

void rr_server_client_free(struct rr_server_client *this)
{
    // WARNING: ONLY TO BE USED WHEN CLIENT DISCONNECTS
    if (this->player_info != NULL)
        rr_simulation_request_entity_deletion(
            &this->server->simulations[this->simulation_index],
            this->player_info->parent_id);
    rr_client_leave_squad(this->server, this);
    uint8_t i = this - this->server->clients;
    uint32_t sim;
    for (sim = 0; sim < RR_SIMULATION_COUNT; ++sim)
    {
        struct rr_simulation *simulation = &this->server->simulations[sim];
        for (uint32_t j = 0; j < simulation->drop_count; ++j)
        {
            EntityIdx drop_id = simulation->drop_vector[j];
            struct rr_component_drop *drop =
                rr_simulation_get_drop(simulation, drop_id);
            rr_bitset_unset(drop->can_be_picked_up_by, i);
            rr_bitset_unset(drop->picked_up_by, i);
        }
    }
    struct rr_server_client_message *message = this->message_root;
    while (message != NULL)
    {
        struct rr_server_client_message *tmp = message->next;
        free(message->packet);
        free(message);
        message = tmp;
    }
    this->message_at = this->message_root = NULL;
    this->message_length = 0;
    puts("<rr_server::client_disconnect>");
}

static int str_ieq(const char *a, const char *b)
{
    while (*a && *b)
    {
        char ca = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a;
        char cb = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == *b;
}

static int parse_id_or_name(const char *s, uint8_t max_id,
                            char const *const *names)
{
    int id = 0;
    char buf[16];
    if (sscanf(s, "%d", &id) == 1 && id >= 0 && (uint8_t)id < max_id)
    {
        snprintf(buf, 16, "%d", id);
        if (strcmp(s, buf) == 0) return id;
    }
    for (uint8_t i = 0; i < max_id; i++)
        if (str_ieq(names[i], s)) return i;
    if (max_id == rr_rarity_id_max && str_ieq(s, "ae"))
        return rr_rarity_id_absolute_eternity;
    return -1;
}

static void broadcast_dev_message(struct rr_server *server,
    struct rr_server_client *client, char const *message)
{
    if (!client->player_info) return;
    struct rr_simulation *simulation = &server->simulations[client->simulation_index];
    struct rr_simulation_animation *animation =
        &simulation->animations[simulation->animation_length++];
    struct rr_squad_member *member = rr_squad_get_client_slot(server, client);
    strncpy(animation->name, member ? member->nickname : "Dev", 63);
    animation->name[63] = 0;
    strncpy(animation->message, message, 511);
    animation->message[511] = 0;
    animation->type = rr_animation_type_chat;
    animation->owner = client->player_info->parent_id;
    animation->chat_type = 1;
}

uint8_t rr_server_client_get_id(struct rr_server *server,
                                struct rr_server_client *client)
{
    return (uint8_t)(client - server->clients) + 1;
}

static struct rr_server_client *rr_server_client_by_name(struct rr_server *server,
                                                            char const *name)
{
    if (name == NULL || name[0] == 0)
        return NULL;
    for (uint64_t i = 0; i < RR_MAX_CLIENT_COUNT; ++i)
    {
        if (!rr_bitset_get(server->clients_in_use, i))
            continue;
        struct rr_server_client *client = &server->clients[i];
        if (client->disconnected || client->player_info == NULL)
            continue;
        if (strcmp(client->rivet_account.name, name) == 0)
            return client;
    }
    return NULL;
}

static void rr_server_kill_player(struct rr_server *server,
                                  struct rr_server_client *client)
{
    struct rr_simulation *simulation =
        &server->simulations[client->simulation_index];
    // FIX: Health component nam tren flower_id (entity con), khong nam tren
    // parent_id (entity goc/player_info). Ban goc tra Health tren parent_id
    // -> rr_simulation_get_health luon tra NULL -> if (health) fail am tham
    // -> khong ai chet ca (/kill, /kill <id>, /kill all player deu bi anh
    // huong). Doi sang flower_id, dung pattern check song/chet giong cac
    // cho khac trong file nay (rr_serverbound_input, squad_ready,
    // rr_server_tick_wave_squads deu dung flower_id).
    if (client->player_info->flower_id == RR_NULL_ENTITY ||
        !rr_simulation_entity_alive(simulation,
                                    client->player_info->flower_id))
        return;
    struct rr_component_health *health = rr_simulation_get_health(
        simulation, client->player_info->flower_id);
    if (health)
        health->health = 0;
}

static void rr_server_broadcast_online_list(struct rr_server *server,
                                            struct rr_server_client *client)
{
    char msg[512];
    int pos = snprintf(msg, 511, "player not found. online: ");
    for (uint64_t i = 0; i < RR_MAX_CLIENT_COUNT; ++i)
    {
        if (!rr_bitset_get(server->clients_in_use, i))
            continue;
        struct rr_server_client *c = &server->clients[i];
        if (c->player_info == NULL)
            continue;
        int n = snprintf(msg + pos, 511 - pos, "%s ",
                         c->rivet_account.name);
        if (n > 0)
            pos += n;
        if (pos >= 500)
            break;
    }
    msg[pos] = 0;
    broadcast_dev_message(server, client, msg);
}

static void write_animation_function(struct rr_simulation *simulation,
                                     struct proto_bug *encoder,
                                     struct rr_server_client *client,
                                     uint32_t pos)
{
    struct rr_simulation_animation *animation = &simulation->animations[pos];
    if (animation->type != rr_animation_type_chat &&
        client->player_info == NULL)
        return;
    EntityIdx p_info_id;
    if (animation->type == rr_animation_type_chat)
        p_info_id = animation->owner;
    else
        p_info_id = rr_simulation_get_relations(simulation,
                                                animation->owner)->root_owner;
    if (animation->type != rr_animation_type_chat &&
        p_info_id != client->player_info->parent_id)
    {
        if (animation->type == rr_animation_type_damagenumber &&
            animation->color_type == rr_animation_color_type_heal)
            return;
        if (dev_cheat_enabled(simulation, animation->owner, invisible))
            return;
    }
    if (animation->type == rr_animation_type_damagenumber &&
        animation->color_type != rr_animation_color_type_heal &&
        animation->squad != client->squad)
        return;
    if (animation->type == rr_animation_type_chat)
    {
        struct rr_server_client *sender =
            rr_simulation_get_player_info(simulation, p_info_id)->client;
        for (uint8_t i = 0; i < RR_MAX_CLIENT_COUNT; ++i)
            if (strcmp(client->blocked_clients[i],
                       sender->rivet_account.uuid) == 0)
                return;
    }
    proto_bug_write_uint8(encoder, 1, "continue");
    proto_bug_write_uint8(encoder, animation->type, "ani type");
    switch (animation->type)
    {
    case rr_animation_type_lightningbolt:
        proto_bug_write_uint8(encoder, animation->length, "ani length");
        for (uint32_t i = 0; i < animation->length; ++i)
        {
            proto_bug_write_float32(encoder, animation->points[i].x, "ani x");
            proto_bug_write_float32(encoder, animation->points[i].y, "ani y");
        }
        break;
    case rr_animation_type_damagenumber:
        proto_bug_write_float32(encoder, animation->x, "ani x");
        proto_bug_write_float32(encoder, animation->y, "ani y");
        proto_bug_write_varuint(encoder, animation->damage, "damage");
        proto_bug_write_uint8(encoder, animation->color_type, "color type");
        break;
    case rr_animation_type_chat:
        proto_bug_write_string(encoder, animation->name, 64, "name");
        proto_bug_write_string(encoder, animation->message, 512, "chat");
        proto_bug_write_uint8(encoder, animation->chat_type, "chat_type");
        break;
    case rr_animation_type_area_damage:
        proto_bug_write_float32(encoder, animation->x, "ani x");
        proto_bug_write_float32(encoder, animation->y, "ani y");
        proto_bug_write_float32(encoder, animation->size, "size");
        proto_bug_write_uint8(encoder, animation->color_type, "color type");
        break;
    }
}

void rr_server_client_broadcast_update(struct rr_server_client *this)
{
    struct rr_server *server = this->server;
    struct rr_simulation *simulation = &server->simulations[this->simulation_index];
    struct proto_bug encoder;
    proto_bug_init(&encoder, outgoing_message);
    proto_bug_write_uint8(&encoder, rr_clientbound_update, "header");

    struct rr_squad *squad = rr_client_get_squad(server, this);
    int8_t kick_vote_pos =
        rr_squad_get_client_slot(server, this)->kick_vote_pos;
    if (kick_vote_pos == -1 && this->ticks_to_next_kick_vote > 0)
        kick_vote_pos = -2;
    proto_bug_write_uint8(&encoder, kick_vote_pos, "kick vote");
    for (uint32_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
    {
        if (squad->members[i].in_use == 0)
        {
            proto_bug_write_uint8(&encoder, 0, "bitbit");
            continue;
        }
        struct rr_squad_member *member = &squad->members[i];
        proto_bug_write_uint8(&encoder, 1, "bitbit");
        proto_bug_write_uint8(&encoder, member->playing, "ready");
        proto_bug_write_uint8(&encoder, member->client->disconnected,
                              "disconnected");
        uint8_t blocked = 0;
        for (uint8_t j = 0; j < RR_MAX_CLIENT_COUNT; ++j)
            if (strcmp(this->blocked_clients[j],
                member->client->rivet_account.uuid) == 0)
            {
                blocked = 1;
                break;
            }
        proto_bug_write_uint8(&encoder, blocked, "blocked");
        proto_bug_write_uint8(&encoder, member->is_dev, "is_dev");
        proto_bug_write_uint8(&encoder, member->kick_vote_count, "kick votes");
        proto_bug_write_varuint(&encoder, member->level, "level");
        proto_bug_write_string(&encoder, member->nickname, 16, "nickname");
        proto_bug_write_string(&encoder, member->client->rivet_account.uuid, 37, "uuid");
        proto_bug_write_string(&encoder, member->client->rivet_account.id, 20, "discord");
        for (uint8_t j = 0; j < RR_MAX_SLOT_COUNT * 2; ++j)
        {
            proto_bug_write_uint8(&encoder, member->loadout[j].id, "id");
            proto_bug_write_uint8(&encoder, member->loadout[j].rarity, "rar");
        }
    }
    proto_bug_write_uint8(&encoder, this->squad, "sqidx");
    proto_bug_write_uint8(&encoder, squad->owner, "sqown");
    proto_bug_write_uint8(&encoder, this->squad_pos, "sqpos");
    proto_bug_write_uint8(&encoder, squad->private, "private");
    proto_bug_write_uint8(&encoder, squad->expose_code, "expose_code");
    proto_bug_write_uint8(&encoder, squad->biome, "biome");
    proto_bug_write_uint8(&encoder, squad->is_wave, "is_wave");
    proto_bug_write_uint8(&encoder, squad->wave_state, "wave_state");
    proto_bug_write_uint8(&encoder,
                          (squad->wave_countdown_ticks + 24) / 25,
                          "wave_countdown");
    proto_bug_write_varuint(&encoder, squad->selected_wave, "selected_wave");
    proto_bug_write_varuint(&encoder, squad->max_wave, "max_wave");
    proto_bug_write_varuint(&encoder, squad->wave_timer_ticks, "wave_timer");
    proto_bug_write_varuint(&encoder, squad->wave_mobs_to_spawn, "mobs_to_spawn");
    proto_bug_write_varuint(&encoder, squad->wave_mobs_spawned, "mobs_spawned");
    proto_bug_write_uint8(&encoder, squad->special_wave_active,
                          "special_wave_active");
    proto_bug_write_uint8(&encoder, squad->special_wave_type,
                          "special_wave_type");
    proto_bug_write_uint8(&encoder, squad->special_wave_mobs_left,
                          "special_wave_mobs_left");
    char joined_code[64];
    sprintf(joined_code, "%s-%s", server->server_alias, squad->squad_code);
    proto_bug_write_string(&encoder, joined_code, 64, "squad code");
    proto_bug_write_varuint(&encoder, this->afk_ticks, "afk_ticks");
    if (this->afk_ticks > RR_AFK_WARNING)
        proto_bug_write_string(&encoder, this->afk_challenge, 7,
                               "afk_challenge");
    proto_bug_write_uint8(&encoder, this->player_info != NULL, "in game");
    if (this->player_info != NULL)
        rr_simulation_write_binary(simulation, &encoder,
                                   this->player_info);
    rr_server_client_write_message(this, encoder.start,
                                   encoder.current - encoder.start);
}

void rr_server_client_broadcast_animation_update(struct rr_server_client *this)
{
    struct rr_server *server = this->server;
    struct rr_simulation *simulation = &server->simulations[this->simulation_index];
    struct proto_bug encoder;
    proto_bug_init(&encoder, outgoing_message);
    proto_bug_write_uint8(&encoder, rr_clientbound_animation_update, "header");
    for (uint32_t i = 0; i < simulation->animation_length; ++i)
        write_animation_function(simulation, &encoder, this, i);
    proto_bug_write_uint8(&encoder, 0, "continue");
    rr_server_client_write_message(this, encoder.start,
                                   encoder.current - encoder.start);
}

static void delete_entity_function(EntityIdx entity, void *_captures)
{
    if (rr_simulation_has_entity(_captures, entity))
        rr_simulation_request_entity_deletion(_captures, entity);
}

uint8_t rr_biome_to_wave_sim(uint8_t biome)
{
    switch (biome)
    {
    case 0: return 4;
    case 1: return 5;
    case 3: return 6;
    default: return 0;
    }
}

void rr_server_init(struct rr_server *this)
{
    fprintf(stderr, "server size: %lu\n", sizeof(struct rr_server));
#define XX(NAME, ID)                                                           \
    fprintf(stderr, #NAME " component is id " #ID ", size is %lu\n",           \
            sizeof(struct rr_component_##NAME));
    RR_FOR_EACH_COMPONENT;
#undef XX
    memset(this, 0, sizeof *this);
#ifndef RIVET_BUILD
    // RR_GLOBAL_BIOME = rr_biome_id_garden;
#endif
    rr_static_data_init();
    for (uint8_t biome = 0; biome < 4; ++biome)
    {
        RR_GLOBAL_BIOME = biome;
        rr_simulation_init(&this->simulations[biome]);
        this->simulations[biome].server = this;
    }

    uint8_t const wave_biomes[] = {0, 1, 3};
    for (uint8_t i = 0; i < 3; ++i)
    {
        uint8_t biome = wave_biomes[i];
        uint8_t sim = i + RR_WAVE_SIM_OFFSET;
        RR_GLOBAL_BIOME = biome;
        rr_simulation_init(&this->simulations[sim]);
        this->simulations[sim].server = this;
        struct rr_component_arena *arena =
            rr_simulation_get_arena(&this->simulations[sim], 1);
        arena->maze = &RR_WAVE_MAZES[i];
        arena->disable_natural_spawn = 1;
    }
    for (uint32_t i = 0; i < RR_SQUAD_COUNT; ++i)
        rr_squad_init(&this->squads[i], this, i);
    rr_special_wave_reset_all();
}

void rr_server_free(struct rr_server *this)
{
    lws_context_destroy(this->server);
}

static void rr_simulation_tick_entity_resetter_function(EntityIdx entity,
                                                        void *captures)
{
    struct rr_simulation *this = captures;
#define XX(COMPONENT, ID)                                                      \
    if (rr_simulation_has_##COMPONENT(this, entity))                           \
        rr_simulation_get_##COMPONENT(this, entity)->protocol_state = 0;
    RR_FOR_EACH_COMPONENT
#undef XX
}

static void rr_simulation_dev_cheat_kill_mob(EntityIdx entity, void *_captures)
{
    struct dev_cheat_captures *captures = _captures;
    struct rr_simulation *this = captures->simulation;
    struct rr_component_player_info *player_info = captures->player_info;
    struct rr_component_mob *mob = rr_simulation_get_mob(this, entity);
    struct rr_component_physical *physical = rr_simulation_get_physical(this, entity);
    struct rr_vector delta = {player_info->camera_x - physical->x,
                              player_info->camera_y - physical->y};
    if (rr_vector_magnitude_cmp(&delta, 1024 + physical->radius) == -1)
    {
        mob->no_drop = 1;
        rr_simulation_request_entity_deletion(this, entity);
    }
}

static void rr_simulation_dev_cheat_set_max_health(EntityIdx entity, void *_captures)
{
    struct dev_cheat_captures *captures = _captures;
    struct rr_simulation *this = captures->simulation;
    struct rr_component_player_info *player_info = captures->player_info;
    struct rr_component_health *health = rr_simulation_get_health(this, entity);
    struct rr_component_relations *relations = rr_simulation_get_relations(this, entity);
    if (relations->root_owner == rr_simulation_get_entity_hash(this, player_info->parent_id))
        rr_component_health_set_health(health, health->max_health);
}

static int handle_lws_event(struct rr_server *this, struct lws *ws,
                            enum lws_callback_reasons reason, uint8_t *packet,
                            size_t size)
{
    switch (reason)
    {
    case LWS_CALLBACK_ESTABLISHED:
    {
        if (!this->api_ws_ready)
        {
            lws_close_reason(ws, LWS_CLOSE_STATUS_GOINGAWAY,
                             (uint8_t *)"api ws not ready",
                             sizeof "api ws not ready" - 1);
            return -1;
        }
        char xff[100];
        if (lws_hdr_copy(ws, xff, 100, WSI_TOKEN_X_FORWARDED_FOR) <= 0)
        {
            strcpy(xff, "127.0.0.1");
        }
        puts(xff);
        for (uint64_t i = 0; i < RR_MAX_CLIENT_COUNT; i++)
            if (!rr_bitset_get_bit(this->clients_in_use, i))
            {
                rr_bitset_set(this->clients_in_use, i);
                rr_server_client_init(this->clients + i);
                this->clients[i].server = this;
                this->clients[i].socket_handle = ws;
                this->clients[i].in_use = 1;
                strcpy(this->clients[i].ip_address, xff);
                lws_set_opaque_user_data(ws, this->clients + i);
                // send encryption key
                struct proto_bug encryption_key_encoder;
                proto_bug_init(&encryption_key_encoder, outgoing_message);
                proto_bug_write_uint64(&encryption_key_encoder,
                                       this->clients[i].requested_verification,
                                       "verification");
                proto_bug_write_uint32(&encryption_key_encoder, rr_get_rand(),
                                       "useless bytes");
                proto_bug_write_uint64(
                    &encryption_key_encoder,
                    this->clients[i].clientbound_encryption_key,
                    "c encryption key");
                proto_bug_write_uint64(
                    &encryption_key_encoder,
                    this->clients[i].serverbound_encryption_key,
                    "s encryption key");
                rr_encrypt(outgoing_message, 1024, 21094093777837637ull);
                rr_encrypt(outgoing_message, 8, 1);
                rr_encrypt(outgoing_message, 1024, 59731158950470853ull);
                rr_encrypt(outgoing_message, 1024, 64709235936361169ull);
                rr_encrypt(outgoing_message, 1024, 59013169977270713ull);
                rr_server_client_write_message(this->clients + i,
                                               outgoing_message, 1024);
                return 0;
            }

        lws_close_reason(ws, LWS_CLOSE_STATUS_GOINGAWAY,
                         (uint8_t *)"too many active clients",
                         sizeof "to many active clients" - 1);
        return -1;
    }
    case LWS_CALLBACK_CLOSED:
    {
        struct rr_server_client *client = lws_get_opaque_user_data(ws);
        if (client != NULL)
        {
            uint64_t i = (client - this->clients);
            client->disconnected = 1;
            client->socket_handle = NULL;
            client->player_accel_x = 0;
            client->player_accel_y = 0;
            if (client->player_info != NULL)
                client->player_info->input = 0;
            if (client->verified == 0 || client->pending_kick)
            {
                rr_bitset_unset(this->clients_in_use, i);
                client->in_use = 0;
                rr_server_client_free(client);
            }
            if (client->received_first_packet == 0)
                return 0;
#ifdef RIVET_BUILD
            char *token = malloc(500);
            strncpy(token, client->rivet_account.token, 500);
            pthread_t thread;
            pthread_create(&thread, NULL, rivet_disconnected_endpoint, token);
            pthread_detach(thread);
#endif
            struct rr_binary_encoder encoder;
            rr_binary_encoder_init(&encoder, outgoing_message);
            rr_binary_encoder_write_uint8(&encoder, 1);
            rr_binary_encoder_write_nt_string(
                &encoder, this->clients[i].rivet_account.uuid);
            rr_binary_encoder_write_uint8(&encoder, i);
            lws_write(this->api_client, encoder.start,
                      encoder.at - encoder.start, LWS_WRITE_BINARY);
            return 0;
        }
        puts("client joined but instakicked");
        break;
    }
    case LWS_CALLBACK_SERVER_WRITEABLE:
    {
        struct rr_server_client *client = lws_get_opaque_user_data(ws);
        if (client == NULL)
            return -1;
        if (client->pending_kick)
        {
            struct rr_server_client_message *message = client->message_root;
            while (message != NULL)
            {
                struct rr_server_client_message *tmp = message->next;
                free(message->packet);
                free(message);
                message = tmp;
            }
            client->message_at = client->message_root = NULL;
            client->message_length = 0;
            lws_close_reason(ws, LWS_CLOSE_STATUS_GOINGAWAY,
                             (uint8_t *)"kicked for unspecified reason",
                             sizeof "kicked for unspecified reason" - 1);
            return -1;
        }
        struct rr_server_client_message *message = client->message_root;
        while (message != NULL)
        {
            lws_write(ws, message->packet + LWS_PRE, message->len,
                      LWS_WRITE_BINARY);
            struct rr_server_client_message *tmp = message->next;
            free(message->packet);
            free(message);
            message = tmp;
        }
        client->message_at = client->message_root = NULL;
        client->message_length = 0;
        break;
    }
    case LWS_CALLBACK_RECEIVE:
    {
        struct rr_server_client *client = lws_get_opaque_user_data(ws);
        if (client == NULL)
            return -1;
        uint64_t i = (client - this->clients);
        rr_decrypt(packet, size, client->serverbound_encryption_key);
        client->serverbound_encryption_key =
            rr_get_hash(rr_get_hash(client->serverbound_encryption_key));
        struct proto_bug encoder;
        proto_bug_init(&encoder, packet);
        proto_bug_set_bound(&encoder, packet + size);
        if (!client->received_first_packet)
        {
            client->received_first_packet = 1;

            proto_bug_read_uint64(&encoder, "useless bytes");
            uint64_t received_verification =
                proto_bug_read_uint64(&encoder, "verification");
            if (received_verification != client->requested_verification)
            {
                printf("%lu %lu\n", client->requested_verification,
                       received_verification);
                fputs("invalid verification\n", stderr);
                lws_close_reason(ws, LWS_CLOSE_STATUS_GOINGAWAY,
                                 (uint8_t *)"invalid v",
                                 sizeof "invalid v" - 1);
                client->pending_kick = 1;
                return -1;
            }

            memset(&client->rivet_account, 0, sizeof(struct rr_rivet_account));
            // Read rivet token
            proto_bug_read_string(&encoder, client->rivet_account.token, 300,
                                  "rivet token");
            // Read uuid
            proto_bug_read_string(&encoder, client->rivet_account.uuid, 100,
                                  "rivet uuid");
            proto_bug_read_string(&encoder, client->rivet_account.code, 100,
                                  "oauth2 code");

#ifndef SANDBOX
            proto_bug_read_varuint(&encoder, "dev_flag");
#endif
                client->dev = 0;

#ifdef RIVET_BUILD
            struct connected_captures *captures = malloc(sizeof *captures);
            captures->client = client;
            captures->token = malloc(500);
            strncpy(captures->token, client->rivet_account.token, 500);
            pthread_t thread;
            pthread_create(&thread, NULL, rivet_connected_endpoint, captures);
            pthread_detach(thread);
#endif
            printf("<rr_server::socket_verified::%s>\n",
                   client->rivet_account.uuid);
            struct rr_binary_encoder encoder;
            rr_binary_encoder_init(&encoder, outgoing_message);
            rr_binary_encoder_write_uint8(&encoder, 0);
            rr_binary_encoder_write_nt_string(&encoder,
                                              client->rivet_account.uuid);
            rr_binary_encoder_write_nt_string(&encoder,
                                              client->rivet_account.token);
            rr_binary_encoder_write_nt_string(&encoder,
                                              client->rivet_account.code);
            rr_binary_encoder_write_varuint(&encoder, client->nonce);
            rr_binary_encoder_write_uint8(&encoder, i);
            lws_write(this->api_client, encoder.start,
                      encoder.at - encoder.start, LWS_WRITE_BINARY);
            return 0;
        }
        if (!client->verified)
            break;
        client->quick_verification = rr_get_hash(client->quick_verification);
        uint8_t qv = proto_bug_read_uint8(&encoder, "qv");
        if (qv != client->quick_verification)
        {
            printf("%u %u\n", client->quick_verification, qv);
            fputs("invalid quick verification\n", stderr);
            lws_close_reason(ws, LWS_CLOSE_STATUS_GOINGAWAY,
                             (uint8_t *)"invalid qv",
                             sizeof "invalid qv" - 1);
            client->pending_kick = 1;
            return -1;
        }
        uint8_t header = proto_bug_read_uint8(&encoder, "header");
        switch (header)
        {
        case rr_serverbound_input:
        {
            if (client->player_info == NULL)
                break;
            if (client->player_info->flower_id == RR_NULL_ENTITY ||
                is_dead_flower(&this->simulations[client->simulation_index],
                               client->player_info->flower_id))
                break;
            uint8_t movementFlags =
                proto_bug_read_uint8(&encoder, "movement kb flags");
            float x = 0;
            float y = 0;

            if ((movementFlags & 64) == 0)
            {
                y -= (movementFlags & 1) >> 0;
                x -= (movementFlags & 2) >> 1;
                y += (movementFlags & 4) >> 2;
                x += (movementFlags & 8) >> 3;
                if (x || y)
                {
                    float mag_1 = RR_PLAYER_SPEED *
                                  client->dev_cheats.speed_percent /
                                  sqrtf(x * x + y * y);
                    x *= mag_1;
                    y *= mag_1;
                }
            }
            else
            {
                x = proto_bug_read_float32(&encoder, "mouse x");
                y = proto_bug_read_float32(&encoder, "mouse y");
                if ((x != 0 || y != 0) && fabsf(x) < 10000 && fabsf(y) < 10000)
                {
                    float mag_1 = sqrtf(x * x + y * y);
                    float scale = RR_PLAYER_SPEED *
                                  client->dev_cheats.speed_percent *
                                  rr_fclamp((mag_1 - 25) / 50, 0, 1);
                    x *= scale / mag_1;
                    y *= scale / mag_1;
                }
            }
            if ((x != 0 || y != 0) && fabsf(x) < 10000 && fabsf(y) < 10000)
            {
                client->player_accel_x = x;
                client->player_accel_y = y;
            }
            else
            {
                client->player_accel_x = 0;
                client->player_accel_y = 0;
            }

            client->player_info->input = (movementFlags >> 4) & 3;
            break;
        }
        case rr_serverbound_petal_switch:
        {
            if (client->player_info == NULL)
                break;
            uint8_t pos = proto_bug_read_uint8(&encoder, "petal switch");
            while (pos != 0 && pos <= RR_MAX_SLOT_COUNT)
            {
                rr_component_player_info_petal_swap(client->player_info,
                                                    &this->simulations[client->simulation_index], pos - 1);
                pos = proto_bug_read_uint8(&encoder, "petal switch");
            }
            break;
        }
        case rr_serverbound_petal_swap_slots:
        {
            if (client->player_info == NULL)
                break;
            uint8_t inventory_a = proto_bug_read_uint8(&encoder, "inv_a");
            uint8_t slot_a = proto_bug_read_uint8(&encoder, "slot_a");
            uint8_t inventory_b = proto_bug_read_uint8(&encoder, "inv_b");
            uint8_t slot_b = proto_bug_read_uint8(&encoder, "slot_b");
            if (inventory_a > 1 || inventory_b > 1 ||
                slot_a >= RR_MAX_SLOT_COUNT || slot_b >= RR_MAX_SLOT_COUNT)
                break;
            rr_component_player_info_swap_slots(
                client->player_info, &this->simulations[client->simulation_index],
                inventory_a, slot_a, inventory_b, slot_b);
            break;
        }
        case rr_serverbound_equip_petal:
        {
            if (client->player_info == NULL)
                break;
            uint8_t slot = proto_bug_read_uint8(&encoder, "slot");
            uint8_t id = proto_bug_read_uint8(&encoder, "id");
            uint8_t rarity = proto_bug_read_uint8(&encoder, "rarity");
            if (slot >= RR_MAX_SLOT_COUNT * 2 || id == 0 ||
                id >= rr_petal_id_max || rarity >= rr_rarity_id_max ||
                client->inventory[id][rarity] == 0)
                break;
            rr_component_player_info_set_slot(client->player_info,
                                              &this->simulations[client->simulation_index],
                                              slot, id, rarity);
            struct rr_squad_member *member = client->player_info->squad_member;
            if (member)
            {
                member->loadout[slot].id = id;
                member->loadout[slot].rarity = rarity;
            }
            rr_server_client_write_to_api(client);
            break;
        }
        case rr_serverbound_unequip_petal:
        {
            if (client->player_info == NULL)
                break;
            uint8_t slot = proto_bug_read_uint8(&encoder, "slot");
            if (slot >= RR_MAX_SLOT_COUNT * 2)
                break;
            if (slot >= RR_MAX_SLOT_COUNT
                ? client->player_info->secondary_slots[slot % RR_MAX_SLOT_COUNT].id == 0
                : client->player_info->slots[slot].id == 0)
                break;
            rr_component_player_info_clear_slot(client->player_info,
                                                &this->simulations[client->simulation_index], slot);
            struct rr_squad_member *member = client->player_info->squad_member;
            if (member)
            {
                member->loadout[slot].id = 0;
                member->loadout[slot].rarity = 0;
            }
            rr_server_client_write_to_api(client);
            break;
        }
        case rr_serverbound_squad_join:
        {
            if (client->ticks_to_next_squad_action > 0)
                break;
            client->ticks_to_next_squad_action = 10;
            uint8_t type = proto_bug_read_uint8(&encoder, "join type");
            if (type > 3)
                break;
            uint8_t biome = proto_bug_read_uint8(&encoder, "biome");
            uint8_t is_wave = proto_bug_read_uint8(&encoder, "is_wave");
            if (is_wave > 1)
                break;
            if (type != 3 && biome >= rr_biome_id_max)
                break;
            if (type == 3)
            {
                if (client->in_squad)
                {
                    rr_client_leave_squad(this, client);
                    struct proto_bug encoder;
                    proto_bug_init(&encoder, outgoing_message);
                    proto_bug_write_uint8(&encoder, rr_clientbound_squad_leave,
                                          "header");
                    rr_server_client_write_message(
                        client, encoder.start, encoder.current - encoder.start);
                }
                break;
            }
            if (client->in_squad)
            {
                uint8_t old_squad = client->squad;
                rr_client_leave_squad(this, client);
                if (!this->squads[old_squad].private)
                    rr_bitset_set(client->joined_squad_before, old_squad);
            }
            uint8_t squad = RR_ERROR_CODE_INVALID_SQUAD;
            if (type == 2)
                squad = rr_client_create_squad(this, client, biome, is_wave);
            else if (type == 1)
            {
                char link[32] = {0};
                proto_bug_read_string(&encoder, link, 32, "connect link");
                squad = rr_client_join_squad_with_code(this, client, link);
            }
            else if (type == 0)
            {
                squad = rr_client_find_squad(this, client, biome, is_wave);
                if (squad == RR_ERROR_CODE_INVALID_SQUAD)
                {
                    squad = rr_client_create_squad(this, client, biome,
                                                   is_wave);
                    if (squad != RR_ERROR_CODE_INVALID_SQUAD &&
                        squad != RR_ERROR_CODE_FULL_SQUAD)
                    {
                        this->squads[squad].private = 0;
                        this->squads[squad].expose_code = 1;
                    }
                }
            }
            if (squad == RR_ERROR_CODE_INVALID_SQUAD)
            {
                struct proto_bug failure;
                proto_bug_init(&failure, outgoing_message);
                proto_bug_write_uint8(&failure, rr_clientbound_squad_fail,
                                      "header");
                proto_bug_write_uint8(&failure, 0, "fail type");
                rr_server_client_write_message(client, failure.start,
                                               failure.current - failure.start);
                client->in_squad = 0;
                break;
            }
            if (squad == RR_ERROR_CODE_FULL_SQUAD)
            {
                struct proto_bug failure;
                proto_bug_init(&failure, outgoing_message);
                proto_bug_write_uint8(&failure, rr_clientbound_squad_fail,
                                      "header");
                proto_bug_write_uint8(&failure, 1, "fail type");
                rr_server_client_write_message(client, failure.start,
                                               failure.current - failure.start);
                client->in_squad = 0;
                break;
            }
            if (squad == RR_ERROR_CODE_KICKED_FROM_SQUAD)
            {
                struct proto_bug failure;
                proto_bug_init(&failure, outgoing_message);
                proto_bug_write_uint8(&failure, rr_clientbound_squad_fail,
                                      "header");
                proto_bug_write_uint8(&failure, 2, "fail type");
                rr_server_client_write_message(client, failure.start,
                                               failure.current - failure.start);
                client->in_squad = 0;
                break;
            }
            if (squad == RR_ERROR_CODE_WAVE_STARTED)
            {
                struct proto_bug failure;
                proto_bug_init(&failure, outgoing_message);
                proto_bug_write_uint8(&failure, rr_clientbound_squad_fail,
                                      "header");
                proto_bug_write_uint8(&failure, 3, "fail type");
                rr_server_client_write_message(client, failure.start,
                                               failure.current - failure.start);
                client->in_squad = 0;
                break;
            }
            rr_client_join_squad(this, client, squad);
            break;
        }
        case rr_serverbound_squad_ready:
        {
            if (client->ticks_to_next_squad_action > 0)
                break;
            client->ticks_to_next_squad_action = 10;
            if (!client->in_squad)
            {
                uint8_t squad = rr_client_find_squad(this, client,
                                                     RR_GLOBAL_BIOME, 0);
                if (squad == RR_ERROR_CODE_INVALID_SQUAD)
                {
                    struct proto_bug failure;
                    proto_bug_init(&failure, outgoing_message);
                    proto_bug_write_uint8(&failure, rr_clientbound_squad_fail,
                                          "header");
                    proto_bug_write_uint8(&failure, 0, "fail type");
                    rr_server_client_write_message(
                        client, failure.start, failure.current - failure.start);
                    client->in_squad = 0;
                    client->pending_quick_join = 0;
                    break;
                }
                rr_client_join_squad(this, client, squad);
                client->pending_quick_join = 1;
            }
            else if (client->in_squad)
            {
                struct rr_squad *squad = rr_client_get_squad(this, client);
                if (squad->is_wave && squad->wave_state != rr_wave_state_active &&
                    rr_squad_get_client_slot(this, client)->playing != 0)
                    break;
                if (rr_squad_get_client_slot(this, client)->playing == 0)
                {
                    if (client->player_info != NULL)
                    {
                        rr_simulation_request_entity_deletion(
                            &this->simulations[client->simulation_index],
                            client->player_info->parent_id);
                        client->player_info = NULL;
                    }
                    rr_squad_get_client_slot(this, client)->playing = 1;
                    rr_server_client_create_player_info(this, client);
                    rr_server_client_create_flower(client);
                }
                else
                {
                    if (client->player_info != NULL)
                    {
                        struct rr_simulation *c_sim = &this->simulations[client->simulation_index];
                        if (rr_simulation_entity_alive(
                                c_sim,
                                client->player_info->flower_id) &&
                            !is_dead_flower(c_sim,
                                            client->player_info->flower_id))
                            rr_component_flower_set_dead(
                                rr_simulation_get_flower(
                                    c_sim,
                                    client->player_info->flower_id),
                                c_sim, 1);
                        else
                        {
                            rr_simulation_request_entity_deletion(
                                c_sim,
                                client->player_info->parent_id);
                            client->player_info = NULL;
                            rr_squad_get_client_slot(this, client)->playing = 0;
                        }
                    }
                }
            }
            break;
        }
        case rr_serverbound_wave_select:
        {
            uint32_t selected_wave =
                proto_bug_read_varuint(&encoder, "selected_wave");
            if (!client->in_squad)
                break;
            struct rr_squad *squad = rr_client_get_squad(this, client);
            if (!squad->is_wave || squad->wave_state != rr_wave_state_lobby ||
                client->squad_pos != squad->owner)
                break;
            rr_squad_update_wave_limit(squad);
            if (selected_wave < RR_WAVE_FIRST || selected_wave > squad->max_wave)
                break;
            squad->selected_wave = selected_wave;
            break;
        }
        case rr_serverbound_wave_start:
        {
            if (client->ticks_to_next_squad_action > 0)
                break;
            client->ticks_to_next_squad_action = 10;
            if (!client->in_squad)
                break;
            struct rr_squad *squad = rr_client_get_squad(this, client);
            if (!squad->is_wave || squad->wave_state != rr_wave_state_lobby ||
                client->squad_pos != squad->owner ||
                squad->member_count == 0)
                break;
            rr_squad_update_wave_limit(squad);
            squad->wave_state = rr_wave_state_countdown;
            squad->wave_countdown_ticks = RR_WAVE_COUNTDOWN_TICKS;
            break;
        }
        case rr_serverbound_squad_update:
        {
            if (!client->in_squad)
                break;
            struct rr_squad_member *member =
                rr_squad_get_client_slot(this, client);
            char nickname[16];
            proto_bug_read_string(&encoder, nickname, 16, "nickname");
            strcpy(member->nickname, rr_trim_string(nickname));
            if (member->nickname[0] == 0 ||
                !rr_validate_user_string(member->nickname))
                strcpy(member->nickname, "Anonymous");
            uint8_t loadout_count =
                proto_bug_read_uint8(&encoder, "loadout count");

            if (loadout_count > RR_MAX_SLOT_COUNT)
                break;
            if (member == NULL)
                break;
            uint32_t temp_inv[rr_petal_id_max][rr_rarity_id_max];

            memcpy(temp_inv, client->inventory, sizeof client->inventory);
            for (uint8_t i = 0; i < loadout_count; i++)
            {
                uint8_t id = proto_bug_read_uint8(&encoder, "id");
                uint8_t rarity = proto_bug_read_uint8(&encoder, "rarity");
                if (id >= rr_petal_id_max)
                    break;
                if (rarity >= rr_rarity_id_max)
                    break;
                member->loadout[i].rarity = rarity;
                member->loadout[i].id = id;
                if (id && temp_inv[id][rarity]-- == 0)
                {
                    memset(member->loadout, 0, sizeof member->loadout);
                    break;
                }
                id = proto_bug_read_uint8(&encoder, "id");
                rarity = proto_bug_read_uint8(&encoder, "rarity");
                if (id >= rr_petal_id_max)
                    break;
                if (rarity >= rr_rarity_id_max)
                    break;
                member->loadout[i + RR_MAX_SLOT_COUNT].rarity = rarity;
                member->loadout[i + RR_MAX_SLOT_COUNT].id = id;
                if (id && temp_inv[id][rarity]-- == 0)
                {
                    memset(member->loadout, 0, sizeof member->loadout);
                    break;
                }
            }
            if (client->pending_quick_join)
            {
                client->pending_quick_join = 0;
                if (member->playing == 0)
                {
                    if (client->player_info != NULL)
                    {
                        rr_simulation_request_entity_deletion(
                            &this->simulations[client->simulation_index],
                            client->player_info->parent_id);
                        client->player_info = NULL;
                    }
                    member->playing = 1;
                    rr_server_client_create_player_info(this, client);
                    rr_server_client_create_flower(client);
                }
                else
                {
                    if (client->player_info != NULL)
                    {
                        rr_simulation_request_entity_deletion(
                            &this->simulations[client->simulation_index],
                            client->player_info->parent_id);
                        client->player_info = NULL;
                        member->playing = 0;
                    }
                }
            }
            break;
        }
        case rr_serverbound_private_update:
        {
            if (client->in_squad)
            {
                struct rr_squad *squad = rr_client_get_squad(this, client);
                if (client->dev)
                {
                    squad->private ^= 1;
                    squad->expose_code = !squad->private;
                    if (squad->private)
                    {
                        uint8_t seed = rand() % squad->member_count;
                        for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
                        {
                            struct rr_squad_member *member = &squad->members[i];
                            if (member->in_use && seed-- == 0)
                            {
                                squad->owner = i;
                                break;
                            }
                        }
                        for (uint32_t i = 0; i < RR_MAX_CLIENT_COUNT; ++i)
                            rr_bitset_unset(this->clients[i].joined_squad_before,
                                            client->squad);
                    }
                }
                else if (client->squad_pos == squad->owner)
                {
                    squad->private = 0;
                    squad->expose_code = 1;
                }
            }
            break;
        }
        case rr_serverbound_expose_code_update:
        {
            if (client->ticks_to_next_squad_action > 0)
                break;
            client->ticks_to_next_squad_action = 10;
            if (client->in_squad)
            {
                struct rr_squad *squad = rr_client_get_squad(this, client);
                if (squad->private &&
                    (client->dev || client->squad_pos == squad->owner))
                    squad->expose_code ^= 1;
            }
            break;
        }
        case rr_serverbound_squad_kick:
        {
            uint8_t index = proto_bug_read_uint8(&encoder, "kick index");
            uint8_t pos = proto_bug_read_uint8(&encoder, "kick pos");
            if (index >= RR_SQUAD_COUNT)
                break;
            if (pos >= RR_SQUAD_MEMBER_COUNT)
                break;
            struct rr_squad *squad = &this->squads[index];
            struct rr_squad_member *kick_member = &squad->members[pos];
            if (!kick_member->in_use)
                break;
#ifdef SANDBOX
            if (kick_member->is_dev)
                break;
#endif
            if (!client->dev)
            {
                if (!client->in_squad)
                    break;
                if (client->squad != index)
                    break;
                if (client->squad_pos == pos)
                    break;
                if (squad->private)
                {
                    if (client->squad_pos != squad->owner)
                        break;
                }
                else
                {
                    if (client->ticks_to_next_kick_vote > 0)
                        break;
                    client->ticks_to_next_kick_vote = 60 * 25;
                    rr_squad_get_client_slot(this, client)->kick_vote_pos = pos;
                    if (++kick_member->kick_vote_count <
                        RR_SQUAD_MEMBER_COUNT - 1)
                        break;
                }
            }
            struct rr_server_client *to_kick = kick_member->client;
            if (to_kick->player_info != NULL)
            {
                rr_simulation_request_entity_deletion(
                    &this->simulations[to_kick->simulation_index],
                    to_kick->player_info->parent_id);
                to_kick->player_info = NULL;
            }
            rr_client_leave_squad(this, to_kick);
            rr_bitset_set(to_kick->joined_squad_before, index);
            if (to_kick->disconnected)
                break;
            struct proto_bug failure;
            proto_bug_init(&failure, outgoing_message);
            proto_bug_write_uint8(&failure, rr_clientbound_squad_fail,
                                  "header");
            proto_bug_write_uint8(&failure, 2, "fail type");
            rr_server_client_write_message(to_kick, failure.start,
                                           failure.current - failure.start);
            break;
        }
        case rr_serverbound_squad_transfer_ownership:
        {
            uint8_t index = proto_bug_read_uint8(&encoder, "transfer index");
            uint8_t pos = proto_bug_read_uint8(&encoder, "transfer pos");
            if (index >= RR_SQUAD_COUNT)
                break;
            if (pos >= RR_SQUAD_MEMBER_COUNT)
                break;
            struct rr_squad *squad = &this->squads[index];
            struct rr_squad_member *transfer_member = &squad->members[pos];
            if (!transfer_member->in_use)
                break;
            if (!squad->private)
                break;
            if (!client->dev)
            {
                if (!client->in_squad)
                    break;
                if (client->squad != index)
                    break;
                if (squad->owner != client->squad_pos)
                    break;
            }
            squad->owner = pos;
            break;
        }
        case rr_serverbound_petals_craft:
        {
            uint8_t id = proto_bug_read_uint8(&encoder, "craft id");
            uint8_t rarity = proto_bug_read_uint8(&encoder, "craft rarity");
            uint32_t count = proto_bug_read_varuint(&encoder, "craft count");
            rr_server_client_craft_petal(client, this, id, rarity, count);
            break;
        }
        case rr_serverbound_chat:
        {
            if (!client->in_squad)
                break;
            if (!client->player_info)
                break;
            struct rr_simulation *c_sim = &this->simulations[client->simulation_index];
            struct rr_simulation_animation *animation =
                &c_sim->animations[c_sim->animation_length++];
            strncpy(animation->name,
                    rr_squad_get_client_slot(this, client)->nickname, 64);
            char message[64];
            proto_bug_read_string(&encoder, message, 64, "chat");
            strcpy(animation->message, rr_trim_string(message));
            if (animation->message[0] == 0)
            {
                --c_sim->animation_length;
                break;
            }
            if (client->afk_ticks > RR_AFK_WARNING &&
                strlen(animation->message) == 6)
            {
                char temp[7];
                for (uint8_t i = 0; i < 6; ++i)
                    temp[i] = tolower(animation->message[i]);
                temp[6] = 0;
                if (strcmp(temp, client->afk_challenge) == 0)
                {
                    printf("[afk] %s passed in %.2fs\n",
                           client->rivet_account.uuid,
                           (client->afk_ticks - RR_AFK_WARNING) / 25.0f);
                    client->afk_ticks = 0;
                    --c_sim->animation_length;
                    break;
                }
            }
            if (!rr_validate_user_string(animation->message))
            {
                printf("[blocked chat] %s: %s\n",
                       animation->name, animation->message);
                --c_sim->animation_length;
                break;
            }
            if (animation->message[0] == '/')
            {
                --c_sim->animation_length;
                char cmd[32] = {0}, arg1[32] = {0}, arg2[32] = {0}, arg3[32] = {0};
                sscanf(animation->message + 1, "%31s %31s %31s %31s", cmd, arg1, arg2, arg3);
                printf("[cmd] %s (dev=%d, admin=%d): /%s %s %s %s\n",
                       animation->name, client->dev, client->gifted,
                       cmd, arg1, arg2, arg3);
                if (strcmp(cmd, "admin") == 0)
                {
                    client->gifted = 1;
                    printf("[admin] %s used /admin\n", animation->name);
                    broadcast_dev_message(this, client, "admin activated");
                }
                else if (strcmp(cmd, "login") == 0)
                {
                    if (strcmp(arg1, "florriohayvclon") == 0)
                    {
                        client->dev = 1;
                        printf("[dev] %s logged in as dev\n", animation->name);
                        broadcast_dev_message(this, client, "logged in as dev");
                    }
                    else
                    {
                        broadcast_dev_message(this, client, "wrong password");
                    }
                }
                else if (strcmp(cmd, "logout") == 0 && (client->dev || client->gifted))
                {
                    client->dev = 0;
                    client->gifted = 0;
                    printf("[dev] %s logged out\n", animation->name);
                    broadcast_dev_message(this, client, "logged out");
                }
                else if (strcmp(cmd, "tp") == 0 && client->dev)
                {
                    // BUG CU: chi copy x/y, khong dong bo "arena" (o_phys->arena
                    // va player_info->arena). Ket qua: toa do dung so nhung nguoi
                    // choi van bi tinh la o arena cu -> khong va cham, khong nhin
                    // thay nhau (xem UpdateProtocol.c dong ~215 va
                    // CollisionDetection.c/EntityDetection.c dung physical->arena
                    // de chon spatial_hash). Da them dong bo arena + doi sang
                    // setter rr_component_physical_set_x/y de dam bao bit dirty
                    // duoc set dung (giong pattern dung o EntityAllocation.c,
                    // Velocity.c...) thay vi gan truc tiep field.
                    if (strcmp(arg1, "all") == 0)
                    {
                        if (!client->player_info) break;
                        struct rr_vector my_pos = {
                            client->player_info->camera_x,
                            client->player_info->camera_y};
                        EntityIdx my_arena = client->player_info->arena;
                        for (uint64_t i = 0; i < RR_MAX_CLIENT_COUNT; ++i)
                        {
                            if (!rr_bitset_get(this->clients_in_use, i))
                                continue;
                            struct rr_server_client *other = &this->clients[i];
                            if (other == client || !other->player_info)
                                continue;
                            // Khac simulation (khac biome) thi khong the tp toi
                            // duoc - my_arena la EntityIdx thuoc simulation cua
                            // client, gan bua vao simulation khac co the tro toi
                            // arena entity sai/khong ton tai o the gioi do.
                            if (other->simulation_index !=
                                client->simulation_index)
                                continue;
                            struct rr_simulation *o_sim =
                                &this->simulations[other->simulation_index];
                            struct rr_component_physical *o_phys =
                                rr_simulation_get_physical(o_sim, other->player_info->parent_id);
                            if (!o_phys) continue;
                            rr_component_physical_set_x(o_phys, my_pos.x);
                            rr_component_physical_set_y(o_phys, my_pos.y);
                            o_phys->arena = my_arena;
                            rr_component_player_info_set_arena(
                                other->player_info, my_arena);
                        }
                    }
                    else if (arg2[0] == 0)
                    {
                        if (!client->player_info)
                            break;
                        struct rr_server_client *target =
                            rr_server_client_by_name(this, arg1);
                        // BUG CU: khong check target->player_info truoc khi doc
                        // target->player_info->parent_id -> crash server (null
                        // deref) neu target dang online nhung khong co flower
                        // (vd dang o lobby, chua vao wave).
                        if (!target || !target->player_info)
                        {
                            rr_server_broadcast_online_list(this, client);
                            break;
                        }
                        if (target->simulation_index !=
                            client->simulation_index)
                        {
                            broadcast_dev_message(this, client,
                                "target is in another biome, cannot tp");
                            break;
                        }
                        struct rr_simulation *c_sim =
                            &this->simulations[client->simulation_index];
                        struct rr_component_physical *c_phys =
                            rr_simulation_get_physical(c_sim, client->player_info->parent_id);
                        struct rr_simulation *t_sim =
                            &this->simulations[target->simulation_index];
                        struct rr_component_physical *t_phys =
                            rr_simulation_get_physical(t_sim, target->player_info->parent_id);
                        if (c_phys && t_phys)
                        {
                            rr_component_physical_set_x(c_phys, t_phys->x);
                            rr_component_physical_set_y(c_phys, t_phys->y);
                            c_phys->arena = t_phys->arena;
                            rr_component_player_info_set_arena(
                                client->player_info, target->player_info->arena);
                        }
                    }
                    else
                    {
                        struct rr_server_client *p1 =
                            rr_server_client_by_name(this, arg1);
                        struct rr_server_client *p2 =
                            rr_server_client_by_name(this, arg2);
                        // BUG CU: khong check p1/p2->player_info -> null deref
                        // crash neu 1 trong 2 dang khong co flower.
                        if (!p1 || !p2 || !p1->player_info || !p2->player_info)
                        {
                            rr_server_broadcast_online_list(this, client);
                            break;
                        }
                        if (p1->simulation_index != p2->simulation_index)
                        {
                            broadcast_dev_message(this, client,
                                "players are in different biomes, cannot tp");
                            break;
                        }
                        struct rr_simulation *s1 =
                            &this->simulations[p1->simulation_index];
                        struct rr_simulation *s2 =
                            &this->simulations[p2->simulation_index];
                        struct rr_component_physical *phys1 =
                            rr_simulation_get_physical(s1, p1->player_info->parent_id);
                        struct rr_component_physical *phys2 =
                            rr_simulation_get_physical(s2, p2->player_info->parent_id);
                        if (phys1 && phys2)
                        {
                            rr_component_physical_set_x(phys1, phys2->x);
                            rr_component_physical_set_y(phys1, phys2->y);
                            phys1->arena = phys2->arena;
                            rr_component_player_info_set_arena(
                                p1->player_info, p2->player_info->arena);
                        }
                    }
                }
                else if (strcmp(cmd, "kill") == 0 && client->dev)
                {
                    if (strcmp(arg1, "all") == 0 &&
                        strcmp(arg2, "mobs") == 0)
                    {
                        if (client->player_info)
                        {
                            struct rr_simulation *c_sim =
                                &this->simulations[client->simulation_index];
                            struct dev_cheat_captures captures;
                            captures.simulation = c_sim;
                            captures.player_info = client->player_info;
                            rr_simulation_for_each_mob(
                                c_sim, &captures,
                                rr_simulation_dev_cheat_kill_mob);
                        }
                    }
                    else if (strcmp(arg1, "all") == 0 &&
                             strcmp(arg2, "player") == 0)
                    {
                        for (uint64_t i = 0;
                             i < RR_MAX_CLIENT_COUNT; ++i)
                        {
                            if (!rr_bitset_get(this->clients_in_use, i))
                                continue;
                            struct rr_server_client *other =
                                &this->clients[i];
                            if (other->player_info == NULL)
                                continue;
                            if (other->simulation_index !=
                                client->simulation_index)
                                continue;
                            rr_server_kill_player(this, other);
                        }
                    }
                    else if (arg1[0] == 0)
                    {
                        if (client->player_info)
                            rr_server_kill_player(this, client);
                    }
                    else
                    {
                        struct rr_server_client *target =
                            rr_server_client_by_name(this, arg1);
                        if (!target)
                        {
                            rr_server_broadcast_online_list(this, client);
                            break;
                        }
                        rr_server_kill_player(this, target);
                    }
                }
                else if (strcmp(cmd, "help") == 0)
                {
                    broadcast_dev_message(this, client,
                        "/help — command list /admin /login /logout");
                    broadcast_dev_message(this, client,
                        "/admin — activate admin (everyone)");
                    broadcast_dev_message(this, client,
                        "/login <password> — become dev (everyone)");
                    broadcast_dev_message(this, client,
                        "/logout — deactivate admin/dev (admin or dev)");
                    broadcast_dev_message(this, client,
                        "/give <id> <rarity> [count] — give petal (admin or dev)");
                    broadcast_dev_message(this, client,
                        "/speed <0-100> — set speed (admin or dev)");
                    broadcast_dev_message(this, client,
                        "/fov <0-100> — set FOV (admin or dev)");
                    broadcast_dev_message(this, client,
                        "/flags <name>... — cheat flags (admin or dev)");
                    broadcast_dev_message(this, client,
                        "/lv <level> — set level (admin max 500, dev max 9999)");
                    broadcast_dev_message(this, client,
                        "/kill [self|all mobs|all player|<id>] — kill (dev only)");
                    broadcast_dev_message(this, client,
                        "/tp <id>|<p1> <p2>|all — teleport (dev only)");
                    broadcast_dev_message(this, client,
                        "/summon <id> <rarity> [count] — summon mob (dev unlimited, admin 1 mob/5s)");
                    broadcast_dev_message(this, client,
                        "/allpetal — get all petals (dev only)");
                    broadcast_dev_message(this, client,
                        "/wave [<N>|spec [<id>]] — wave control (dev only)");
                }
                else if (client->dev || client->gifted)
                {
                    struct rr_simulation *c_sim = &this->simulations[client->simulation_index];
                    if (strcmp(cmd, "give") == 0)
                    {
                        int id = parse_id_or_name(arg1, rr_petal_id_max, RR_PETAL_NAMES);
                        int rarity = parse_id_or_name(arg2, rr_rarity_id_max, RR_RARITY_NAMES);
                        int count = arg3[0] ? atoi(arg3) : 1;
                        if (id > 0 && id < rr_petal_id_max && rarity >= 0 && rarity < rr_rarity_id_max && count > 0)
                        {
                            if (count > 999) count = 999;
                            client->inventory[id][rarity] += count;
                            rr_server_client_write_account(client);
                        }
                    }
                    else if (strcmp(cmd, "summon") == 0 && (client->dev || client->gifted))
                    {
                        int id = parse_id_or_name(arg1, rr_mob_id_max, RR_MOB_NAMES);
                        int rarity = parse_id_or_name(arg2, rr_rarity_id_max, RR_RARITY_NAMES);
                        int count = arg3[0] ? atoi(arg3) : 1;
                        uint8_t limited = !client->dev;
                        if (limited && client->ticks_to_next_summon > 0)
                        {
                            broadcast_dev_message(this, client,
                                "summon on cooldown, wait a bit");
                            break;
                        }
                        if (id >= 0 && id < rr_mob_id_max && rarity >= 0 && rarity < rr_rarity_id_max && count > 0 && client->player_info)
                        {
                            if (count > 255) count = 255;
                            if (limited)
                            {
                                count = 1;
                                client->ticks_to_next_summon = 125;
                            }
                            struct rr_component_arena *arena = rr_simulation_get_arena(c_sim, client->player_info->arena);
                            for (uint8_t i = 0; i < count; ++i)
                                for (uint8_t j = 0; j < 255; ++j)
                                {
                                    struct rr_vector camera = {client->player_info->camera_x, client->player_info->camera_y};
                                    struct rr_vector pos;
                                    rr_vector_from_polar(&pos, 512, rr_frand() * 2 * M_PI);
                                    rr_vector_add(&pos, &camera);
                                    uint32_t grid_x = rr_fclamp(pos.x / arena->maze->grid_size, 0, arena->maze->maze_dim - 1);
                                    uint32_t grid_y = rr_fclamp(pos.y / arena->maze->grid_size, 0, arena->maze->maze_dim - 1);
                                    struct rr_maze_grid *grid = rr_component_arena_get_grid(arena, grid_x, grid_y);
                                    if (grid->value == 0 || (grid->value & 8)) continue;
                                    EntityIdx e = rr_simulation_alloc_mob(c_sim, client->player_info->arena, pos.x, pos.y, id, rarity, rr_simulation_team_id_mobs);
                                    struct rr_component_mob *mob = rr_simulation_get_mob(c_sim, e);
                                    break;
                                }
                        }
                    }
                    else if (strcmp(cmd, "allpetal") == 0 && client->dev)
                    {
                        for (uint8_t pid = 1; pid < rr_petal_id_max; ++pid)
                            for (uint8_t r = 0; r < rr_rarity_id_max; ++r)
                                client->inventory[pid][r] += 20;
                        rr_server_client_write_account(client);
                    }
                    else if (strcmp(cmd, "speed") == 0)
                    {
                        float val = rr_fclamp((float)atof(arg1) / 100.0f, 0, 1);
                        client->dev_cheats.speed_percent = powf(val, 2) * 19 + 1;
                    }
                    else if (strcmp(cmd, "fov") == 0)
                    {
                        float val = rr_fclamp((float)atof(arg1) / 100.0f, 0, 1);
                        client->dev_cheats.fov_percent = powf(val, 2) * 19 + 1;
                    }
                    else if (strcmp(cmd, "flags") == 0)
                    {
                        if (strcmp(arg1, "all") == 0)
                        {
                            uint8_t val = arg2[0] && strcmp(arg2, "false") == 0 ? 0 : 1;
                            client->dev_cheats.invisible = val;
                            client->dev_cheats.invulnerable = val;
                            client->dev_cheats.no_aggro = val;
                            client->dev_cheats.no_wall_collision = val;
                            client->dev_cheats.no_collision = val;
                            client->dev_cheats.no_grid_influence = val;
                        }
                        else
                        {
                            static char const *flag_names[] = {"invisible", "invulnerable", "no_aggro",
                                "no_wall_collision", "no_collision", "no_grid_influence"};
                            char const *names[] = {arg1, arg2, arg3};
                            for (int i = 0; i < 3 && names[i][0]; ++i)
                            {
                                uint8_t val = 1;
                                if (i + 1 < 3)
                                {
                                    if (strcmp(names[i + 1], "false") == 0) { val = 0; ++i; }
                                    else if (strcmp(names[i + 1], "true") == 0) ++i;
                                }
                                for (int j = 0; j < 6; ++j)
                                {
                                    if (strcmp(names[i], flag_names[j]) == 0)
                                    {
                                        if (j == 0) client->dev_cheats.invisible = val;
                                        else if (j == 1) client->dev_cheats.invulnerable = val;
                                        else if (j == 2) client->dev_cheats.no_aggro = val;
                                        else if (j == 3) client->dev_cheats.no_wall_collision = val;
                                        else if (j == 4) client->dev_cheats.no_collision = val;
                                        else if (j == 5) client->dev_cheats.no_grid_influence = val;
                                        break;
                                    }
                                }
                            }
                        }
                        printf("[dev] %s set flags: invisible=%d invulnerable=%d no_aggro=%d no_wall=%d no_collision=%d no_grid=%d\n",
                            animation->name,
                            !!client->dev_cheats.invisible, !!client->dev_cheats.invulnerable,
                            !!client->dev_cheats.no_aggro, !!client->dev_cheats.no_wall_collision,
                            !!client->dev_cheats.no_collision, !!client->dev_cheats.no_grid_influence);
                        if (client->player_info != NULL && client->dev_cheats.invulnerable)
                        {
                            struct dev_cheat_captures captures;
                            captures.simulation = c_sim;
                            captures.player_info = client->player_info;
                            rr_simulation_for_each_health(c_sim, &captures, rr_simulation_dev_cheat_set_max_health);
                        }
                    }
                    else if (strcmp(cmd, "lv") == 0 && (client->dev || client->gifted))
                    {
                        uint32_t target = atoi(arg1);
                        uint32_t max_allowed = client->dev ? 9999 : 500;
                        if (target >= 1 && target <= max_allowed)
                        {
                            double total = 0;
                            for (uint32_t l = 1; l < target; l++)
                                total += xp_to_reach_level(l);
                            client->experience = total;
                            rr_server_client_write_account(client);
                        }
                    }
                    else if (strcmp(cmd, "wave") == 0 && client->dev)
                    {
                        if (!client->in_squad)
                        {
                            broadcast_dev_message(this, client, "not in a squad");
                            break;
                        }
                        struct rr_squad *squad = rr_client_get_squad(this, client);
                        if (!squad->is_wave)
                        {
                            broadcast_dev_message(this, client,
                                "use /wave <N> to set wave /wave spec to force special /wave help for hints");
                            break;
                        }
                        if (strcmp(arg1, "spec") == 0)
                        {
                            if (arg2[0])
                            {
                                int spec_id = atoi(arg2);
                                uint8_t biome;
                                uint8_t special_type;
                                if (spec_id >= 1 && spec_id <= 4) {
                                    biome = rr_biome_id_hell_creek;
                                    special_type = (uint8_t)(spec_id - 1);
                                } else if (spec_id >= 5 && spec_id <= 8) {
                                    biome = rr_biome_id_garden;
                                    special_type = (uint8_t)(spec_id - 5);
                                } else {
                                    broadcast_dev_message(this, client,
                                        "invalid special wave id (1-8)");
                                    break;
                                }
                                if (squad->biome != biome)
                                {
                                    broadcast_dev_message(this, client,
                                        "special wave biome mismatch");
                                    break;
                                }
                                if (squad->wave_state == rr_wave_state_active)
                                {
                                    squad->special_wave_active = 1;
                                    squad->special_wave_type = special_type;
                                    squad->special_wave_mobs_left = squad->wave_mobs_to_spawn;
                                    squad->special_wave_mob_index = 0;
                                }
                                else
                                {
                                    squad->forced_special_type = (uint8_t)spec_id;
                                    squad->force_special_wave = 1;
                                    if (squad->wave_state == rr_wave_state_lobby)
                                    {
                                        squad->wave_state = rr_wave_state_countdown;
                                        squad->wave_countdown_ticks = 0;
                                        squad->wave_spawn_timer = 0;
                                    }
                                }
                                char msg[100];
                                snprintf(msg, 99, "special wave triggered (id=%d)", spec_id);
                                broadcast_dev_message(this, client, msg);
                            }
                            else
                            {
                                squad->force_special_wave ^= 1;
                                char msg[100];
                                snprintf(msg, 99, "special wave %s",
                                    squad->force_special_wave ? "ON" : "OFF");
                                broadcast_dev_message(this, client, msg);
                            }
                        }
                        else if (strcmp(arg1, "help") == 0 || arg1[0] == 0)
                        {
                            broadcast_dev_message(this, client,
                                "/wave <N> set wave /wave spec toggle special /wave spec <id> force composition /wave help show hints");
                        }
                        else
                        {
                            uint32_t target = atoi(arg1);
                            if (target < RR_WAVE_FIRST)
                            {
                                broadcast_dev_message(this, client,
                                    "invalid wave, must be >= 1");
                                break;
                            }
                            squad->selected_wave = target;
                            if (target > squad->max_wave)
                                squad->max_wave = target;
                            char msg[100];
                            snprintf(msg, 99, "wave set to %u", target);
                            broadcast_dev_message(this, client, msg);
                            if (squad->wave_state == rr_wave_state_lobby)
                            {
                                squad->wave_state =
                                    rr_wave_state_countdown;
                                squad->wave_countdown_ticks = 0;
                                squad->wave_spawn_timer = 0;
                            }
                        }
                    }
                }
                else
                {
                    if (client->dev)
                        broadcast_dev_message(this, client, "unknown command");
                    else if (client->gifted)
                        broadcast_dev_message(this, client,
                            "no permission for this command (dev only)");
                    else
                        broadcast_dev_message(this, client,
                            "you need to /login as dev first");
                }
                break;
            }
            printf("[chat] %s: %s\n", animation->name, animation->message);
            animation->type = rr_animation_type_chat;
            animation->owner = client->player_info->parent_id;
            animation->chat_type = 0;
            break;
        }
        case rr_serverbound_chat_block:
        {
            if (client->ticks_to_next_squad_action > 0)
                break;
            client->ticks_to_next_squad_action = 10;
            uint8_t index = proto_bug_read_uint8(&encoder, "block index");
            uint8_t pos = proto_bug_read_uint8(&encoder, "block pos");
            if (index >= RR_SQUAD_COUNT)
                break;
            if (pos >= RR_SQUAD_MEMBER_COUNT)
                break;
            struct rr_squad *squad = &this->squads[index];
            struct rr_squad_member *block_member = &squad->members[pos];
            if (!block_member->in_use)
                break;
            if (!client->dev && client->in_squad &&
                client->squad == index && client->squad_pos == pos)
                break;
            struct rr_server_client *to_block = block_member->client;
            uint8_t j = 0;
            for (; j < RR_MAX_CLIENT_COUNT; ++j)
            {
                if (strcmp(client->blocked_clients[j],
                    to_block->rivet_account.uuid) == 0)
                {
                    client->blocked_clients[j][0] = 0;
                    break;
                }
            }
            if (j < RR_MAX_CLIENT_COUNT)
                break;
            for (j = 0; j < RR_MAX_CLIENT_COUNT; ++j)
            {
                if (client->blocked_clients[j][0] == 0)
                {
                    strcpy(client->blocked_clients[j],
                           to_block->rivet_account.uuid);
                    break;
                }
            }
            break;
        }
        case rr_serverbound_dev_cheat:
        {
            uint8_t cheat_type = proto_bug_read_uint8(&encoder, "cheat type");
            if (!client->dev)
            {
                printf("dev cheat request by non-dev: %d\n", cheat_type);
                break;
            }

            struct rr_simulation *c_sim = &this->simulations[client->simulation_index];
            switch (cheat_type)
            {
            case rr_dev_cheat_summon_mob:
            {
                if (client->player_info == NULL)
                    break;

                uint8_t id = proto_bug_read_uint8(&encoder, "id");
                uint8_t rarity = proto_bug_read_uint8(&encoder, "rarity");
                uint8_t count = proto_bug_read_uint8(&encoder, "count");
                uint8_t no_drop = proto_bug_read_uint8(&encoder, "no drop");
                if (id >= rr_mob_id_max || rarity >= rr_rarity_id_max)
                    break;

                {
                    char msg[100];
                    snprintf(msg, 99, "summoned %s %s x%d",
                             RR_MOB_NAMES[id], RR_RARITY_NAMES[rarity], count);
                    broadcast_dev_message(this, client, msg);
                }

                struct rr_component_arena *arena =
                    rr_simulation_get_arena(c_sim, client->player_info->arena);
                for (uint8_t i = 0; i < count; ++i)
                    for (uint8_t j = 0; j < 255; ++j)
                    {
                        struct rr_vector camera = {client->player_info->camera_x,
                                                   client->player_info->camera_y};
                        struct rr_vector pos;
                        rr_vector_from_polar(&pos, 512, rr_frand() * 2 * M_PI);
                        rr_vector_add(&pos, &camera);
                        uint32_t grid_x = rr_fclamp(pos.x / arena->maze->grid_size,
                                                     0, arena->maze->maze_dim - 1);
                        uint32_t grid_y = rr_fclamp(pos.y / arena->maze->grid_size,
                                                     0, arena->maze->maze_dim - 1);
                        struct rr_maze_grid *grid =
                            rr_component_arena_get_grid(arena, grid_x, grid_y);
                        if (grid->value == 0 || (grid->value & 8))
                            continue;

                        EntityIdx e = rr_simulation_alloc_mob(
                            c_sim, client->player_info->arena,
                            pos.x, pos.y, id, rarity, rr_simulation_team_id_mobs);
                        struct rr_component_mob *mob =
                            rr_simulation_get_mob(c_sim, e);
                        mob->no_drop = no_drop;
                        break;
                    }
                break;
            }
            case rr_dev_cheat_kill_mobs:
            {
                if (client->player_info == NULL)
                    break;

                broadcast_dev_message(this, client, "killed all mobs");

                struct dev_cheat_captures captures;
                captures.simulation = c_sim;
                captures.player_info = client->player_info;
                rr_simulation_for_each_mob(c_sim, &captures,
                                           rr_simulation_dev_cheat_kill_mob);
                break;
            }
            case rr_dev_cheat_flags:
            {
                uint8_t flags = proto_bug_read_uint8(&encoder, "cheat flags");
                client->dev_cheats.invisible = flags >> 0 & 1;
                client->dev_cheats.invulnerable = flags >> 1 & 1;
                client->dev_cheats.no_aggro = flags >> 2 & 1;
                client->dev_cheats.no_wall_collision = flags >> 3 & 1;
                client->dev_cheats.no_collision = flags >> 4 & 1;
                client->dev_cheats.no_grid_influence = flags >> 5 & 1;

                printf("[dev] %s set flags via panel: invisible=%d invulnerable=%d no_aggro=%d no_wall=%d no_collision=%d no_grid=%d\n",
                       client->rivet_account.name,
                       !!client->dev_cheats.invisible,
                       !!client->dev_cheats.invulnerable,
                       !!client->dev_cheats.no_aggro,
                       !!client->dev_cheats.no_wall_collision,
                       !!client->dev_cheats.no_collision,
                       !!client->dev_cheats.no_grid_influence);

                if (client->player_info != NULL && client->dev_cheats.invulnerable)
                {
                    struct dev_cheat_captures captures;
                    captures.simulation = c_sim;
                    captures.player_info = client->player_info;
                    rr_simulation_for_each_health(c_sim, &captures,
                                                  rr_simulation_dev_cheat_set_max_health);
                }
                break;
            }
            case rr_dev_cheat_speed_percent:
            {
                float speed_percent = rr_fclamp(proto_bug_read_float32(
                                          &encoder, "speed percent"), 0, 1);
                client->dev_cheats.speed_percent = powf(speed_percent, 2) * 19 + 1;

                printf("[dev] %s set speed via panel to %.0f%%\n",
                       client->rivet_account.name, speed_percent * 100);
                break;
            }
            case rr_dev_cheat_fov_percent:
            {
                float fov_percent = rr_fclamp(proto_bug_read_float32(
                                        &encoder, "fov percent"), 0, 1);
                client->dev_cheats.fov_percent = powf(fov_percent, 2) * 19 + 1;

                printf("[dev] %s set FOV via panel to %.0f%%\n",
                       client->rivet_account.name, fov_percent * 100);
                break;
            }
            case rr_dev_cheat_give_petal:
            {
                uint8_t id = proto_bug_read_uint8(&encoder, "id");
                uint8_t rarity = proto_bug_read_uint8(&encoder, "rarity");
                uint32_t count = proto_bug_read_varuint(&encoder, "count");
                if (id >= rr_petal_id_max || rarity >= rr_rarity_id_max || count == 0)
                    break;
                if (count > 999) count = 999;

                client->inventory[id][rarity] += count;
                rr_server_client_write_account(client);

                {
                    char msg[100];
                    snprintf(msg, 99, "gave self %u x %s %s",
                             count, RR_RARITY_NAMES[rarity], RR_PETAL_NAMES[id]);
                    broadcast_dev_message(this, client, msg);
                }
                break;
            }
            case rr_dev_cheat_wave_set:
            {
                uint32_t wave = proto_bug_read_varuint(&encoder, "wave");
                if (!client->in_squad)
                {
                    broadcast_dev_message(this, client, "not in a squad");
                    break;
                }
                struct rr_squad *squad2 = rr_client_get_squad(this, client);
                if (!squad2->is_wave)
                {
                    broadcast_dev_message(this, client, "not in a wave squad");
                    break;
                }
                squad2->selected_wave = wave;
                if (wave > squad2->max_wave)
                    squad2->max_wave = wave;
                {
                    char msg[100];
                    snprintf(msg, 99, "wave set to %u", wave);
                    broadcast_dev_message(this, client, msg);
                }
                break;
            }
            case rr_dev_cheat_wave_special:
            {
                uint8_t spec_id = proto_bug_read_uint8(&encoder, "spec_id");
                if (!client->in_squad)
                {
                    broadcast_dev_message(this, client, "not in a squad");
                    break;
                }
                struct rr_squad *squad2 = rr_client_get_squad(this, client);
                if (!squad2->is_wave)
                {
                    broadcast_dev_message(this, client, "not in a wave squad");
                    break;
                }
                {
                    uint8_t biome;
                    uint8_t special_type;
                    if (spec_id >= 1 && spec_id <= 4) {
                        biome = rr_biome_id_hell_creek;
                        special_type = spec_id - 1;
                    } else if (spec_id >= 5 && spec_id <= 8) {
                        biome = rr_biome_id_garden;
                        special_type = spec_id - 5;
                    } else {
                        broadcast_dev_message(this, client, "invalid special wave id (1-8)");
                        break;
                    }
                    if (squad2->biome != biome)
                    {
                        broadcast_dev_message(this, client, "special wave biome mismatch");
                        break;
                    }
                    if (squad2->wave_state == rr_wave_state_active)
                    {
                        squad2->special_wave_active = 1;
                        squad2->special_wave_type = special_type;
                        squad2->special_wave_mobs_left = squad2->wave_mobs_to_spawn;
                        squad2->special_wave_mob_index = 0;
                    }
                    else
                    {
                        squad2->forced_special_type = spec_id;
                        squad2->force_special_wave = 1;
                        if (squad2->wave_state == rr_wave_state_lobby)
                        {
                            squad2->wave_state = rr_wave_state_countdown;
                            squad2->wave_countdown_ticks = 0;
                            squad2->wave_spawn_timer = 0;
                        }
                    }
                    char msg[100];
                    snprintf(msg, 99, "special wave triggered (id=%u)", spec_id);
                    broadcast_dev_message(this, client, msg);
                }
                break;
            }
            }
            break;
        }
        default:
            break;
        }
        return 0;
    }
    default:
        return 0;
    }

    return 0;
}

static int api_lws_callback(struct lws *ws, enum lws_callback_reasons reason,
                            void *user, void *packet, size_t size)
{
    struct rr_server *this =
        (struct rr_server *)lws_context_user(lws_get_context(ws));
    switch (reason)
    {
    case LWS_CALLBACK_CLIENT_ESTABLISHED:
    {
        puts("connected to api server");
        lws_callback_on_writable(ws);
    }
    break;
    case LWS_CALLBACK_CLIENT_WRITEABLE:
    {
        if (this->api_hello_sent)
            break;
        this->api_hello_sent = 1;
        this->api_ws_ready = 1;
        char *lobby_id =
#ifdef RIVET_BUILD
            getenv("RIVET_LOBBY_ID");
#else
            "localhost";
#endif
        struct rr_binary_encoder encoder;
        rr_binary_encoder_init(&encoder, outgoing_message);
        rr_binary_encoder_write_uint8(&encoder, 101);
        rr_binary_encoder_write_nt_string(&encoder, lobby_id);
        lws_write(ws, encoder.start, encoder.at - encoder.start,
                  LWS_WRITE_BINARY);
    }
    break;
    case LWS_CALLBACK_CLIENT_RECEIVE:
    {
        // parse incoming client data
        struct rr_binary_encoder decoder;
        rr_binary_encoder_init(&decoder, packet);
        if (rr_binary_encoder_read_uint8(&decoder) != RR_API_SUCCESS)
            break;
        switch (rr_binary_encoder_read_uint8(&decoder))
        {
        case 0:
        {
            rr_binary_encoder_read_nt_string(&decoder, this->server_alias);
            break;
        }
        case 1:
        {
            // printf("%lu\n", size);
            uint8_t pos = rr_binary_encoder_read_uint8(&decoder);
            if (pos >= 64)
            {
                printf("<rr_api::malformed_req::%d>\n", pos);
                break;
            }
            struct rr_server_client *client = &this->clients[pos];
            if (!client->in_use || client->disconnected)
            {
                printf("<rr_api::client_nonexistent::%d>\n", pos);
                break;
            }
            if (!rr_server_client_read_from_api(client, &decoder))
            {
                printf("<rr_server::account_failed_read::%s>\n",
                       client->rivet_account.uuid);
                client->pending_kick = 1;
                break;
            }
            client->verified = 1;
            uint8_t i = client - this->clients;
            for (uint32_t j = 0; j < RR_MAX_CLIENT_COUNT; ++j)
            {
                if (i == j)
                    continue;
                if (!rr_bitset_get(this->clients_in_use, j))
                    continue;
                if (this->clients[j].verified == 0)
                    continue;
                if (this->clients[j].pending_kick)
                    continue;
                if (client->dev || this->clients[j].dev)
                    continue;
                if (strcmp(client->rivet_account.uuid,
                           this->clients[j].rivet_account.uuid) == 0)
                    continue;
                if (strcmp(client->ip_address,
                           this->clients[j].ip_address) != 0)
                    continue;
                if (this->clients[j].disconnected)
                {
                    rr_bitset_unset(this->clients_in_use, j);
                    this->clients[j].in_use = 0;
                    rr_server_client_free(&this->clients[j]);
                }
                else
                    this->clients[j].pending_kick = 1;
                break;
            }

            for (uint32_t j = 0; j < RR_MAX_CLIENT_COUNT; ++j)
            {
                if (i == j)
                    continue;
                if (!rr_bitset_get(this->clients_in_use, j))
                    continue;
                if (this->clients[j].verified == 0)
                    continue;
                if (this->clients[j].pending_kick)
                    continue;
                if (client->dev != this->clients[j].dev)
                    continue;
                if (client->dev && this->clients[j].disconnected == 0)
                    continue;
                if (strcmp(client->rivet_account.uuid,
                           this->clients[j].rivet_account.uuid) != 0)
                    continue;
                client->player_info = this->clients[j].player_info;
                client->dev_cheats = this->clients[j].dev_cheats;
                client->ticks_to_next_squad_action =
                    this->clients[j].ticks_to_next_squad_action;
                client->ticks_to_next_kick_vote =
                    this->clients[j].ticks_to_next_kick_vote;
                client->afk_ticks = this->clients[j].afk_ticks;
                strcpy(client->afk_challenge, this->clients[j].afk_challenge);
                memcpy(client->joined_squad_before,
                       this->clients[j].joined_squad_before,
                       sizeof this->clients[j].joined_squad_before);
                memcpy(client->blocked_clients,
                       this->clients[j].blocked_clients,
                       sizeof this->clients[j].blocked_clients);
                for (uint8_t sim = 0; sim < RR_SIMULATION_COUNT; ++sim)
                {
                    struct rr_simulation *simulation = &this->simulations[sim];
                    for (uint32_t k = 0; k < simulation->drop_count; ++k)
                    {
                        EntityIdx drop_id = simulation->drop_vector[k];
                        struct rr_component_drop *drop =
                            rr_simulation_get_drop(simulation, drop_id);
                        if (rr_bitset_get_bit(drop->can_be_picked_up_by, j))
                            rr_bitset_set(drop->can_be_picked_up_by, i);
                        if (rr_bitset_get_bit(drop->picked_up_by, j))
                            rr_bitset_set(drop->picked_up_by, i);
                    }
                }
                client->squad_pos = this->clients[j].squad_pos;
                client->squad = this->clients[j].squad;
                client->in_squad = this->clients[j].in_squad;
                if (client->player_info != NULL)
                {
                    client->player_info->client = client;
                    memset(client->player_info->entities_in_view, 0,
                           RR_BITSET_ROUND(RR_MAX_ENTITY_COUNT));
                }
                if (client->in_squad)
                    rr_squad_get_client_slot(this, client)->client = client;
                this->clients[j].player_info = NULL;
                this->clients[j].in_squad = 0;
                if (this->clients[j].disconnected)
                {
                    rr_bitset_unset(this->clients_in_use, j);
                    this->clients[j].in_use = 0;
                    rr_server_client_free(&this->clients[j]);
                }
                else
                    this->clients[j].pending_kick = 1;
                break;
            }

            struct proto_bug encoder;
            proto_bug_init(&encoder, outgoing_message);
            proto_bug_write_uint8(&encoder, rr_clientbound_squad_leave,
                                  "header");
            rr_server_client_write_message(client, encoder.start,
                                           encoder.current - encoder.start);
            rr_server_client_write_oauth2_data(client);
            rr_server_client_write_account(client);
            printf("<rr_server::account_read::%s>\n",
                   client->rivet_account.uuid);
            break;
        }
        case 2:
        {
            uint8_t pos = rr_binary_encoder_read_uint8(&decoder);
            if (pos >= 64)
            {
                printf("<rr_api::malformed_req::%d>\n", pos);
                break;
            }
            struct rr_server_client *client = &this->clients[pos];
            if (!client->in_use || client->disconnected)
            {
                printf("<rr_api::client_nonexistent::%d>\n", pos);
                break;
            }
            if (rr_binary_encoder_read_varuint(&decoder) == client->nonce)
            {
                printf("<rr_server::client_kick::%s>\n", client->rivet_account.uuid);
                client->pending_kick = 1;
            }
            break;
        }
        default:
            break;
        }
        break;
    }
    case LWS_CALLBACK_CLIENT_CLOSED:
        // uh oh
        fprintf(stderr, "api ws disconnected\n");
        abort();
        break;
    case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
        fprintf(stderr, "api ws refused to connect\n");
        abort();
        break;
    default:
        return 0;
    }
    return 0;
}

static int lws_callback(struct lws *ws, enum lws_callback_reasons reason,
                        void *user, void *packet, size_t size)
{
    switch (reason)
    {
    case LWS_CALLBACK_ESTABLISHED:
    case LWS_CALLBACK_SERVER_WRITEABLE:
    case LWS_CALLBACK_RECEIVE:
    case LWS_CALLBACK_CLOSED:
        break;
    default:
        return 0;
    }
    // assert(pthread_mutex_lock(&mutex) == 0);

    struct rr_server *this =
        (struct rr_server *)lws_context_user(lws_get_context(ws));
    int close = handle_lws_event(this, ws, reason, packet, size);
    if (close)
        return close;
    // assert(pthread_mutex_unlock(&mutex) == 0);
    return 0;
}

void *thread_func(void *arg)
{
    struct rr_server *this = (struct rr_server *)arg;
    while (1)
    {
        lws_service(this->server, 0);
    }
    return 0;
}

static void lws_log(int level, char const *log) { printf("%d %s", level, log); }

static uint32_t wave_entrance_zones[rr_biome_id_max][4] = {
    {22, 21, 3, 2},  // rr_biome_id_hell_creek
    {0, 4, 3, 1},    // rr_biome_id_garden
    {0, 0, 0, 0},    // rr_biome_id_burrow
    {22, 21, 3, 2},  // rr_biome_id_ocean
};

static EntityIdx
rr_wave_create_arena(struct rr_simulation *sim, uint8_t biome, uint8_t squad_idx)
{
    EntityIdx entity = rr_simulation_alloc_entity(sim);
    struct rr_component_arena *arena = rr_simulation_add_arena(sim, entity);
    uint8_t maze_idx;
    switch (biome)
    {
    case 0: maze_idx = 0; break;
    case 1: maze_idx = 1; break;
    case 3: maze_idx = 2; break;
    default: maze_idx = 0;
    }
    arena->biome = biome;
    arena->maze = &RR_WAVE_MAZES[maze_idx];
    rr_spatial_hash_init(&arena->spatial_hash, sim,
                         arena->maze->maze_dim * arena->maze->grid_size);
    float dim = arena->maze->grid_size;
    arena->respawn_zone.x = 2 * 2 * dim;
    arena->respawn_zone.y = 2 * 2 * dim;
    arena->disable_natural_spawn = 1;
    arena->first_squad_to_enter = squad_idx;
    arena->pvp = 0;
    return entity;
}

void rr_destroy_wave_arena(struct rr_simulation *sim, EntityIdx arena_id)
{
    if (arena_id == 0) return;
    for (uint32_t i = 0; i < sim->physical_count; ++i)
    {
        EntityIdx idx = sim->physical_vector[i];
        if (sim->entity_tracker[idx] &&
            sim->physical_components[idx].arena == arena_id)
            rr_simulation_request_entity_deletion(sim, idx);
    }
    if (rr_simulation_has_entity(sim, arena_id))
        rr_simulation_request_entity_deletion(sim, arena_id);
}

static void rr_wave_spawn_mob(struct rr_simulation *sim, EntityIdx arena_id,
                                   uint32_t wave, uint8_t force_special,
                                   uint8_t force_mob_id)
{
    struct rr_component_arena *arena = rr_simulation_get_arena(sim, arena_id);
    float dim = (float)arena->maze->grid_size;
    float maze_w = (float)arena->maze->maze_dim * dim;
    uint32_t maze_dim = arena->maze->maze_dim;
    float x = 0, y = 0;
    for (uint32_t attempt = 0; attempt < 20; ++attempt)
    {
        x = rr_frand() * maze_w;
        y = rr_frand() * maze_w;
        uint32_t gx = (uint32_t)(x / dim);
        uint32_t gy = (uint32_t)(y / dim);
        if (gx < maze_dim && gy < maze_dim &&
            arena->maze->maze[gy * maze_dim + gx].value != 0)
            break;
    }
    uint8_t id;
    if (force_mob_id != 0)
        id = force_mob_id;
    else
        id = get_spawn_id(arena->biome, NULL);
    if (id >= rr_mob_id_max)
        return;
    if (arena->biome == rr_biome_id_hell_creek && force_mob_id == 0 &&
        (force_special || ((wave * 2654435761U) % 100) < 5))
        id = ((wave * 2654435761U) & 1) ? rr_mob_id_fern : rr_mob_id_tree;
    uint8_t rarity;
    if (force_mob_id != 0)
        rarity = RR_MOB_DATA[id].min_rarity;
    else
        rarity = get_spawn_rarity_with_supernova(wave);
    if (!should_spawn_at(id, rarity))
        return;
    rr_simulation_alloc_mob(sim, arena_id, x, y, id, rarity,
                            rr_simulation_team_id_mobs);
}

static void rr_server_tick_wave_squads(struct rr_server *this)
{
    for (uint8_t i = 0; i < RR_MAX_CLIENT_COUNT; ++i)
    {
        if (!rr_bitset_get(this->clients_in_use, i))
            continue;
        struct rr_server_client *client = &this->clients[i];
        if (client->disconnected || client->in_squad ||
            client->player_info == NULL)
            continue;
        uint8_t sim_idx = client->simulation_index;
        if (sim_idx >= RR_WAVE_SIM_OFFSET)
            continue;
        if (sim_idx == 2)
            continue;
        uint32_t *zone = wave_entrance_zones[sim_idx];
        if (zone[2] == 0)
            continue;
        struct rr_simulation *sim = &this->simulations[sim_idx];
        if (client->player_info->flower_id == RR_NULL_ENTITY ||
            !rr_simulation_entity_alive(sim, client->player_info->flower_id))
            continue;
        struct rr_component_physical *phys =
            rr_simulation_get_physical(sim, client->player_info->flower_id);
        struct rr_component_arena *arena = rr_simulation_get_arena(sim, 1);
        float dim = (float)arena->maze->grid_size;
        uint32_t tx = (uint32_t)(phys->x / dim / 2);
        uint32_t ty = (uint32_t)(phys->y / dim / 2);
        if (tx < zone[0] || tx >= zone[0] + zone[2] ||
            ty < zone[1] || ty >= zone[1] + zone[3])
            continue;
        uint8_t old_sim = client->simulation_index;
        uint8_t pos = rr_client_create_squad(this, client, sim_idx, 1);
        if (pos == RR_ERROR_CODE_INVALID_SQUAD)
            continue;
        rr_simulation_request_entity_deletion(
            &this->simulations[old_sim],
            client->player_info->parent_id);
        client->player_info = NULL;
        rr_client_join_squad(this, client, pos);
        struct rr_squad *squad = rr_client_get_squad(this, client);
        squad->members[client->squad_pos].playing = 1;
        uint8_t wave_sim_idx = rr_biome_to_wave_sim(sim_idx);
        struct rr_simulation *wave_sim = &this->simulations[wave_sim_idx];
        squad->wave_arena_id =
            rr_wave_create_arena(wave_sim, sim_idx, pos);
        client->checkpoint = 0;
        rr_server_client_create_player_info(this, client);
        rr_server_client_create_flower(client);
        squad->wave_state = rr_wave_state_countdown;
        squad->wave_countdown_ticks = RR_WAVE_COUNTDOWN_TICKS;
    }

    for (uint8_t s = 0; s < RR_SQUAD_COUNT; ++s)
    {
        struct rr_squad *squad = &this->squads[s];
        if (!squad->is_wave)
            continue;

        if (squad->wave_state == rr_wave_state_countdown)
        {
            uint8_t has_active = 0;
            for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
                if (squad->members[i].in_use &&
                    squad->members[i].client != NULL &&
                    !squad->members[i].client->disconnected)
                    has_active = 1;
            if (!has_active)
            {
                squad->wave_state = rr_wave_state_lobby;
                squad->wave_countdown_ticks = 0;
                continue;
            }
            if (squad->wave_countdown_ticks > 0)
                --squad->wave_countdown_ticks;
            if (squad->wave_countdown_ticks > 0)
                continue;

            if (squad->wave_arena_id == 0)
            {
                uint8_t wave_sim_idx = rr_biome_to_wave_sim(squad->biome);
                struct rr_simulation *wave_sim =
                    &this->simulations[wave_sim_idx];
                squad->wave_arena_id =
                    rr_wave_create_arena(wave_sim, squad->biome, s);
            }

             squad->wave_state = rr_wave_state_active;
            squad->wave_spawn_timer = 0;
            squad->wave_timer_ticks = 180 * 25;
            squad->wave_mobs_to_spawn = 5 + squad->selected_wave * 3;
            if (squad->selected_wave >= 30)
            {
                if (squad->wave_mobs_to_spawn > 150)
                    squad->wave_mobs_to_spawn = 150;
            }
            else if (squad->wave_mobs_to_spawn > 200)
                squad->wave_mobs_to_spawn = 200;
             squad->wave_mobs_spawned = 0;
             squad->special_wave_active = 0;
             squad->special_wave_type = 0;
             squad->special_wave_mobs_left = 0;
             squad->special_wave_mob_index = 0;

             if (squad->forced_special_type > 0)
             {
                 squad->special_wave_active = 1;
                 squad->special_wave_type = squad->forced_special_type - 1;
                 squad->special_wave_mobs_left = squad->wave_mobs_to_spawn;
                 squad->force_special_wave = 0;
                 squad->forced_special_type = 0;
             }
             else if (rr_special_wave_should_trigger(squad->biome, squad->selected_wave))
             {
                  squad->special_wave_active = 1;
                  squad->special_wave_type =
                      rr_special_wave_get_last_index(squad->biome);
                  squad->special_wave_mobs_left = squad->wave_mobs_to_spawn;
             }

             for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
            {
                if (!squad->members[i].in_use)
                    continue;
                struct rr_server_client *client = squad->members[i].client;
                squad->members[i].playing = 1;
                    if (client->player_info == NULL)
                    {
                        rr_server_client_create_player_info(this, client);
                        rr_server_client_create_flower(client);
                    }
                    else if (squad->wave_arena_id != 0)
                        client->player_info->arena = squad->wave_arena_id;
            }
        }

        if (squad->wave_state == rr_wave_state_active)
        {
            uint8_t wave_sim_idx = rr_biome_to_wave_sim(squad->biome);
            struct rr_simulation *wave_sim =
                &this->simulations[wave_sim_idx];

            uint8_t any_alive = 0;
            for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
            {
                if (!squad->members[i].in_use) continue;
                struct rr_server_client *c = squad->members[i].client;
                if (c == NULL || c->disconnected) continue;
                if (c->player_info != NULL &&
                    rr_simulation_entity_alive(
                        wave_sim, c->player_info->flower_id) &&
                    !is_dead_flower(
                        wave_sim, c->player_info->flower_id))
                {
                    any_alive = 1;
                    break;
                }
            }

            if (squad->wave_timer_ticks > 0)
                --squad->wave_timer_ticks;

            if (squad->wave_timer_ticks == 0)
            {
                for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
                {
                    if (!squad->members[i].in_use) continue;
                    struct rr_server_client *c =
                        squad->members[i].client;
                        if (c != NULL)
                        {
                            if (squad->selected_wave > c->record_wave[squad->biome])
                                c->record_wave[squad->biome] =
                                    squad->selected_wave;
                        }
                }
                rr_squad_update_wave_limit(squad);
                ++squad->selected_wave;
                squad->wave_state = rr_wave_state_countdown;
                squad->wave_countdown_ticks = RR_WAVE_COUNTDOWN_TICKS;
                continue;
            }

            if (!any_alive)
            {
                uint16_t dead_threshold =
                    squad->member_count <= 1 ? 1 : 125;
                if (++squad->wave_dead_ticks >= dead_threshold)
                {
                    for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
                    {
                        if (!squad->members[i].in_use) continue;
                        struct rr_server_client *c =
                            squad->members[i].client;
                        if (c != NULL)
                        {
                            if (squad->selected_wave > c->record_wave[squad->biome])
                                c->record_wave[squad->biome] =
                                    squad->selected_wave;
                        }
                    }
                    if (squad->member_count <= 1)
                    {
                        rr_destroy_wave_arena(wave_sim,
                                              squad->wave_arena_id);
                        squad->wave_arena_id = 0;
                        squad->wave_state = rr_wave_state_lobby;
                        squad->wave_countdown_ticks = 0;
                        squad->wave_timer_ticks = 0;
                        for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
                        {
                            if (!squad->members[i].in_use) continue;
                            struct rr_server_client *c =
                                squad->members[i].client;
                            if (c != NULL)
                            {
                                if (c->player_info != NULL)
                                {
                                    rr_simulation_request_entity_deletion(
                                        &this->simulations
                                            [c->simulation_index],
                                        c->player_info->parent_id);
                                    c->player_info = NULL;
                                }
                            }
                            squad->members[i].playing = 0;
                        }
                    }
                    else
                    {
                        // BUG CU: left_client bi ghi de moi vong lap -> sau
                        // loop chi con giu client CUOI CUNG trong squad. Va
                        // luc goi rr_client_leave_squad thi wave_state DA bi
                        // doi thanh lobby o 2 dong duoi -> rr_squad_remove_client
                        // (Squad.c) roi vao nhanh "leave thuong" (chi xu ly 1
                        // nguoi), KHONG vao nhanh wave_state==active da co san,
                        // xu ly dung cho toan bo member (null player_info tung
                        // nguoi, reset squad/squad_pos/in_squad tung nguoi, gui
                        // packet squad_leave tung nguoi, huy arena, memset lai
                        // squad qua rr_squad_init). Hau qua: ca squad wipe cung
                        // luc (2+ nguoi), tat ca tru 1 nguoi bi ket lai squad cu
                        // phia server (in_squad=1) du entity da bi xoa, khong
                        // nhan duoc packet squad_leave.
                        //
                        // Fix: khong tu tay loop+reset, ma goi thang
                        // rr_client_leave_squad VOI 1 client con "in_use" bat ky
                        // TRONG LUC wave_state van con la active, de no tu chay
                        // dung nhanh active (da xu ly san day du cho toan bo
                        // member). Khong con dung left_client/rr_destroy_wave_arena/
                        // reset thu cong o day nua vi nhanh active da lam het.
                        struct rr_server_client *any_client = NULL;
                        for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
                        {
                            if (!squad->members[i].in_use) continue;
                            if (squad->members[i].client != NULL)
                            {
                                any_client = squad->members[i].client;
                                break;
                            }
                        }
                        if (any_client != NULL)
                        {
                            // rr_squad_remove_client (Squad.c) co tinh BO QUA
                            // gui packet squad_leave cho chinh client truyen
                            // vao lam tham so (gia dinh nguoi goi da tu biet
                            // minh roi squad, xem pattern o cho xu ly
                            // squad_join type==3 phia tren - tu goi
                            // rr_client_leave_squad roi tu gui them packet cho
                            // chinh client do). O day any_client la chon ngau
                            // nhien do SERVER tu trigger (tick-based), khong
                            // phai tu client chu dong roi, nen van phai tu gui
                            // squad_leave cho no, neu khong client nay se
                            // khong reset duoc simulation local (rr_simulation_init
                            // o Game.c case rr_clientbound_squad_leave), co the
                            // van thay entity/flower cu con sot tren man hinh.
                            struct rr_server_client *notify_client = any_client;
                            rr_client_leave_squad(this, any_client);
                            struct proto_bug leave_msg;
                            proto_bug_init(&leave_msg, outgoing_message);
                            proto_bug_write_uint8(&leave_msg,
                                rr_clientbound_squad_leave, "header");
                            rr_server_client_write_message(notify_client,
                                leave_msg.start,
                                leave_msg.current - leave_msg.start);
                        }
                    }
                    continue;
                }
                continue;
            }
            else
            {
                squad->wave_dead_ticks = 0;

                if (squad->wave_spawn_timer > 0)
                    --squad->wave_spawn_timer;
                uint32_t batch_size = 1 + squad->selected_wave / 5;
                if (batch_size > 5) batch_size = 5;
                uint32_t to_spawn = squad->wave_mobs_to_spawn;
                if (to_spawn > batch_size) to_spawn = batch_size;
                if (squad->wave_spawn_timer == 0 && to_spawn > 0)
                {
                    if (squad->special_wave_active)
                    {
                        uint8_t special_mobs[2];
                        uint8_t mob_count = rr_get_special_wave_mobs(
                            squad->biome, squad->special_wave_type,
                            special_mobs);
                        if (mob_count > 0 && to_spawn > 0) {
                            for (uint32_t j = 0; j < to_spawn; ++j)
                            {
                                rr_wave_spawn_mob(wave_sim,
                                                  squad->wave_arena_id,
                                                  squad->selected_wave,
                                                  0,
                                                  special_mobs[squad->special_wave_mob_index]);
                                if (++squad->special_wave_mob_index >= mob_count)
                                    squad->special_wave_mob_index = 0;
                            }
                        }
                        else
                        {
                            to_spawn = 0;
                        }
                    }
                    else
                    {
                        for (uint32_t j = 0; j < to_spawn; ++j)
                            rr_wave_spawn_mob(wave_sim,
                                              squad->wave_arena_id,
                                              squad->selected_wave,
                                              squad->force_special_wave,
                                              0);
                    }
                    squad->wave_mobs_to_spawn -= to_spawn;
                    squad->wave_mobs_spawned += to_spawn;
                    squad->wave_spawn_timer = 75;
                    if (squad->special_wave_active)
                        squad->special_wave_mobs_left -= to_spawn;
                }

                uint8_t all_dead = 1;
                for (uint32_t e = 0; e < wave_sim->physical_count; ++e)
                {
                    EntityIdx idx = wave_sim->physical_vector[e];
                    if (!(wave_sim->entity_tracker[idx] & (1 << 11)))
                        continue;
                    if (wave_sim->physical_components[idx].arena !=
                        squad->wave_arena_id)
                        continue;
                    struct rr_component_mob *mob =
                        rr_simulation_get_mob(wave_sim, idx);
                    if (mob == NULL || mob->player_spawned)
                        continue;
                    EntityHash hash =
                        rr_simulation_get_entity_hash(wave_sim, idx);
                    if (rr_simulation_entity_alive(wave_sim, hash))
                    {
                        all_dead = 0;
                        break;
                    }
                }

                if (all_dead)
                {
                    if (squad->wave_mobs_to_spawn > 0)
                    {
                        squad->wave_state = rr_wave_state_active;
                        squad->wave_spawn_timer = 0;
                        continue;
                    }
                    for (uint8_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
                    {
                        if (!squad->members[i].in_use) continue;
                        struct rr_server_client *c =
                            squad->members[i].client;
                        if (c != NULL)
                        {
                            if (squad->selected_wave > c->record_wave[squad->biome])
                                c->record_wave[squad->biome] =
                                    squad->selected_wave;
                        }
                    }
                    rr_squad_update_wave_limit(squad);
                    ++squad->selected_wave;
                    squad->wave_state = rr_wave_state_countdown;
                    squad->wave_countdown_ticks = RR_WAVE_COUNTDOWN_TICKS;
                    continue;
                }
            }
        }
    }
}

static void server_tick(struct rr_server *this)
{
    if (!this->api_ws_ready)
        return;
    for (uint8_t biome = 0; biome < RR_SIMULATION_COUNT; ++biome)
        rr_simulation_tick(&this->simulations[biome]);
    rr_server_tick_wave_squads(this);
    for (uint64_t i = 0; i < RR_MAX_CLIENT_COUNT; ++i)
    {
        if (rr_bitset_get(this->clients_in_use, i))
        {
            struct rr_server_client *client = &this->clients[i];
            if (client->ticks_to_next_squad_action > 0)
                --client->ticks_to_next_squad_action;
            if (client->ticks_to_next_summon > 0)
                --client->ticks_to_next_summon;
            if (client->ticks_to_next_kick_vote > 0 &&
                --client->ticks_to_next_kick_vote == 0 && client->in_squad)
            {
                struct rr_squad_member *member =
                    rr_squad_get_client_slot(this, client);
                if (member->kick_vote_pos != -1)
                {
                    rr_client_get_squad(this, client)
                        ->members[member->kick_vote_pos].kick_vote_count -= 1;
                    member->kick_vote_pos = -1;
                }
            }
            if (client->disconnected)
            {
                if (++client->disconnected_ticks > 60 * 25)
                {
                    rr_bitset_unset(this->clients_in_use, i);
                    client->in_use = 0;
                    rr_server_client_free(client);
                }
                continue;
            }
            if (!client->dev && client->player_info != NULL &&
                level_from_xp(client->experience) >= 3)
            {
                if (++client->afk_ticks > RR_AFK_TIMEOUT)
                {
                    printf("[afk] %s kicked\n", client->rivet_account.uuid);
                    rr_simulation_request_entity_deletion(
                        &this->simulations[client->simulation_index],
                        client->player_info->parent_id);
                    client->player_info = NULL;
                    rr_client_leave_squad(this, client);
                    if (client->disconnected == 0)
                    {
                        struct proto_bug failure;
                        proto_bug_init(&failure, outgoing_message);
                        proto_bug_write_uint8(
                            &failure, rr_clientbound_squad_fail, "header");
                        proto_bug_write_uint8(&failure, 3, "fail type");
                        rr_server_client_write_message(
                            client, failure.start,
                            failure.current - failure.start);
                    }
                }
            }
            else
                client->afk_ticks = 0;
            if (client->afk_ticks == RR_AFK_WARNING) {
                for (uint32_t i = 0; i < 6; ++i)
                    client->afk_challenge[i] = (char)(97 + rand() % 26);
                client->afk_challenge[6] = 0;
            }
            if (client->pending_kick)
                lws_callback_on_writable(client->socket_handle);
            if (!client->verified)
                continue;
            if (client->player_info != NULL)
            {
                struct rr_simulation *c_sim = &this->simulations[client->simulation_index];
                if (rr_simulation_entity_alive(
                        c_sim, client->player_info->flower_id) &&
                    !is_dead_flower(c_sim,
                                    client->player_info->flower_id) &&
                    !rr_simulation_get_physical(
                        c_sim,
                        client->player_info->flower_id)->bubbling_to_death)
                    rr_vector_set(
                        &rr_simulation_get_physical(
                             c_sim, client->player_info->flower_id)
                             ->acceleration,
                        client->player_accel_x, client->player_accel_y);
                if (client->player_info->drops_this_tick_size > 0)
                {
                    for (uint32_t i = 0;
                         i < client->player_info->drops_this_tick_size; ++i)
                    {
                        uint8_t id = client->player_info->drops_this_tick[i].id;
                        uint8_t rarity =
                            client->player_info->drops_this_tick[i].rarity;
                        ++client->inventory[id][rarity];
                    }
                    rr_server_client_write_to_api(client);
                    rr_server_client_write_account(client);
                    client->player_info->drops_this_tick_size = 0;
                }
            }
            if (client->in_squad)
                rr_server_client_broadcast_update(client);
            rr_server_client_broadcast_animation_update(client);
            // if (!client->dev)
            //     continue;
            struct proto_bug encoder;
            proto_bug_init(&encoder, outgoing_message);
            proto_bug_write_uint8(&encoder, rr_clientbound_squad_dump,
                                  "header");
            proto_bug_write_uint8(&encoder, client->dev, "is_dev");
            int8_t kick_vote_pos = -3;
            if (client->in_squad)
            {
                kick_vote_pos =
                    rr_squad_get_client_slot(this, client)->kick_vote_pos;
                if (kick_vote_pos == -1 && client->ticks_to_next_kick_vote > 0)
                    kick_vote_pos = -2;
            }
            proto_bug_write_uint8(&encoder, kick_vote_pos, "kick vote");
            for (uint32_t s = 0; s < RR_SQUAD_COUNT; ++s)
            {
                struct rr_squad *squad = &this->squads[s];
                for (uint32_t i = 0; i < RR_SQUAD_MEMBER_COUNT; ++i)
                {
                    if (squad->members[i].in_use == 0)
                    {
                        proto_bug_write_uint8(&encoder, 0, "bitbit");
                        continue;
                    }
                    struct rr_squad_member *member = &squad->members[i];
                    proto_bug_write_uint8(&encoder, 1, "bitbit");
                    proto_bug_write_uint8(&encoder, member->playing, "ready");
                    proto_bug_write_uint8(&encoder,
                                          member->client->disconnected,
                                          "disconnected");
                    uint8_t blocked = 0;
                    for (uint8_t j = 0; j < RR_MAX_CLIENT_COUNT; ++j)
                        if (strcmp(client->blocked_clients[j],
                            member->client->rivet_account.uuid) == 0)
                        {
                            blocked = 1;
                            break;
                        }
                    proto_bug_write_uint8(&encoder, blocked, "blocked");
                    proto_bug_write_uint8(&encoder, member->is_dev, "is_dev");
                    proto_bug_write_uint8(&encoder, member->kick_vote_count,
                                          "kick votes");
                    proto_bug_write_varuint(&encoder, member->level, "level");
                    proto_bug_write_string(&encoder, member->nickname, 16,
                                           "nickname");
                    proto_bug_write_string(&encoder, member->client->rivet_account.uuid, 37,
                                           "uuid");
                    proto_bug_write_string(&encoder, member->client->rivet_account.id, 20,
                                           "discord");
                    for (uint8_t j = 0; j < RR_MAX_SLOT_COUNT * 2; ++j)
                    {
                        proto_bug_write_uint8(&encoder, member->loadout[j].id,
                                              "id");
                        proto_bug_write_uint8(&encoder,
                                              member->loadout[j].rarity, "rar");
                    }
                }
                proto_bug_write_uint8(&encoder, squad->owner, "sqown");
                proto_bug_write_uint8(&encoder, squad->private, "private");
                proto_bug_write_uint8(&encoder, squad->expose_code,
                                      "expose_code");
                proto_bug_write_uint8(&encoder, squad->biome, "biome");
                proto_bug_write_uint8(&encoder, squad->is_wave, "is_wave");
                proto_bug_write_uint8(&encoder, squad->wave_state,
                                       "wave_state");
                proto_bug_write_uint8(&encoder,
                                       (squad->wave_countdown_ticks + 24) / 25,
                                       "wave_countdown");
                proto_bug_write_varuint(&encoder, squad->selected_wave,
                                        "selected_wave");
                proto_bug_write_varuint(&encoder, squad->max_wave, "max_wave");
                proto_bug_write_varuint(&encoder, squad->wave_timer_ticks,
                                        "wave_timer");
                proto_bug_write_varuint(&encoder, squad->wave_mobs_to_spawn,
                                        "mobs_to_spawn");
                 proto_bug_write_varuint(&encoder, squad->wave_mobs_spawned,
                                         "mobs_spawned");
                 proto_bug_write_uint8(&encoder, squad->special_wave_active,
                                     "special_wave_active");
                 proto_bug_write_uint8(&encoder, squad->special_wave_type,
                                     "special_wave_type");
                 proto_bug_write_uint8(&encoder, squad->special_wave_mobs_left,
                                     "special_wave_mobs_left");
                 char joined_code[64];
                if (client->dev || squad->expose_code ||
                    (client->in_squad && client->squad == s))
                    sprintf(joined_code, "%s-%s", this->server_alias,
                            squad->squad_code);
                else
                    strcpy(joined_code, "(private)");
                proto_bug_write_string(&encoder, joined_code, 64, "squad code");
            }
            rr_server_client_write_message(client, encoder.start,
                                           encoder.current - encoder.start);
        }
    }
    for (uint8_t sim = 0; sim < RR_SIMULATION_COUNT; ++sim)
        rr_simulation_for_each_entity(&this->simulations[sim],
                                       &this->simulations[sim],
                                       rr_simulation_tick_entity_resetter_function);
}

void rr_server_run(struct rr_server *this)
{
    {
        struct lws_context_creation_info info = {0};

        info.protocols =
            (struct lws_protocols[]){{"g", lws_callback, sizeof(uint8_t),
                                      MESSAGE_BUFFER_SIZE, 0, NULL, 0},
                                     {0}};

        info.port = 1234;
        info.user = this;
        info.pt_serv_buf_size = MESSAGE_BUFFER_SIZE;

        this->server = lws_create_context(&info);
        assert(this->server);
    }
    {
        struct lws_context_creation_info info = {0};
        struct lws_client_connect_info client_info = {0};

        struct lws_protocols protocols[] = {
            {
                "g",
                api_lws_callback,
                0,
                128 * 1024,
            },
            {NULL, NULL, 0, 0} // terminator
        };
        info.port = CONTEXT_PORT_NO_LISTEN;
        info.protocols = protocols;
        info.gid = -1;
        info.uid = -1;
        info.user = this;

        this->api_client_context = lws_create_context(&info);
        if (!this->api_client_context)
        {
            puts("couldn't create api server context");
            exit(1);
        }
        client_info.context = this->api_client_context;
        client_info.address =
#ifndef RIVET_BUILD
            "localhost";
#else
            "45.79.197.197";
#endif
        client_info.port = 55554;
        client_info.path = "/api/" RR_API_SECRET;
        client_info.host = client_info.address;
        client_info.origin = client_info.address;
        client_info.protocol = protocols[0].name;
        this->api_client = lws_client_connect_via_info(&client_info);
        if (!this->api_client)
        {
            puts("couldn't create api client");
            exit(1);
        }
    }
    struct timeval start;
    struct timeval end;
    while (1)
    {
        gettimeofday(&start, NULL);
        lws_service(this->server, -1);
        lws_service(this->api_client_context, -1);
        server_tick(this);
        for (uint8_t sim = 0; sim < RR_SIMULATION_COUNT; ++sim)
            this->simulations[sim].animation_length = 0;
        gettimeofday(&end, NULL);

        uint64_t elapsed_time = (end.tv_sec - start.tv_sec) * 1000000 +
                                (end.tv_usec - start.tv_usec);
        if (elapsed_time > 25000)
            fprintf(stderr, "tick took %lu microseconds\n", elapsed_time);
        int64_t to_sleep = 40000 - elapsed_time;
        if (to_sleep > 0)
            usleep(to_sleep);
    }
}