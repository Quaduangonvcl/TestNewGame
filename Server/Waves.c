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

#include <Server/Waves.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <Server/Simulation.h>
#include <Shared/StaticData.h>
#include <Shared/Utilities.h>

// ─── Tiered rarity pool per wave range ──────────────────────────
// Index 0 = Main (most common), 1 = Mid, 2 = Low (rarest).
// Supernova (Miniboss) unlocked at wave 220+ (added as extended pool).
// Absolute Eternity (Boss) unlocked at wave 240+.

static uint8_t const rr_normal_pools[][3] = {
    // wave   1–19: Common / Unusual / Rare
    {rr_rarity_id_common,       rr_rarity_id_unusual,  rr_rarity_id_rare},
    // wave  20–39: Unusual / Rare / Epic
    {rr_rarity_id_unusual,      rr_rarity_id_rare,     rr_rarity_id_epic},
    // wave  40–59: Rare / Epic / Legendary
    {rr_rarity_id_rare,         rr_rarity_id_epic,     rr_rarity_id_legendary},
    // wave  60–79: Epic / Legendary / Mythic
    {rr_rarity_id_epic,         rr_rarity_id_legendary,rr_rarity_id_mythic},
    // wave  80–99: Legendary / Mythic / Exotic
    {rr_rarity_id_legendary,    rr_rarity_id_mythic,   rr_rarity_id_exotic},
    // wave 100–119: Mythic / Exotic / Ancient
    {rr_rarity_id_mythic,       rr_rarity_id_exotic,   rr_rarity_id_ancient},
    // wave 120–139: Exotic / Ancient / Eternal
    {rr_rarity_id_exotic,       rr_rarity_id_ancient,  rr_rarity_id_eternal},
    // wave 140–159: Ancient / Eternal / Unique
    {rr_rarity_id_ancient,      rr_rarity_id_eternal,  rr_rarity_id_unique},
    // wave 160–179: Eternal / Unique / Hyper
    {rr_rarity_id_eternal,      rr_rarity_id_unique,   rr_rarity_id_hyper},
    // wave 180–194: Unique / Hyper / Galaxium
    {rr_rarity_id_unique,       rr_rarity_id_hyper,    rr_rarity_id_galaxium},
    // wave 195–204: Hyper / Galaxium / Celestial
    {rr_rarity_id_hyper,        rr_rarity_id_galaxium, rr_rarity_id_celestial},
    // wave 205–209: Galaxium / Celestial / Void
    {rr_rarity_id_galaxium,     rr_rarity_id_celestial,rr_rarity_id_void},
    // wave 210–219: Celestial / Void / Singularity
    {rr_rarity_id_celestial,    rr_rarity_id_void,     rr_rarity_id_singularity},
};

static uint8_t const rr_normal_pool_count =
    sizeof(rr_normal_pools) / sizeof(rr_normal_pools[0]);

// Extended pool for Supernova (Miniboss) — wave 220+
static uint8_t const rr_supernova_pool[][4] = {
    // wave 220−239: Celestial / Void / Singularity / Supernova
    {rr_rarity_id_celestial, rr_rarity_id_void,
     rr_rarity_id_singularity, rr_rarity_id_supernova},
};

// Extended pool for Absolute Eternity (Boss) — wave 240+
static uint8_t const rr_ae_pool[][4] = {
    // wave 240+: Celestial / Void / Singularity / Absolute Eternity
    {rr_rarity_id_celestial, rr_rarity_id_void,
     rr_rarity_id_singularity, rr_rarity_id_absolute_eternity},
};

// ─── Main / Mid / Low ratio profiles ────────────────────────────
// [Main%, Mid%, Low%] — Main = bottom rarity (most spawns).
// Advance from 50/35/15 to 65/30/5.

static uint8_t const rr_ratio_profiles[][3] = {
    {50, 35, 15},  // wave  1–19
    {55, 33, 12},  // wave 20–39
    {58, 31, 11},  // wave 40–59
    {60, 30, 10},  // wave 60–79
    {62, 30,  8},  // wave 80–99
    {63, 30,  7},  // wave 100–119
    {64, 30,  6},  // wave 120–139
    {65, 30,  5},  // wave 140+
};

static uint8_t const rr_ratio_profile_count =
    sizeof(rr_ratio_profiles) / sizeof(rr_ratio_profiles[0]);

