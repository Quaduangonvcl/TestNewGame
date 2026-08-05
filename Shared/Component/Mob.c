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

#include <Shared/Component/Mob.h>

#include <string.h>

#include <Shared/Entity.h>
#include <Shared/SimulationCommon.h>
#include <Shared/pb.h>

#ifdef RR_SERVER
#include <math.h>
#include <stdio.h>

#include <Server/EntityAllocation.h>
#include <Server/Server.h>
#include <Server/Simulation.h>

#include <Shared/StaticData.h>
#include <Shared/Utilities.h>
#endif

#define FOR_EACH_PUBLIC_FIELD                                                  \
    X(id, uint8)                                                               \
    X(rarity, uint8)                                                           \
    X(player_spawned, uint8)

enum
{
    state_flags_rarity = 0b000001,
    state_flags_id = 0b000010,
    state_flags_player_spawned = 0b000100,
    state_flags_all = 0b000111
};

void rr_component_mob_init(struct rr_component_mob *this,
                           struct rr_simulation *simulation)
{
    memset(this, 0, sizeof *this);
    RR_SERVER_ONLY(this->ticks_to_despawn = 120 * 25;)
}

#ifdef RR_SERVER
// ---------------------------------------------------------------------------
// He thong drop rate MOI cho mob rarity Legendary(4) .. Supernova(11).
// Thay the hoan toan 3 nhanh dac biet cu (mythic/exotic/ancient) va viec dung
// cong thuc "general" cho Legendary/Eternal/Unique/Celestial/Supernova.
//
// Moi mob rarity trong khoang nay co 2 HOAC 3 "tier co dinh" (moi tier co 1
// khoang [min_pct, max_pct] + 1 quantity rieng - so luong item nhan duoc khi
// roll trung tier do) + 1 "tier con lai" (remainder, cung co quantity rieng)
// nhan phan % chua dung het. Vi tri trong khoang [min_pct,max_pct] duoc noi
// suy tuyen tinh theo `seed` cua loot entry (seed cang cao thi cang gan
// max_pct, kep tran tai seed=1.0) - GIA DINH nay dang cho ban xac nhan lai.
//
// Neu tong % cac tier co dinh (theo cong thuc, truoc khi biet seed thuc te)
// vuot 100%, uu tien tier co INDEX NHO HON (dung dau trong mang fixed[]),
// cac tier sau bi cat bot cho vua du 100%.
// ---------------------------------------------------------------------------
#define RR_NEW_DROP_MAX_FIXED_TIERS 3

struct rr_new_drop_tier
{
    uint8_t tier;
    float min_pct;
    float max_pct;
    uint32_t quantity;
};

struct rr_new_drop_rule
{
    struct rr_new_drop_tier fixed[RR_NEW_DROP_MAX_FIXED_TIERS];
    uint8_t fixed_count; // 2 hoac 3 - so tier co dinh THUC SU dung trong fixed[]
    uint8_t remainder_tier;
    uint32_t remainder_quantity;
};

