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

struct rr_maze_grid;

// Wave tick: uses wave number (uint32_t) — new tiered rarity system
uint32_t get_spawn_rarity(uint32_t wave);

// Backward compat: uses float difficulty (for Simulation.c)
uint32_t get_spawn_rarity_float(float difficulty);

// Zone spawn rarity: exact per-difficulty table for letters 0-60,
// wave-based fallback for letters above 60 (t..B).
uint8_t get_spawn_rarity_by_difficulty(uint8_t difficulty);

// Celestial (Miniboss) unlocked at wave 220+
uint32_t get_spawn_rarity_with_miniboss(uint32_t wave);

uint8_t get_spawn_id(uint8_t biome, struct rr_maze_grid *zone);

int should_spawn_at(uint8_t id, uint8_t rarity);

// ─── Special wave system ──────────────────────────────
void rr_special_wave_reset_all(void);
int rr_special_wave_should_trigger(uint8_t biome, uint32_t wave);
uint8_t rr_get_special_wave_count(uint8_t biome);
uint8_t rr_get_special_wave_mobs(uint8_t biome,
                                         uint8_t special_index,
                                         uint8_t *out_mobs);

uint8_t rr_special_wave_get_last_index(uint8_t biome);

// ─── Boss / Miniboss system ──────────────────────────
int rr_is_celestial_unlocked(uint32_t wave);
int rr_is_supernova_boss_unlocked(uint32_t wave);