static uint32_t get_ratio_profile_index(uint32_t wave)
{
    if (wave < 20) return 0;
    if (wave < 40) return 1;
    if (wave < 60) return 2;
    if (wave < 80) return 3;
    if (wave < 100) return 4;
    if (wave < 120) return 5;
    if (wave < 140) return 6;
    return 7;
}

static uint32_t get_normal_pool_index(uint32_t wave)
{
    if (wave <= 19)  return 0;
    if (wave <= 39)  return 1;
    if (wave <= 59)  return 2;
    if (wave <= 79)  return 3;
    if (wave <= 99)  return 4;
    if (wave <= 119) return 5;
    if (wave <= 139) return 6;
    if (wave <= 159) return 7;
    if (wave <= 179) return 8;
    if (wave <= 194) return 9;
    if (wave <= 204) return 10;
    if (wave <= 209) return 11;
    return 12;
}

uint32_t get_spawn_rarity(uint32_t wave)
{
    uint32_t pool_idx = get_normal_pool_index(wave);
    if (pool_idx >= rr_normal_pool_count)
        pool_idx = rr_normal_pool_count - 1;

    uint32_t ratio_idx = get_ratio_profile_index(wave);
    if (ratio_idx >= rr_ratio_profile_count)
        ratio_idx = rr_ratio_profile_count - 1;

    uint8_t const *ratios = rr_ratio_profiles[ratio_idx];
    uint8_t const *pool = rr_normal_pools[pool_idx];

    uint32_t roll = (uint32_t)(rr_frand() * 100);
    uint32_t cumulative = 0;

    cumulative += ratios[0];
    if (roll < cumulative)
        return pool[0];

    cumulative += ratios[1];
    if (roll < cumulative)
        return pool[1];

    return pool[2];
}

// Backward-compatible wrapper using float difficulty as wave proxy
uint32_t get_spawn_rarity_float(float difficulty)
{
    return get_spawn_rarity((uint32_t)difficulty);
}

// For waves 220+, rolls Supernova into the pool
uint32_t get_spawn_rarity_with_supernova(uint32_t wave)
{
    if (!rr_is_supernova_unlocked(wave))
        return get_spawn_rarity(wave);

    uint8_t const *pool;

    if (rr_is_absolute_eternity_unlocked(wave))
    {
        if (rr_frand() < 0.5f)
        {
            pool = rr_supernova_pool[0];
        }
        else
        {
            pool = rr_ae_pool[0];
        }
    }
    else
    {
        pool = rr_supernova_pool[0];
    }

    uint32_t roll = (uint32_t)(rr_frand() * 100);
    if (roll < 80)
        return pool[(uint32_t)(rr_frand() * 3)];
    return pool[3];
}

int rr_is_supernova_unlocked(uint32_t wave)
{
    return wave >= 220;
}

int rr_is_absolute_eternity_unlocked(uint32_t wave)
{
    return wave >= 240;
}

// ─── get_spawn_id (unchanged) ──────────────────────────────────

uint8_t get_spawn_id(uint8_t biome, struct rr_maze_grid *zone)
{
    double *table;
    switch (biome)
    {
    case rr_biome_id_hell_creek:
        table = RR_HELL_CREEK_MOB_ID_RARITY_COEFFICIENTS;
        break;
    case rr_biome_id_garden:
        table = RR_GARDEN_MOB_ID_RARITY_COEFFICIENTS;
        break;
    default:
        table = RR_OCEAN_MOB_ID_RARITY_COEFFICIENTS;
        break;
    }
    if (table[rr_mob_id_max - 1] == 0)
        return rr_mob_id_max;
    double seed = rr_frand();
    uint8_t id = 0;
    for (; id < rr_mob_id_max; ++id)
        if (seed <= table[id])
            break;
    return id;
}

int should_spawn_at(uint8_t id, uint8_t rarity)
{
    return rarity >= RR_MOB_DATA[id].min_rarity &&
           rarity <= RR_MOB_DATA[id].max_rarity;
}

// ─── Special wave system ────────────────────────────────────────
// Each biome has a fixed set of special wave compositions (2 mobs each).
// Special waves replace the entire wave — no normal mobs spawn.
// Rolling is anti-consecutive with a cooldown between triggers.