// Index 0 = mob rarity Legendary(4), ... , index 7 = mob rarity Supernova(11)
static struct rr_new_drop_rule const RR_NEW_DROP_RULES[8] = {
    // Legendary mob: Legendary 1-10%(x1), Epic 60-70%(x1), con lai -> Rare(x1)
    {{{rr_rarity_id_legendary, 0.01f, 0.10f, 1},
      {rr_rarity_id_epic, 0.60f, 0.70f, 1},
      {0, 0, 0, 0}},
     2, rr_rarity_id_rare, 1},
    // Mythic mob: Legendary 60-90%(x1), Mythic 0.3-1%(x1), con lai -> Epic(x1)
    {{{rr_rarity_id_legendary, 0.60f, 0.90f, 1},
      {rr_rarity_id_mythic, 0.003f, 0.01f, 1},
      {0, 0, 0, 0}},
     2, rr_rarity_id_epic, 1},
    // Exotic mob: Legendary 20-40%(x1), Exotic 0.3-1%(x1), con lai -> Mythic(x1)
    {{{rr_rarity_id_legendary, 0.20f, 0.40f, 1},
      {rr_rarity_id_exotic, 0.003f, 0.01f, 1},
      {0, 0, 0, 0}},
     2, rr_rarity_id_mythic, 1},
    // Ancient mob: Legendary 10-30%(x1), Exotic 22-65%(x1), con lai -> Mythic(x1)
    {{{rr_rarity_id_legendary, 0.10f, 0.30f, 1},
      {rr_rarity_id_exotic, 0.22f, 0.65f, 1},
      {0, 0, 0, 0}},
     2, rr_rarity_id_mythic, 1},
    // Eternal mob: Mythic 10-20%(x5), Ancient 0.1-1%(x1), con lai -> Exotic(x2)
    {{{rr_rarity_id_mythic, 0.10f, 0.20f, 5},
      {rr_rarity_id_ancient, 0.001f, 0.01f, 1},
      {0, 0, 0, 0}},
     2, rr_rarity_id_exotic, 2},
    // Unique mob: Unique(chinh no) 0.01-0.5%(x1), Eternal 1-10%(x1),
    // Ancient 20-30%(x1), con lai -> Exotic(x10)
    {{{rr_rarity_id_unique, 0.0001f, 0.005f, 1},
      {rr_rarity_id_eternal, 0.01f, 0.10f, 1},
      {rr_rarity_id_ancient, 0.20f, 0.30f, 1}},
     3, rr_rarity_id_exotic, 10},
    // Celestial mob: Unique 3-9%(x1), Eternal 20-30%(x1), con lai -> Ancient(x2)
    {{{rr_rarity_id_unique, 0.03f, 0.09f, 1},
      {rr_rarity_id_eternal, 0.20f, 0.30f, 1},
      {0, 0, 0, 0}},
     2, rr_rarity_id_ancient, 2},
    // Supernova mob: Unique 20-30%(x5), Eternal 10-20%(x8), con lai -> Ancient(x12)
    {{{rr_rarity_id_unique, 0.20f, 0.30f, 5},
      {rr_rarity_id_eternal, 0.10f, 0.20f, 8},
      {0, 0, 0, 0}},
     2, rr_rarity_id_ancient, 12},
};

// Tra ve 1 neu mob_r nam trong khoang dung he thong moi (Legendary..Supernova)
static inline uint8_t rr_mob_rarity_uses_new_drop_system(uint8_t mob_r)
{
    return mob_r >= rr_rarity_id_legendary && mob_r <= rr_rarity_id_supernova;
}

// Tra ve rarity duoc roll trung, dong thoi ghi so luong item (quantity)
// tuong ung vao *out_quantity.
static uint8_t rr_roll_new_drop_rarity(uint8_t mob_r, float s2,
                                       uint32_t *out_quantity)
{
    struct rr_new_drop_rule const *rule =
        &RR_NEW_DROP_RULES[mob_r - rr_rarity_id_legendary];
    float pos = s2 > 1.0f ? 1.0f : s2;
    float pcts[RR_NEW_DROP_MAX_FIXED_TIERS];
    float used = 0.0f;
    for (uint8_t i = 0; i < rule->fixed_count; ++i)
    {
        float pct = rule->fixed[i].min_pct +
                    pos * (rule->fixed[i].max_pct - rule->fixed[i].min_pct);
        // An toan tran 100%: uu tien tier dung truoc trong fixed[], tier
        // dung sau bi cat bot neu khong con du cho.
        if (used + pct > 1.0f)
            pct = 1.0f - used;
        if (pct < 0.0f)
            pct = 0.0f;
        pcts[i] = pct;
        used += pct;
    }
    float roll = rr_frand();
    float acc = 0.0f;
    for (uint8_t i = 0; i < rule->fixed_count; ++i)
    {
        acc += pcts[i];
        if (roll < acc)
        {
            *out_quantity = rule->fixed[i].quantity;
            return rule->fixed[i].tier;
        }
    }
    *out_quantity = rule->remainder_quantity;
    return rule->remainder_tier;
}
#endif