// HellCreek special wave mob compositions (types 1→4)
static uint8_t const rr_hellcreek_special_waves[4][2] = {
    {rr_mob_id_trex,     rr_mob_id_fern},
    {rr_mob_id_fern,     rr_mob_id_tree},
    {rr_mob_id_dakotaraptor, rr_mob_id_pteranodon},
    {rr_mob_id_edmontosaurus, rr_mob_id_meteor},
};

// Garden special wave mob compositions (types 1→4)
static uint8_t const rr_garden_special_waves[4][2] = {
    {rr_mob_id_ant,     rr_mob_id_spider},
    {rr_mob_id_honeybee, rr_mob_id_hornet},
    {rr_mob_id_beehive, rr_mob_id_hornet},
    {rr_mob_id_house_centipede, rr_mob_id_lanternfly},
};

// Per-biome special wave data (NULL for no-special biomes)
static uint8_t const *rr_special_wave_data[rr_biome_id_max] = {
    (uint8_t const *)rr_hellcreek_special_waves, // 0 = hell_creek
    (uint8_t const *)rr_garden_special_waves,     // 1 = garden
    NULL,                                         // 2 = beehive
    NULL,                                         // 3 = ocean
};

static uint8_t const rr_special_wave_counts[rr_biome_id_max] = {
    4, 4, 0, 0,
};

uint8_t rr_get_special_wave_count(uint8_t biome)
{
    if (biome >= rr_biome_id_max) return 0;
    return rr_special_wave_counts[biome];
}

// Fills out_mobs[0..1] with mob IDs. Returns 2 on success, 0 on failure.
uint8_t rr_get_special_wave_mobs(uint8_t biome, uint8_t special_index,
                                           uint8_t *out_mobs)
{
    if (biome >= rr_biome_id_max) return 0;
    uint8_t const *data = rr_special_wave_data[biome];
    if (data == NULL) return 0;
    if (special_index >= rr_special_wave_counts[biome]) return 0;

    uint8_t const *entry = data + special_index * 2;
    out_mobs[0] = entry[0];
    out_mobs[1] = entry[1];
    return 2;
}

// �"?�"?�"? Special wave trigger state �"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?�"?
// Tracks last triggered wave + cooldown per biome.

struct rr_special_wave_trigger
{
    uint32_t last_wave;
    uint8_t  last_index;
    uint8_t  cooldown; // remaining normal waves before can trigger again
};

static struct rr_special_wave_trigger rr_special_state[rr_biome_id_max];

uint8_t rr_special_wave_get_last_index(uint8_t biome)
{
    if (biome >= rr_biome_id_max) return 0;
    return rr_special_state[biome].last_index;
}

void rr_special_wave_reset(uint8_t biome)
{
    rr_special_state[biome].last_wave = 0;
    rr_special_state[biome].last_index = 0;
    rr_special_state[biome].cooldown = 0;
}

void rr_special_wave_reset_all(void)
{
    for (uint8_t b = 0; b < rr_biome_id_max; ++b)
        rr_special_wave_reset(b);
}

// Returns 1 if special wave should trigger for this biome at this wave.
int rr_special_wave_should_trigger(uint8_t biome, uint32_t wave)
{
    if (wave < 1) return 0;

    struct rr_special_wave_trigger *st = &rr_special_state[biome];

    if (rr_get_special_wave_count(biome) == 0)
        return 0;

    if (st->cooldown > 0)
    {
        st->cooldown--;
        return 0;
    }

    // Anti-consecutive: never same wave type back-to-back
    // (check: if last special was at wave N, wave N+1 cannot be special)
    if (st->last_wave > 0 && st->last_wave + 1 == wave)
        return 0;

    double chance = 0.0;
    switch (biome)
    {
    case rr_biome_id_hell_creek: chance = 0.10; break;
    case rr_biome_id_garden:     chance = 0.09; break;
    default:                     return 0;  break;
    }

    if (chance <= 0.0) return 0;

    if (rr_frand() >= chance)
        return 0;

    uint8_t pool_count = rr_get_special_wave_count(biome);
    uint8_t idx = 0;
    if (pool_count > 1)
    {
        uint8_t attempts = 0;
        do
        {
            idx = (uint32_t)(rr_frand() * pool_count);
            attempts++;
        } while (idx == st->last_index && attempts < 10);
    }

    st->last_wave = wave;
    st->last_index = idx;
    st->cooldown = 3;

    return 1;
}