void rr_component_mob_free(struct rr_component_mob *this,
                           struct rr_simulation *simulation)
{
#ifdef RR_SERVER
    struct rr_component_relations *relations =
        rr_simulation_get_relations(simulation, this->parent_id);
    if (this->player_spawned)
    {
        EntityHash hash =
            rr_simulation_get_entity_hash(simulation, this->parent_id);
        for (uint32_t i = 0; i < simulation->ai_count; ++i)
        {
            struct rr_component_ai *ai =
                rr_simulation_get_ai(simulation, simulation->ai_vector[i]);
            if (ai->target_entity == hash)
                ai->target_entity = relations->owner;
        }
        return;
    }
    this->zone->grid_points -= RR_MOB_DIFFICULTY_COEFFICIENTS[this->id];
    // put it here please
    struct rr_component_physical *physical =
        rr_simulation_get_physical(simulation, this->parent_id);
    struct rr_component_health *health =
        rr_simulation_get_health(simulation, this->parent_id);
    struct rr_component_arena *arena =
        rr_simulation_get_arena(simulation, physical->arena);
    --arena->mob_count;
    if (this->no_drop)
        return;
    for (uint32_t squad = 0; squad < RR_SQUAD_COUNT; ++squad)
    {
        if (rr_simulation_has_arena(simulation, this->parent_id) &&
            rr_simulation_get_arena(simulation, this->parent_id)->player_entered)
        {
            if (squad != rr_simulation_get_arena(simulation, this->parent_id)
                             ->first_squad_to_enter)
                continue;
        }
        else if (this->id != rr_mob_id_meteor &&
                 health->squad_damage_counter[squad] <=
                     health->max_health * 0.2)
            continue;

        for (uint8_t pos = 0; pos < RR_SQUAD_MEMBER_COUNT; ++pos)
        {
            struct rr_squad_member *member =
                &simulation->server->squads[squad].members[pos];
            if (member->in_use == 0)
                continue;
            if (member->client->disconnected)
                continue;
            if (member->client->verified == 0)
                continue;
            if (member->client->player_info == NULL)
                continue;
            if (member->client->player_info->flower_id == RR_NULL_ENTITY)
                continue;
            struct rr_component_physical *flower_physical =
                rr_simulation_get_physical(
                    simulation, member->client->player_info->flower_id);
            struct rr_vector delta = {physical->x - flower_physical->x,
                                      physical->y - flower_physical->y};
            if (rr_vector_magnitude_cmp(&delta, 2000) == 1)
                continue;
            ++member->client->mob_gallery[this->id][this->rarity];
            rr_server_client_write_to_api(member->client);
            rr_server_client_write_account(member->client);
        }

        uint8_t spawn_ids[4] = {};
        uint8_t spawn_rarities[4] = {};
        uint32_t spawn_quantities[4] = {};
        uint8_t count = 0;

        for (uint64_t i = 0; i < 4; ++i)
        {
            if (RR_MOB_DATA[this->id].loot[i].id == 0)
                break;
            uint8_t id = RR_MOB_DATA[this->id].loot[i].id;
            float s2 = RR_MOB_DATA[this->id].loot[i].seed;
            uint8_t drop_rarity;
            uint8_t mob_r = this->rarity;
            uint32_t rolled_quantity = 1;

            if (rr_mob_rarity_uses_new_drop_system(mob_r))
            {
                // Mob rarity Legendary..Supernova: dung bang rule moi, KHONG
                // con dung cong thuc pow()/cdf kieu cu (mythic/exotic/ancient
                // nhanh rieng + general cho legendary/eternal/unique/
                // celestial/supernova deu bi thay). Quantity di kem theo
                // tung tier, lay truc tiep tu bang rule.
                drop_rarity = rr_roll_new_drop_rarity(mob_r, s2, &rolled_quantity);
            }
            else
            {
                float seed = rr_frand();
                uint8_t cap = mob_r >= rr_rarity_id_ancient
                                  ? mob_r - 1
                                  : mob_r;
                double coeff = RR_MOB_LOOT_RARITY_COEFFICIENTS[mob_r];
                if (mob_r >= rr_rarity_id_eternal)
                    coeff *= 0.15;
                uint8_t drop;

                for (drop = 0; drop <= cap + 1; ++drop)
                {
                    double end = drop == cap + 1
                                     ? 1
                                     : RR_DROP_RARITY_COEFFICIENTS[drop];
                    if (seed <= pow(1 - (1 - end) * s2, coeff))
                        break;
                }
                drop_rarity = drop == 0 ? 0 : drop - 1;
                uint8_t min_drop = mob_r < 3 ? 0 : mob_r - 2;
                if (drop_rarity < min_drop)
                    drop_rarity = min_drop;
            }

            // FIX BUG: truoc day dong nay EP LEN drop_rarity = min_rarity
            // (guaranteed drop), khien mob rarity thap co the "chac chan"
            // rot ra petal rat hiem (vd Common mob rot Third Eye Legendary).
            // Gio: neu drop_rarity chua dat toi min_rarity cua petal, BO QUA
            // hoan toan loot slot nay (coi nhu trot/khong rot), khong them
            // vao danh sach spawn.
            if (drop_rarity < RR_PETAL_DATA[id].min_rarity)
                continue;
            spawn_ids[count] = RR_MOB_DATA[this->id].loot[i].id;
            spawn_rarities[count] = drop_rarity;
            spawn_quantities[count] = rolled_quantity;
            ++count;
        }
        for (uint8_t i = 0; i < count; ++i)
        {
            uint32_t quantity;
            if (rr_mob_rarity_uses_new_drop_system(this->rarity))
                // He thong moi: quantity da duoc xac dinh san theo tier vua
                // roll trung (xem bang RR_NEW_DROP_RULES), khong dung rule
                // gap==3 cu nua cho cac mob rarity nay.
                quantity = spawn_quantities[i];
            else
                // He thong cu (mob rarity Common..Epic): giu nguyen rule cu
                // (khoang cach rarity giua mob va drop == 3 -> x5).
                quantity = (this->rarity - spawn_rarities[i] == 3) ? 5 : 1;
            for (uint32_t q = 0; q < quantity; ++q)
            {
            EntityIdx entity = rr_simulation_alloc_entity(simulation);
            struct rr_component_physical *drop_physical =
                rr_simulation_add_physical(simulation, entity);
            struct rr_component_drop *drop =
                rr_simulation_add_drop(simulation, entity);
            struct rr_component_relations *relations =
                rr_simulation_add_relations(simulation, entity);
            rr_component_physical_set_x(drop_physical, physical->x);
            rr_component_physical_set_y(drop_physical, physical->y);
            rr_component_physical_set_radius(drop_physical, 20);

            rr_component_drop_set_id(drop, spawn_ids[i]);
            rr_component_drop_set_rarity(drop, spawn_rarities[i]);

            rr_component_relations_set_team(relations,
                                            rr_simulation_team_id_players);
            drop->ticks_until_despawn = 25 * 10 * (spawn_rarities[i] + 1);
            for (uint8_t pos = 0; pos < RR_SQUAD_MEMBER_COUNT; ++pos)
            {
                struct rr_squad_member *member =
                    &simulation->server->squads[squad].members[pos];
                if (member->in_use == 0)
                    continue;
                uint8_t j = member->client - simulation->server->clients;
                rr_bitset_set(drop->can_be_picked_up_by, j);
            }
            drop_physical->arena = physical->arena;
            if (quantity == 5 && count == 1)
            {
                float angle = M_PI * 2 * (q + 0.65 * rr_frand()) / 5;
                rr_vector_from_polar(&drop_physical->velocity, 15 + 20 * rr_frand(), angle);
                drop_physical->friction = 0.75;
            }
            else if (count != 1)
            {
                float angle = M_PI * 2 * (i + 0.65 * rr_frand()) / count;
                rr_vector_from_polar(&drop_physical->velocity, 15 + 20 * rr_frand(), angle);
                drop_physical->friction = 0.75;
            }
        }
        }
    }
#endif
}

#ifdef RR_SERVER
void rr_component_mob_write(struct rr_component_mob *this,
                            struct proto_bug *encoder, int is_creation,
                            struct rr_component_player_info *client)
{
    uint64_t state = this->protocol_state | (state_flags_all * is_creation);
    proto_bug_write_varuint(encoder, state, "mob component state");
#define X(NAME, TYPE) RR_ENCODE_PUBLIC_FIELD(NAME, TYPE);
    FOR_EACH_PUBLIC_FIELD
#undef X
}

RR_DEFINE_PUBLIC_FIELD(mob, uint8_t, id)
RR_DEFINE_PUBLIC_FIELD(mob, uint8_t, rarity)
RR_DEFINE_PUBLIC_FIELD(mob, uint8_t, player_spawned)
#endif

#ifdef RR_CLIENT
void rr_component_mob_read(struct rr_component_mob *this,
                           struct proto_bug *encoder)
{
    uint64_t state = proto_bug_read_varuint(encoder, "mob component state");
#define X(NAME, TYPE) RR_DECODE_PUBLIC_FIELD(NAME, TYPE);
    FOR_EACH_PUBLIC_FIELD
#undef X
}
#endif