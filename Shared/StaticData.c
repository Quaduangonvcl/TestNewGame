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

#include <Shared/StaticData.h>

#include <math.h>
#include <stdio.h>

#include <Shared/Utilities.h>

// clang-format off
struct rr_petal_base_stat_scale const offensive[rr_rarity_id_max] = {
    {4.0, 1.0},
    {6.8, 2.0},
    {11.6, 4.0},
    {20.0, 8.0},
    {34.0,  16},
    {58.0, 48},
    {98.4,144},
    {168.0,432},
    {288.0,1296},
    {480.0,3888},
    {800.0,11664},
    {1360.0,34992},
    {2312.0,104976},
    {3930.4,314928},
    {6681.7,944784},
    {11358.9,2834352},
    {19310.1,8503056},
};

struct rr_petal_base_stat_scale const defensive[rr_rarity_id_max] = {
    {4.0, 1.0},
    {8.0, 1.7},
    {16.0, 2.9},
    {32.0, 5.0},
    {64.0,  8.5},
    {192.0, 14.5},
    {576.0,24.6},
    {1728.0,42.0},
    {5184.0,72.0},
    {15552.0,120.0},
    {46656.0,200.0},
    {139968.0,340.0},
    {419904.0,578.0},
    {1259712.0,982.6},
    {3779136.0,1670.42},
    {11337408.0,2839.71},
    {34012224.0,4827.51},
};

struct rr_petal_data RR_PETAL_DATA[rr_petal_id_max] = {
//   id                     min_rarity              scale        dmg      hp   clump   cd 2cd  count
    {rr_petal_id_none,      rr_rarity_id_common,    offensive,  0.0f,   0.0f,   0.0f,   0,  0, {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}},
    {rr_petal_id_basic,     rr_rarity_id_common,    offensive, 10.0f,  15.0f,   0.0f,  50,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_pellet,    rr_rarity_id_common,    offensive,  8.0f,   5.0f,   0.0f,  13,  0, {1,2,2,3,3,5,6,6,6,7,7,7,7,7,7,7,7}},
    {rr_petal_id_fossil,    rr_rarity_id_common,    offensive,  5.0f, 150.0f,   0.0f, 100,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_stinger,   rr_rarity_id_common,    offensive, 70.0f,   3.0f,  10.0f, 150,  0, {1,1,1,1,1,3,5,5,6,6,7,7,7,7,7,7,7}},
    {rr_petal_id_berry,     rr_rarity_id_rare,      offensive,  5.0f,   5.0f,  12.0f,  13,  0, {1,1,1,1,1,2,3,3,3,4,4,4,4,4,4,4,4}},
    {rr_petal_id_shell,     rr_rarity_id_rare,      offensive, 10.0f,  16.0f,   0.0f,  50, 13, {1,1,1,1,1,2,3,3,3,4,4,4,4,4,4,4,4}},
    {rr_petal_id_peas,      rr_rarity_id_rare,      offensive, 22.0f,  12.0f,   8.0f,  13, 12, {4,4,4,4,4,4,5,5,5,6,6,6,6,6,6,6,6}},
    {rr_petal_id_leaf,      rr_rarity_id_unusual,   offensive,  9.0f,   8.0f,   8.0f,  38,  0, {1,1,1,1,1,2,2,2,2,3,3,3,3,3,3,3,3}},
    {rr_petal_id_egg,       rr_rarity_id_unusual,   defensive,  1.0f,  25.0f,  10.0f,  25,100, {3,3,3,2,2,2,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_magnet,    rr_rarity_id_unusual,   defensive,  2.0f,  25.0f,   0.0f,  38,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_uranium,   rr_rarity_id_rare,      offensive,  3.0f,  40.0f,   0.0f,  25, 25, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_feather,   rr_rarity_id_common,    defensive,  1.0f,   3.0f,   0.0f,  25,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_azalea,    rr_rarity_id_common,    defensive,  5.0f,  15.0f,  10.0f,  25, 50, {1,1,1,1,1,1,3,3,3,3,3,3,3,3,3,3,3}},
    {rr_petal_id_bone,      rr_rarity_id_common,    defensive,  2.5f,  25.0f,   0.0f,  68,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_web,       rr_rarity_id_rare,      defensive,  5.0f,   5.0f,   0.0f,  50, 13, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_seed,      rr_rarity_id_legendary, defensive,  1.0f,  75.0f,   0.0f,  63, 13, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_gravel,    rr_rarity_id_unusual,   offensive,  9.0f,  20.0f,   0.0f,  20, 10, {1,2,2,2,3,3,4,4,4,5,5,5,5,5,5,5,5}},
    {rr_petal_id_club,      rr_rarity_id_common,    offensive,  2.0f,1200.0f,   0.0f, 200,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_crest,     rr_rarity_id_rare,      offensive,  0.0f,   0.0f,   0.0f,   0,  0, {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}},
    {rr_petal_id_droplet,   rr_rarity_id_common,    offensive, 15.0f,   5.0f,   0.0f,  37,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_beak,      rr_rarity_id_unusual,   defensive,  5.0f,   5.0f,   0.0f,  55,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_lightning, rr_rarity_id_unusual,   offensive,  7.0f,   1.0f,   0.0f,  63,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_third_eye, rr_rarity_id_legendary, offensive,  0.0f,   0.0f,   0.0f,   0,  0, {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}},
    {rr_petal_id_nest,      rr_rarity_id_legendary, defensive,  5.0f,  25.0f,   0.0f, 250, 13, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_fireball,  rr_rarity_id_unusual,   offensive,260.0f,   1.0f,   0.0f, 600,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_meat,      rr_rarity_id_common,    offensive,  0.0f,1600.0f,   0.0f, 188, 13, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_bubble,    rr_rarity_id_common,    defensive,  1.0f,  25.0f,   0.0f, 150,  3, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_meteor,    rr_rarity_id_unusual,   defensive,  0.0f,   0.0f,   0.0f,  75,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_mandible,  rr_rarity_id_common,    offensive,  5.0f,  10.0f,   0.0f,  75,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_wax,       rr_rarity_id_unusual,   offensive, 10.0f,  10.0f,  10.0f,  38,  0, {2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2}},
    {rr_petal_id_sand,      rr_rarity_id_common,    offensive, 15.0f,  10.0f,  10.0f,  37,  0, {4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4}},
    {rr_petal_id_mint,        rr_rarity_id_unusual, offensive, 5.0f,  10.0f,  10.0f,  50, 25, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_hornet_egg,  rr_rarity_id_unusual, offensive, 3.0f,  25.0f,  10.0f,  25,100, {3,3,3,2,2,2,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_honeybee_egg,rr_rarity_id_unusual, defensive, 1.0f,  25.0f,  10.0f,  25,100, {3,3,3,2,2,2,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_sawblade,    rr_rarity_id_exotic,   offensive,22.0f,  30.0f,   0.0f,  63,  0, {1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2}},
    {rr_petal_id_rock,        rr_rarity_id_common,   offensive,9.0f,  100.0f,   0.0f, 100,  0, {1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2}},
    {rr_petal_id_stick,       rr_rarity_id_epic,  defensive, 1.0f,  10.0f,  10.0f,  25,100, {3,3,3,2,2,2,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_mjolnir,     rr_rarity_id_supernova,     offensive,35.0f,  1020.5f,   0.0f,  125,  0, {1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2}},
    {rr_petal_id_moon,        rr_rarity_id_exotic,     offensive,2.0f,  3200.0f,   0.0f,  900,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {rr_petal_id_cactus,        rr_rarity_id_common,   defensive, 1.0f,  15.0f,   0.0f,  50,  0, {1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2}},
    {rr_petal_id_cactus_golden, rr_rarity_id_unusual,  defensive, 2.0f,  25.0f,   0.0f,  50,  0, {1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2}},
    {rr_petal_id_fangs,         rr_rarity_id_unusual,  offensive,20.0f,  15.0f,  10.0f,  60,  0, {1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2}},
    {rr_petal_id_sponge,        rr_rarity_id_unusual,  defensive, 5.0f,  25.0f,   0.0f,  60,  0, {1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2}},
    {rr_petal_id_cotton,        rr_rarity_id_common,   defensive, 1.0f,  30.0f,   0.0f,  50,  0, {1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2}},
    {rr_petal_id_missle,        rr_rarity_id_rare,     offensive, 10.0f, 16.0f,   0.0f,  50, 13, {1,1,1,1,1,2,3,3,3,4,4,4,4,4,4,4,4}},
    {rr_petal_id_staff,         rr_rarity_id_common,   defensive, 1.0f,  20.0f,  12.0f,  50,  0, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
};    

char const *RR_PETAL_NAMES[rr_petal_id_max] = {
    "Secret",   "Petal",     "Pellet",    "Fossil", "Stinger",  "Berry",   "Shell",
    "Peas",     "Leaf",      "Egg",       "Magnet", "Uranium",  "Feather", "Azalea",
    "Bone",     "Web",       "Seed",      "Gravel", "Club",     "Crest",   "Droplet",
    "Beak",     "Lightning", "Third Eye", "Nest",   "Fireball", "Meat",    "Bubble",
    "Meteor",   "Mandible",  "Wax",       "Sand",   "Mint",
    "Hornet Egg", "Honeybee Egg",
    "Sawblade",
    "Rock",
    "Stick",
    "Mjolnir",
    "Moon",
    "Cactus",
    "Cactus Golden",
    "Fangs",
    "Sponge",
    "Cotton",
    "Missle",
    "Staff",
};
    
char const *RR_PETAL_DESCRIPTIONS[rr_petal_id_max] = {
    0,
    "It's just a petal",
    "Low damage, but there's lots",
    "It came from a dino",
    "Ow that hurts",
    "Gives your other petals more energy",
    "Poor snail",
    "Splits in 4. Or maybe 5 if you're a pro",
    "Heals you gradually",
    "Spawns a pet dinosaur to protect you",
    "Increases loot pickup radius. Stacks diminishingly",
    "Does damage to the owner and enemies in a large range",
    "It's so light it increases your movement speed. Stacks diminishingly",
    "It heals you",
    "Gives the player armor. Stacks diminishingly",
    "It slows everything down",
    "What does this one do",
    "Tiny rocks that stay on the ground and trip dinos",
    "Heavy and sturdy",
    "Increases your maximum vision range. Stacks diminishingly",
    "This mysterious petal reverses your petal rotation",
    "Stuns mobs and prevents them from moving",
    "A stunning display",
    "Your petals hate it and want to move further away. Stacks diminishingly",
    "Home sweet home",
    "Nice ball bro",
    "Meat meta",
    "Pop and you're gone. Does not stack",
    "Spawns a pet meteor to protect you",
    "Does more damage if target hp is below 50%",
    "Made by the bees",
    "Very fine",
    "Remember to feed your pets",
    "Spawns a pet hornet to protect you",
    "Spawns a pet honeybee to protect you",
    "Spinning disc of teeth",
    "Heavy and blunt",
    "Pointy and fast",
    "The hammer of thunder",
    "Mysterious and pale",
    "Spiky and defensive",
    "Spiky and golden",
    "Heals based on damage dealt by this petal",
    "Spreads damage taken by the flower over a period of time.\nIf destroyed, deals remaining damage all at once.",
    "Absorbs damage taken by the flower",
    "A homing missile",
    "Buffs your pets' speed and damage.\nRight-click to call them back.",
};

struct rr_mob_data RR_MOB_DATA[rr_mob_id_max] = {
//   id                                     min_rarity  max_rarity              hp dmg    rad  ai_passive_rarity    ai_neutral_rarity    ai_aggro_rarity       loot
    {rr_mob_id_triceratops,        rr_rarity_id_common, rr_rarity_id_max - 1,  45, 15, 30.0f, rr_rarity_id_common, rr_rarity_id_common, rr_rarity_id_max,     {{rr_petal_id_leaf,    0.15},{rr_petal_id_fossil,    0.05}}},
    {rr_mob_id_trex,               rr_rarity_id_common, rr_rarity_id_max - 1,  40, 25, 32.0f, rr_rarity_id_common, rr_rarity_id_common, rr_rarity_id_unusual, {{rr_petal_id_stinger, 0.05},{rr_petal_id_egg,       0.05}}},
    {rr_mob_id_fern,               rr_rarity_id_common, rr_rarity_id_max - 1,  10,  5, 24.0f, rr_rarity_id_max,    rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_leaf,     0.1},{rr_petal_id_azalea,    0.25}}},
    {rr_mob_id_tree,               rr_rarity_id_common, rr_rarity_id_max - 1, 100,  5, 64.0f, rr_rarity_id_max,    rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_leaf,     0.5},{rr_petal_id_peas,      0.25},{rr_petal_id_seed,      0.1}}},
    {rr_mob_id_pteranodon,         rr_rarity_id_common, rr_rarity_id_max - 1,  40, 15, 20.0f, rr_rarity_id_common, rr_rarity_id_common, rr_rarity_id_rare,    {{rr_petal_id_shell,   0.15},{rr_petal_id_beak,      0.15}}},
    {rr_mob_id_dakotaraptor,       rr_rarity_id_common, rr_rarity_id_max - 1,  35, 10, 25.0f, rr_rarity_id_common, rr_rarity_id_common, rr_rarity_id_epic,    {{rr_petal_id_crest,    0.1},{rr_petal_id_feather,    0.1},{rr_petal_id_pellet,    0.05}}},
    {rr_mob_id_pachycephalosaurus, rr_rarity_id_common, rr_rarity_id_max - 1,  35, 20, 20.0f, rr_rarity_id_common, rr_rarity_id_common, rr_rarity_id_common,  {{rr_petal_id_fossil,   0.1},{rr_petal_id_berry,      0.1},{rr_petal_id_web,       0.05}}},
    {rr_mob_id_ornithomimus,       rr_rarity_id_common, rr_rarity_id_max - 1,  25, 10, 20.0f, rr_rarity_id_common, rr_rarity_id_common, rr_rarity_id_max,     {{rr_petal_id_feather,  0.1},{rr_petal_id_droplet,   0.05},{rr_petal_id_pellet,     0.1}}},
    {rr_mob_id_ankylosaurus,       rr_rarity_id_common, rr_rarity_id_max - 1,  50, 10, 30.0f, rr_rarity_id_common, rr_rarity_id_common, rr_rarity_id_max,     {{rr_petal_id_club,    0.15},{rr_petal_id_gravel,     0.1}}},
    {rr_mob_id_meteor,             rr_rarity_id_common, rr_rarity_id_max - 1, 100, 10, 32.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_magnet,   0.5},{rr_petal_id_uranium,   0.05},{rr_petal_id_fireball,   1.0},{rr_petal_id_meteor, 2.0}}},
    {rr_mob_id_quetzalcoatlus,     rr_rarity_id_common, rr_rarity_id_max - 1,  65, 20, 28.0f, rr_rarity_id_common, rr_rarity_id_common, rr_rarity_id_common,  {{rr_petal_id_beak,    0.25},{rr_petal_id_fossil,     0.1},{rr_petal_id_lightning, 0.05}}},
    {rr_mob_id_edmontosaurus,      rr_rarity_id_common, rr_rarity_id_max - 1,  50, 15, 30.0f, rr_rarity_id_common, rr_rarity_id_common, rr_rarity_id_max,     {{rr_petal_id_bone,    0.15},{rr_petal_id_fossil,     0.1},{rr_petal_id_third_eye, 0.05}}},
    {rr_mob_id_ant,                rr_rarity_id_common, rr_rarity_id_max - 1,  10, 10, 20.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_pellet,   0.1},{rr_petal_id_leaf,       0.1},{rr_petal_id_mandible,  0.05}}},
    {rr_mob_id_hornet,             rr_rarity_id_common, rr_rarity_id_max - 1,  28, 25, 25.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_stinger,  0.1},{rr_petal_id_crest,     0.05}}},
    {rr_mob_id_dragonfly,          rr_rarity_id_common, rr_rarity_id_max - 1,  20, 10, 25.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_pellet,   0.1},{rr_petal_id_third_eye, 0.05}}},
    {rr_mob_id_honeybee,           rr_rarity_id_common, rr_rarity_id_max - 1,  12, 25, 22.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_wax,     0.05},{rr_petal_id_stinger,   0.05}}},
    {rr_mob_id_beehive,            rr_rarity_id_common, rr_rarity_id_max - 1,   0,  0, 30.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_wax,     0.05},{rr_petal_id_azalea,    0.05}}},
    {rr_mob_id_spider,             rr_rarity_id_common, rr_rarity_id_max - 1,  20, 25, 25.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_web,      0.1},{rr_petal_id_magnet,    0.01}}},
    {rr_mob_id_house_centipede,    rr_rarity_id_common, rr_rarity_id_max - 1,  25, 10, 23.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_peas,     0.1},{rr_petal_id_sand,      0.05}}},
    {rr_mob_id_lanternfly,         rr_rarity_id_common, rr_rarity_id_max - 1,  20, 10, 25.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_mint,     0.1},{rr_petal_id_sand,      0.05}}},
    {rr_mob_id_sandstone,          rr_rarity_id_common, rr_rarity_id_max - 1,  25, 15, 40.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_rock,    0.15},{rr_petal_id_sand,      0.10},{rr_petal_id_sawblade, 0.05}}},
    {rr_mob_id_kelp,               rr_rarity_id_common, rr_rarity_id_max - 1,  10,  5, 24.0f, rr_rarity_id_max,    rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_leaf,     0.1},{rr_petal_id_azalea,    0.25}}},
    {rr_mob_id_king_mackarel,      rr_rarity_id_common, rr_rarity_id_max - 1,  35, 15, 28.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_shell,   0.05},{rr_petal_id_bubble,    0.10},{rr_petal_id_meat,     0.01}}},
    {rr_mob_id_seagull,            rr_rarity_id_common, rr_rarity_id_max - 1,  20, 10, 22.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_feather,  0.1},{rr_petal_id_beak,      0.10},{rr_petal_id_nest,     0.01}}},
    {rr_mob_id_sea_snail,          rr_rarity_id_common, rr_rarity_id_max - 1,  50,  8, 30.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_shell,    0.1},{rr_petal_id_bubble,    0.05}}},
    {rr_mob_id_pectinodon,         rr_rarity_id_common, rr_rarity_id_max - 1,  30, 12, 25.0f, rr_rarity_id_common, rr_rarity_id_max,    rr_rarity_id_max,     {{rr_petal_id_fossil,   0.1},{rr_petal_id_berry,     0.10},{rr_petal_id_web,      0.05}}},
};

char const *RR_MOB_NAMES[rr_mob_id_max] = {
"Triceratops","T-Rex","Fern","Tree","Pteranodon","Dakotaraptor",
"Pachycephalosaurus","Ornithomimus","Ankylosaurus","Meteor",
"Quetzalcoatlus","Edmontosaurus","Ant","Hornet","Dragonfly",
"Honeybee","Beehive","Spider","House Centipede","Lanternfly","Sandstone",
"Kelp","King Mackarel","Seagull","Sea Snail","Pectinodon"
};

uint32_t RR_MOB_DIFFICULTY_COEFFICIENTS[rr_mob_id_max] = {
    3, //tric
    4, //trex
    1, //fern
    2, //tree
    5, //pter
    5, //dako
    3, //pachy
    2, //ornith
    4, //anky
    1, //meteor
    5, //quetz
    3, //edmo
    1, //ant
    3, //hornet
    2, //dragonfly
    1, //honeybee
    3, //beehive
    3, //spider
    1, //house centipede
    2, //lanternfly
    2, //sandstone
    1, //kelp
    3, //king mackarel
    2, //seagull
    1, //sea snail
    3, //pectinodon
};

double RR_HELL_CREEK_MOB_ID_RARITY_COEFFICIENTS[rr_mob_id_max] = {
    50,   //tric
    100,  //trex
    15,   //fern
    0.25, //tree
    75,   //pter
    50,   //dako
    25,   //pachy
    40,   //ornith
    25,   //anky
    1,    //meteor
    75,   //quetz
    25,   //edmo
};
double RR_GARDEN_MOB_ID_RARITY_COEFFICIENTS[rr_mob_id_max] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 2, 1, 2, 1, 2, 0, 0, 0, 0, 0, 0};
double RR_OCEAN_MOB_ID_RARITY_COEFFICIENTS[rr_mob_id_max] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 2, 1, 2};

struct rr_petal_rarity_scale RR_PETAL_RARITY_SCALE[rr_rarity_id_max] = {
    {1,    240, 45 },
    {1.8,  120, 60 },
    {3.5,  60,  75 },
    {6.8,  30,  100},
    {12.5, 15,  125},
    {24.5, 7.5, 150},
    {60,   2.5, 200},
    {180,  0.5, 250},
    {540,  0.1, 300},
    {1620, 0.02, 350},
    {4860, 0.004, 400},
    {14580, 0.0008, 450},
    {43740, 0.00016, 500},
    {131220, 0.000032, 550},
    {393660, 0.0000064, 600},
    {1180980, 0.00000128, 650},
    {3542940, 0.000000256, 700},
};

struct rr_mob_rarity_scale RR_MOB_RARITY_SCALING[rr_rarity_id_max] = {
    {1,        2.5,    1   },
    {2.4,      4.25,   1.2 },
    {6,        7.25,   1.5 },
    {14.4,     12.5,   2   },
    {40,       21.25,  2.8 },
    {192,      36.25,  4   },
    {2560,     61.5,   5.5 },
    {38400,    105,    7   },
    {115200,   125,    8   },
    {345600,   150,    9   },
    {1036800,  175,    10  },
    {3110400,  525,    11  },
    {9331200,  1575,   12  },
    {27993600, 4725,   13  },
    {83980800, 14175,  14  },
    {1217721600, 205538, 15 },
    {44446838400, 7502119, 16},
};
// clang-format on

uint32_t RR_RARITY_COLORS[rr_rarity_id_max] = {
    0xff7eef6d, 0xffffe65d, 0xff4d52e3, 0xff861fde,
    0xffde1f1f, 0xff1fdbde, 0xffff2b75, 0xff2bffa3,
    0xffF5E080, 0xffF0F0F0, 0xff60F0C8,
    0xffBA6A79, 0xfff09f9c, 0xff1a1a3a,
    0xffc020c0, 0xff5080fb, 0xffffd700};

char const *RR_RARITY_NAMES[rr_rarity_id_max] = {
    "Common",    "Unusual", "Rare",   "Epic",
    "Legendary", "Mythic",  "Exotic", "Ancient",
    "Eternal",   "Unique",  "Hyper",
    "Galaxium",  "Celestial", "Void",
    "Singularity", "Supernova", "Absolute Eternity"};

double RR_MOB_WAVE_RARITY_COEFFICIENTS[rr_rarity_id_max + 1] = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};

double RR_DROP_RARITY_COEFFICIENTS[rr_rarity_id_max] = {
    0, 1, 1.05, 1.1025, 1.1576, 1.2155, 1.2763, 1.3401, 1.4071, 1.4775,
    1.5513, 1.6289, 1.7103, 1.7959, 1.8856, 1.9799, 2.0789};
double RR_MOB_LOOT_RARITY_COEFFICIENTS[rr_rarity_id_max] = {1,   1.1, 1.2, 1.3,
                                                              1.4, 1.5, 1.6, 1.7,
                                                              1.8, 1.9, 2.0, 2.1,
                                                              2.2, 2.3, 2.4, 2.5,
                                                              2.6};

static void init_game_coefficients()
{
    double sum = 1;
    double sum2 = 1;
    for (uint64_t a = 1; a < rr_rarity_id_max; ++a)
        RR_MOB_LOOT_RARITY_COEFFICIENTS[a] *=
            RR_MOB_LOOT_RARITY_COEFFICIENTS[a - 1];
    for (uint64_t a = 1; a < rr_rarity_id_max - 1; ++a)
    {
        sum += (RR_DROP_RARITY_COEFFICIENTS[a + 1] =
                    RR_DROP_RARITY_COEFFICIENTS[a] /
                    RR_DROP_RARITY_COEFFICIENTS[a + 1]);
    }
    for (uint64_t a = 1; a < rr_rarity_id_max; ++a)
    {
        RR_DROP_RARITY_COEFFICIENTS[a] = RR_DROP_RARITY_COEFFICIENTS[a] / sum +
                                         RR_DROP_RARITY_COEFFICIENTS[a - 1];
    }
    RR_DROP_RARITY_COEFFICIENTS[rr_rarity_id_max - 1] = 1;
    for (uint64_t a = 1; a < rr_rarity_id_max - 1; ++a)
    {
        sum2 += (RR_MOB_WAVE_RARITY_COEFFICIENTS[a + 1] =
                     RR_MOB_WAVE_RARITY_COEFFICIENTS[a] /
                     RR_MOB_WAVE_RARITY_COEFFICIENTS[a + 1]);
    }
    for (uint64_t a = 1; a < rr_rarity_id_max; ++a)
    {
        RR_MOB_WAVE_RARITY_COEFFICIENTS[a] =
            RR_MOB_WAVE_RARITY_COEFFICIENTS[a] / sum2 +
            RR_MOB_WAVE_RARITY_COEFFICIENTS[a - 1];
    }
    RR_MOB_WAVE_RARITY_COEFFICIENTS[rr_rarity_id_max - 1] = 1;
    for (uint64_t mob = 1; mob < rr_mob_id_max; ++mob)
    {
        RR_HELL_CREEK_MOB_ID_RARITY_COEFFICIENTS[mob] +=
            RR_HELL_CREEK_MOB_ID_RARITY_COEFFICIENTS[mob - 1];
        RR_GARDEN_MOB_ID_RARITY_COEFFICIENTS[mob] +=
            RR_GARDEN_MOB_ID_RARITY_COEFFICIENTS[mob - 1];
        RR_OCEAN_MOB_ID_RARITY_COEFFICIENTS[mob] +=
            RR_OCEAN_MOB_ID_RARITY_COEFFICIENTS[mob - 1];
    }
    for (uint64_t mob = 0; mob < rr_mob_id_max; ++mob)
    {
        RR_HELL_CREEK_MOB_ID_RARITY_COEFFICIENTS[mob] /=
            RR_HELL_CREEK_MOB_ID_RARITY_COEFFICIENTS[rr_mob_id_max - 1];
        RR_GARDEN_MOB_ID_RARITY_COEFFICIENTS[mob] /=
            RR_GARDEN_MOB_ID_RARITY_COEFFICIENTS[rr_mob_id_max - 1];
    }
    if (RR_OCEAN_MOB_ID_RARITY_COEFFICIENTS[rr_mob_id_max - 1] > 0)
        for (uint64_t mob = 0; mob < rr_mob_id_max; ++mob)
            RR_OCEAN_MOB_ID_RARITY_COEFFICIENTS[mob] /=
                RR_OCEAN_MOB_ID_RARITY_COEFFICIENTS[rr_mob_id_max - 1];
}

#define offset(a, b)                                                           \
    ((x + a < 0 || y + b < 0 || x + a >= size / 2 || y + b >= size / 2)        \
         ? 0                                                                   \
         : template[(y + b) * size / 2 + x + a])
#define maze_grid(x, y) maze[(y)*size + (x)]

static void init_maze(uint32_t size, uint8_t *template,
                      struct rr_maze_grid *maze)
{
    for (int32_t y = 0; y < size / 2; ++y)
    {
        for (int32_t x = 0; x < size / 2; ++x)
        {
            uint8_t this_tile = offset(0, 0);
            maze_grid(x * 2, y * 2).difficulty = this_tile;
            maze_grid(x * 2 + 1, y * 2).difficulty = this_tile;
            maze_grid(x * 2, y * 2 + 1).difficulty = this_tile;
            maze_grid(x * 2 + 1, y * 2 + 1).difficulty = this_tile;
            this_tile = this_tile != 0;
            // top left
            uint8_t top = offset(0, -1);
            uint8_t bottom = offset(0, 1);
            if (this_tile)
            {
                if (top == 0)
                {
                    if (offset(-1, 0) == 0)
                        maze_grid(x * 2, y * 2).value = 7;
                    else
                        maze_grid(x * 2, y * 2).value = this_tile;
                    if (offset(1, 0) == 0)
                        maze_grid(x * 2 + 1, y * 2).value = 5;
                    else
                        maze_grid(x * 2 + 1, y * 2).value = this_tile;
                }
                else
                {
                    maze_grid(x * 2, y * 2).value = this_tile;
                    maze_grid(x * 2 + 1, y * 2).value = this_tile;
                }
                if (bottom == 0)
                {
                    if (offset(-1, 0) == 0)
                        maze_grid(x * 2, y * 2 + 1).value = 6;
                    else
                        maze_grid(x * 2, y * 2 + 1).value = this_tile;
                    if (offset(1, 0) == 0)
                        maze_grid(x * 2 + 1, y * 2 + 1).value = 4;
                    else
                        maze_grid(x * 2 + 1, y * 2 + 1).value = this_tile;
                }
                else
                {
                    maze_grid(x * 2, y * 2 + 1).value = this_tile;
                    maze_grid(x * 2 + 1, y * 2 + 1).value = this_tile;
                }
            }
            else
            {
                if (top)
                {
                    if (offset(-1, 0) && offset(-1, -1))
                        maze_grid(x * 2, y * 2).value = 15;
                    else
                        maze_grid(x * 2, y * 2).value = this_tile;
                    if (offset(1, 0) && offset(1, -1))
                        maze_grid(x * 2 + 1, y * 2).value = 13;
                    else
                        maze_grid(x * 2 + 1, y * 2).value = this_tile;
                }
                else
                {
                    maze_grid(x * 2, y * 2).value = this_tile;
                    maze_grid(x * 2 + 1, y * 2).value = this_tile;
                }
                if (bottom)
                {
                    if (offset(-1, 0) && offset(-1, 1))
                        maze_grid(x * 2, y * 2 + 1).value = 14;
                    else
                        maze_grid(x * 2, y * 2 + 1).value = this_tile;
                    if (offset(1, 0) && offset(1, 1))
                        maze_grid(x * 2 + 1, y * 2 + 1).value = 12;
                    else
                        maze_grid(x * 2 + 1, y * 2 + 1).value = this_tile;
                }
                else
                {
                    maze_grid(x * 2, y * 2 + 1).value = this_tile;
                    maze_grid(x * 2 + 1, y * 2 + 1).value = this_tile;
                }
            }
        }
    }
}

static void print_chances(float difficulty)
{
    printf("-----Chances for %.0f-----\n", difficulty);
    uint32_t rarity_cap = rr_rarity_id_common + (difficulty + 7) / 8;
    if (rarity_cap >= rr_rarity_id_max - 1)
        rarity_cap = rr_rarity_id_max - 1;
    uint32_t rarity = rarity_cap >= 2 ? rarity_cap - 2 : 0;
    for (; rarity <= rarity_cap; ++rarity)
    {
        float start =
            rarity == 0
                ? 0
                : pow(1 - (1 - RR_MOB_WAVE_RARITY_COEFFICIENTS[rarity]) * 0.3,
                      pow(1.5, difficulty));
        float end =
            rarity == rarity_cap
                ? 1
                : pow(1 - (1 - RR_MOB_WAVE_RARITY_COEFFICIENTS[rarity + 1]) *
                              0.3,
                      pow(1.5, difficulty));
        printf("%s: %.9f (1 per %.4f)\n", RR_RARITY_NAMES[rarity], end - start,
               1 / (end - start));
    }
}

double RR_BASE_CRAFT_CHANCES[rr_rarity_id_max - 1] = {0.64, 0.32, 0.16, 0.08,
                                                       0.04, 0.02, 0.01, 0.006, 0.004, 0.002, 0.001, 0.0005, 0.00025, 0.000125, 0.0000625, 0.00005};
double RR_CRAFT_CHANCES[rr_rarity_id_max - 1];

static double from_prd_base(double C)
{
    double pProcOnN = 0;
    double pProcByN = 0;
    double sumNpProcOnN = 0;

    double maxFails = ceil(1 / C);
    for (uint32_t N = 1; N <= maxFails; ++N)
    {
        pProcOnN = fmin(1, N * C) * (1 - pProcByN);
        pProcByN += pProcOnN;
        sumNpProcOnN += N * pProcOnN;
    }
    return (1 / sumNpProcOnN);
}

static double get_prd_base(double p)
{
    if (p == 0)
        return 0;
    double Cupper = p;
    double Clower = 0;
    double Cmid = p / 2;
    double p1 = 0;
    double p2 = 1;
    uint32_t iter = 0;
    while (1)
    {
        Cmid = (Cupper + Clower) / 2;
        p1 = from_prd_base(Cmid);
        if (fabs(p1 - p2) < 1e-15 || ++iter > 200)
            break;

        if (p1 > p)
            Cupper = Cmid;
        else
            Clower = Cmid;
        p2 = p1;
    }
    return Cmid;
}

#define init(MAZE)                                                             \
    init_maze(sizeof(RR_MAZE_##MAZE[0]) / sizeof(struct rr_maze_grid),         \
              &RR_MAZE_TEMPLATE_##MAZE[0][0], &RR_MAZE_##MAZE[0][0]);

void rr_static_data_init()
{
    for (uint32_t r = 0; r < rr_rarity_id_max - 1; ++r)
        RR_CRAFT_CHANCES[r] = get_prd_base(RR_BASE_CRAFT_CHANCES[r]);
    init_game_coefficients();
    init(HELL_CREEK);
    init(GARDEN);
    init(BURROW);
    init(WAVE_HC);
    init(WAVE_GA);
    init(WAVE_OC);
    init(OCEAN);

#ifdef RR_SERVER
    print_chances(1);  // c
    print_chances(4);  // C
    print_chances(8);  // u
    print_chances(12); // U
    print_chances(16); // r
    print_chances(20); // R
    print_chances(24); // e
    print_chances(28); // E
    print_chances(32); // l
    print_chances(36); // L
    print_chances(40); // m
    print_chances(44); // M
    print_chances(48); // x
    print_chances(52); // X
    print_chances(57); // a
    print_chances(60); // A
    print_chances(65); // t
    print_chances(68); // T
    print_chances(73); // n
    print_chances(76); // N
    print_chances(81); // h
    print_chances(84); // H
    print_chances(89); // g
    print_chances(92); // G
    print_chances(97); // s
    print_chances(100); // S
    print_chances(105); // v
    print_chances(108); // V
    print_chances(113); // i
    print_chances(116); // I
    print_chances(121); // o
    print_chances(124); // O
    print_chances(129); // b
    print_chances(132); // B
#endif
}

double xp_to_reach_level(uint32_t level)
{
    return 100.0 * level * level;
}

uint32_t level_from_xp(double xp)
{
    uint32_t level = 1;
    while (xp >= xp_to_reach_level(level + 1))
        xp -= xp_to_reach_level(++level);
    return level;
}

#define _ 0
#define c 1
#define C 4
#define u 8
#define U 12
#define r 16
#define R 20
#define e 24
#define E 28
#define l 32
#define L 36
#define m 40
#define M 44
#define x 48
#define X 52
#define a 57
#define A 60
#define t 65
#define T 68
#define n 73
#define N 76
#define h 81
#define H 84
#define g 89
#define G 92
#define s 97
#define S 100
#define v 105
#define V 108
#define i 113
#define I 116
#define o 121
#define O 124
#define b 129
#define B 132

#define RR_DEFINE_MAZE(name, size)                                             \
    struct rr_maze_grid RR_MAZE_##name[size][size];                            \
    uint8_t RR_MAZE_TEMPLATE_##name[size / 2][size / 2]
// clang-format off
RR_DEFINE_MAZE(HELL_CREEK, 80) = {
//                     11  13  15  17  19  21  23  25  27  29  31  33  35  37  39
// 1 2 3 4 5 6 7 8 9 10  12  14  16  18  20  22  24  26  28  30  32  34  36  38
{_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_}, // 0
{_,A,A,A,A,A,_,_,X,X,X,X,x,x,x,x,x,x,x,x,x,x,x,M,M,M,M,M,M,M,M,M,M,M,M,M,M,x,x,_}, // 1
{_,A,A,A,_,_,_,X,X,X,X,_,_,x,x,x,_,_,_,x,_,x,x,_,_,_,_,_,_,M,_,_,M,M,M,x,_,_,x,_}, // 2
{_,A,A,a,a,_,_,X,X,X,_,_,X,X,x,_,_,x,x,x,x,x,_,_,M,M,M,M,_,M,M,_,_,_,x,x,x,_,_,_}, // 3
{_,A,_,a,a,a,_,_,X,_,_,X,X,X,_,_,x,x,x,x,_,x,_,M,M,M,_,M,M,M,M,M,_,x,x,x,x,x,_,_}, // 4
{_,A,_,_,a,a,a,_,_,_,X,X,X,_,_,X,x,x,_,x,x,x,_,M,M,_,_,_,_,M,M,_,_,x,x,x,x,x,_,_}, // 5
{_,_,_,_,_,a,a,_,_,X,X,X,_,_,X,X,X,_,_,x,_,x,_,M,M,_,M,M,_,_,m,_,_,_,x,x,x,_,_,_}, // 6
{_,_,_,_,a,a,_,_,X,X,X,_,_,X,X,X,_,_,x,x,x,x,_,M,M,M,M,M,M,_,m,_,m,_,_,x,_,_,m,_}, // 7
{_,_,_,a,a,_,_,a,X,X,_,_,_,_,X,X,X,_,_,_,x,x,_,M,M,_,M,M,M,_,m,_,m,m,_,_,_,m,m,_}, // 8
{_,_,X,X,_,_,a,a,a,_,_,x,_,_,X,X,X,X,X,_,x,x,_,_,M,_,_,M,M,_,m,_,m,m,m,m,_,_,L,_}, // 9
{_,X,X,_,_,a,a,a,_,_,x,x,_,X,X,_,_,_,X,_,x,X,X,_,M,M,_,_,_,_,m,_,_,m,m,m,m,_,L,_}, // 10
{_,X,X,_,a,a,a,_,_,x,x,x,_,X,X,_,a,X,X,_,X,X,X,_,_,m,m,m,m,m,m,m,m,m,m,m,L,L,L,_}, // 11
{_,X,X,_,_,a,a,_,x,x,x,x,_,X,X,_,_,_,X,_,X,_,_,_,_,_,m,m,m,m,_,_,_,_,_,_,L,L,L,_}, // 12
{_,_,X,X,_,_,_,_,x,x,_,x,_,X,X,_,a,_,a,_,X,_,A,A,a,_,_,_,_,_,_,A,A,A,A,_,_,_,L,_}, // 13
{_,_,_,X,X,_,_,x,x,_,_,M,_,_,X,a,a,a,a,_,X,_,_,a,a,a,a,a,a,a,a,a,A,A,A,A,_,_,L,_}, // 14
{_,m,_,_,X,X,x,x,_,_,M,M,_,_,_,a,a,a,_,_,X,X,_,_,a,_,_,a,_,_,_,_,A,A,A,A,A,_,L,_}, // 15
{_,m,m,_,_,X,X,_,_,M,M,M,_,a,_,_,_,_,_,X,X,X,X,_,_,_,a,a,_,_,E,_,_,_,_,_,_,_,L,_}, // 16
{_,m,m,m,_,_,_,_,_,_,_,M,_,a,a,a,a,X,X,X,X,X,X,X,a,a,a,_,_,E,E,l,_,_,l,l,l,_,L,_}, // 17
{_,m,m,m,_,M,M,M,_,M,M,M,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,E,E,_,l,l,_,l,_,l,_,L,_}, // 18
{_,m,_,m,m,m,_,M,M,M,M,M,_,e,e,e,e,e,e,e,e,_,E,E,E,E,E,E,E,_,_,_,l,l,l,_,l,L,L,_}, // 19
{_,m,_,_,_,_,_,_,_,_,_,_,_,e,e,e,e,e,_,_,e,E,E,_,_,_,_,_,E,E,_,l,l,_,_,_,_,_,_,_}, // 20
{_,m,m,m,L,L,L,_,l,l,l,l,_,_,_,_,e,e,e,_,_,_,_,_,R,R,R,_,_,E,E,l,_,_,U,U,U,U,U,_}, // 21
{_,_,_,_,_,_,L,_,l,l,l,l,l,l,l,_,_,e,e,e,e,e,R,R,R,R,R,R,_,_,E,_,_,_,U,U,_,_,U,_}, // 22
{_,L,L,_,L,L,L,_,_,_,_,l,l,_,l,l,_,_,_,e,_,_,_,_,_,R,R,R,R,_,_,_,r,_,_,r,r,_,U,_}, // 23
{_,_,L,_,_,L,_,_,l,l,_,_,l,l,l,l,l,_,e,e,e,_,c,c,_,_,R,R,R,R,R,R,r,r,_,r,r,_,U,_}, // 24
{_,_,L,L,L,L,_,l,l,l,l,_,l,_,l,_,l,_,e,e,e,_,c,c,c,_,_,_,_,_,_,_,r,r,_,_,r,_,U,_}, // 25
{_,l,L,_,_,_,_,l,l,l,l,_,l,l,l,l,l,_,_,e,_,_,_,c,_,_,C,_,C,C,u,_,_,r,r,r,r,_,U,_}, // 26
{_,l,_,_,l,l,_,_,_,l,_,_,l,_,l,l,_,_,e,e,_,_,_,C,C,_,C,C,C,_,u,u,_,_,_,_,_,_,U,_}, // 27
{_,l,_,_,l,l,l,l,l,l,l,l,l,l,l,_,_,e,e,_,_,M,_,_,C,C,C,_,C,u,u,u,u,u,u,u,u,u,u,_}, // 28
{_,l,l,_,_,_,_,_,_,l,_,E,l,l,_,_,E,e,_,_,M,M,x,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_}, // 29
{_,_,l,l,l,l,l,l,l,l,E,E,E,_,_,E,E,_,_,M,M,_,x,x,_,_,A,A,_,_,a,a,a,a,a,a,a,a,a,_}, // 30
{_,l,l,_,_,_,_,_,_,l,_,E,_,_,E,E,_,_,M,M,_,_,_,x,x,_,_,A,A,A,a,a,_,_,_,_,_,_,a,_}, // 31
{_,l,_,_,l,l,l,_,_,l,_,E,E,E,E,_,_,M,M,_,_,_,_,_,x,x,_,_,A,A,A,_,_,a,a,a,a,a,a,_}, // 32
{_,l,_,l,l,_,l,l,_,l,_,_,_,_,_,_,M,M,_,_,M,_,M,_,_,x,x,_,_,A,A,_,_,a,_,_,_,_,X,_}, // 33
{_,l,_,l,_,_,_,l,l,l,l,l,l,_,_,m,M,_,_,M,M,M,M,M,_,_,x,x,_,_,A,A,_,a,_,A,A,_,X,_}, // 34
{_,L,_,l,l,_,l,l,_,_,_,l,_,_,m,m,M,M,M,M,_,M,_,M,M,M,M,x,x,_,_,A,_,a,_,_,A,_,X,_}, // 35
{_,L,_,_,l,l,l,_,_,m,_,_,_,m,m,_,M,M,_,M,M,M,M,M,_,M,M,_,x,x,_,_,_,a,a,a,A,_,X,_}, // 36
{_,L,L,_,_,_,_,_,L,m,m,_,m,m,_,_,M,M,M,M,_,M,_,M,M,M,M,_,_,x,x,_,_,_,_,_,_,_,X,_}, // 37
{_,L,L,L,L,L,L,L,L,_,m,m,m,_,_,_,M,_,_,M,M,M,M,M,_,_,M,_,_,_,x,x,x,x,X,X,X,X,X,_}, // 38
{_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_}, // 39
};
// clang-format on
RR_DEFINE_MAZE(GARDEN, 80) = {
    {_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_}, // 0
    {_,_,_,_,_,_,_,_,_,_,_,_,_,_,c,c,c,c,c,c,c,c,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_}, // 1
    {_,_,_,c,c,_,_,_,_,_,_,_,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,_,_,_,_,_,_,_,_,_,_,_,_}, // 2
    {_,_,c,c,c,c,_,_,_,_,_,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,_,_,_,_,_,_,_,_,_,_}, // 3
    {_,_,c,c,c,c,_,_,_,c,c,c,c,c,_,_,_,_,_,_,_,_,_,c,_,c,c,c,c,c,c,c,_,_,_,_,_,_,_,_}, // 4
    {_,_,c,c,c,_,_,_,c,c,c,c,c,_,_,_,_,_,_,_,_,_,_,_,_,_,_,c,c,c,c,c,c,_,_,_,_,_,_,_}, // 5
    {_,_,c,c,c,_,_,_,c,c,c,c,_,_,_,c,c,c,c,c,c,c,c,c,c,_,_,_,_,c,c,c,c,c,_,_,_,_,_,_}, // 6
    {_,_,_,c,c,_,_,c,c,c,c,_,_,_,c,c,c,c,c,c,c,c,c,c,c,c,c,_,_,_,c,c,c,c,c,_,_,_,_,_}, // 7
    {_,_,_,_,c,_,_,c,c,c,c,_,_,c,c,c,_,_,_,_,_,_,_,_,c,c,c,c,c,_,_,c,c,c,c,c,_,_,_,_}, // 8
    {_,_,_,_,c,_,_,_,c,c,_,_,_,c,c,_,_,_,_,_,_,_,_,_,_,_,c,c,c,c,_,_,c,c,c,c,_,_,_,_}, // 9
    {_,_,_,c,c,c,_,_,_,_,_,_,c,c,c,_,_,_,_,_,c,c,c,c,_,_,_,c,c,c,_,_,c,c,c,c,c,_,_,_}, // 10
    {_,_,_,c,c,c,c,_,_,_,_,_,c,c,_,_,_,_,c,c,c,c,c,c,c,_,_,_,c,c,c,_,_,c,c,c,c,_,_,_}, // 11
    {_,_,c,c,_,c,c,c,c,c,c,c,c,c,_,_,_,_,c,c,c,c,_,_,c,c,_,_,_,c,c,c,_,_,c,c,c,_,_,_}, // 12
    {_,_,c,c,_,_,_,_,c,c,c,c,c,_,_,_,_,_,c,_,c,c,_,_,_,c,c,_,_,_,c,c,_,_,c,c,c,c,_,_}, // 13
    {_,_,c,_,_,_,_,_,_,_,c,c,c,_,_,_,_,_,c,_,_,c,c,_,_,c,c,_,_,_,c,c,_,_,_,c,c,c,_,_}, // 14
    {_,_,c,_,_,_,_,_,_,c,c,c,_,_,_,_,c,c,c,c,_,_,c,c,c,c,c,_,_,_,c,c,_,_,_,c,c,c,_,_}, // 15
    {_,_,c,c,_,_,c,c,c,c,c,_,_,_,c,c,c,c,c,c,_,_,_,c,c,c,_,_,_,c,c,c,_,_,_,c,c,c,c,_}, // 16
    {_,_,c,c,c,c,c,c,c,_,_,_,_,_,c,c,c,_,c,c,c,_,_,_,_,_,_,_,_,c,c,c,_,_,_,c,c,c,c,_}, // 17
    {_,_,_,c,c,c,_,_,_,_,_,_,_,c,c,c,_,_,_,c,c,c,_,_,_,_,_,_,c,c,c,c,_,_,_,c,c,c,c,_}, // 18
    {_,c,_,_,_,_,_,_,_,_,_,_,_,c,c,c,_,_,_,_,c,c,c,_,_,_,_,c,c,c,c,_,_,_,_,c,c,c,c,_}, // 19
    {_,c,c,_,_,_,_,_,_,_,_,_,c,c,c,_,_,c,c,_,_,c,c,c,_,_,c,c,c,c,_,_,_,_,c,c,c,c,c,_}, // 20
    {_,c,c,c,_,_,_,_,_,_,_,c,c,c,c,_,c,c,c,c,_,_,c,c,c,c,c,c,_,_,_,_,_,_,c,c,c,c,c,_}, // 21
    {_,_,c,c,c,c,c,c,c,c,c,c,c,c,_,_,c,_,_,c,c,_,_,c,c,c,c,_,_,_,_,_,_,_,c,c,c,c,_,_}, // 22
    {_,_,_,_,c,c,c,c,c,c,c,c,c,_,_,_,c,_,c,c,c,_,_,_,_,c,c,_,_,_,_,_,_,c,c,c,c,c,_,_}, // 23
    {_,_,_,c,c,_,_,c,c,_,_,_,_,_,c,c,c,c,c,c,_,_,_,_,c,c,c,_,_,_,_,_,c,c,c,c,c,c,_,_}, // 24
    {_,_,c,c,_,_,c,c,c,_,_,_,_,_,c,c,c,c,c,_,_,_,_,_,c,c,_,_,_,_,_,c,c,c,c,c,c,c,_,_}, // 25
    {_,c,c,_,_,c,c,c,_,_,_,_,c,c,c,_,_,_,_,_,_,_,_,c,c,_,_,c,c,c,c,c,c,c,c,c,c,_,_,_}, // 26
    {_,c,c,_,c,c,c,_,_,_,_,c,c,c,_,_,_,_,_,_,_,c,c,c,c,_,c,c,c,c,c,c,_,_,_,c,c,_,_,_}, // 27
    {_,c,_,_,c,c,_,_,_,_,c,c,c,_,_,_,c,c,_,_,c,c,c,c,_,_,c,c,c,c,c,_,_,_,_,c,c,_,_,_}, // 28
    {_,_,_,c,c,_,_,_,_,_,c,c,c,_,_,c,c,c,c,_,c,c,c,_,_,_,_,_,c,c,_,_,_,_,_,c,c,_,_,_}, // 29
    {_,_,c,c,c,c,_,_,_,_,_,c,c,_,_,c,c,c,c,c,c,c,_,_,_,_,_,_,c,_,_,_,_,_,c,c,_,_,_,_}, // 30
    {_,c,c,_,c,c,c,c,_,_,_,c,_,_,_,_,c,c,c,c,c,_,_,_,_,_,_,c,c,_,_,_,_,c,c,_,_,_,_,_}, // 31
    {_,c,c,_,_,_,_,c,c,c,c,c,c,c,_,_,_,_,_,_,c,c,_,_,_,_,_,c,c,_,_,_,c,c,c,_,_,_,_,_}, // 32
    {_,_,c,c,_,_,_,_,_,_,c,_,c,c,c,_,_,_,_,_,c,c,c,_,_,c,c,c,c,c,c,c,c,c,_,_,_,_,_,_}, // 33
    {_,_,c,c,c,c,c,c,_,_,_,_,_,_,c,c,_,_,_,_,_,c,c,c,c,c,c,c,c,c,c,c,c,_,_,_,_,_,_,_}, // 34
    {_,_,_,_,c,c,c,c,c,c,c,c,c,_,_,c,c,c,_,_,_,_,_,_,_,c,c,c,c,c,c,c,_,_,_,_,_,_,_,_}, // 35
    {_,_,_,_,_,_,_,_,_,c,c,c,c,c,_,_,c,c,c,c,c,_,_,c,c,c,c,c,c,c,_,_,_,_,_,_,_,_,_,_}, // 36
    {_,_,_,_,_,_,_,_,_,_,c,c,c,c,c,_,_,c,c,c,c,c,c,c,c,c,c,c,_,_,_,_,_,_,_,_,_,_,_,_}, // 37
    {_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_}, // 38
    {_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_} // 39
};
RR_DEFINE_MAZE(WAVE_HC, 10) = {
    {_,_,_,_,_},
    {_,c,c,c,_},
    {_,c,c,c,_},
    {_,c,c,c,_},
    {_,_,_,_,_}
};
RR_DEFINE_MAZE(WAVE_GA, 10) = {
    {_,_,c,_,_},
    {_,c,c,c,_},
    {c,c,c,c,c},
    {_,c,c,c,_},
    {_,_,c,_,_}
};
RR_DEFINE_MAZE(WAVE_OC, 10) = {
    {_,c,c,_,_},
    {_,c,c,_,_},
    {_,_,c,_,_},
    {_,_,c,c,_},
    {_,_,c,c,_}
};
RR_DEFINE_MAZE(BURROW, 4) = {{1, 1}, {0, 1}};

RR_DEFINE_MAZE(OCEAN, 80) = {
// clang-format off
    {_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_},
    {_,_,_,c,c,c,c,c,_,_,c,c,c,c,c,c,c,_,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,_},
    {_,_,c,c,c,c,c,c,c,_,_,c,c,c,_,_,c,_,c,_,_,c,_,_,c,_,_,_,_,_,_,_,_,_,_,_,_,_,c,_},
    {_,c,c,c,c,c,c,c,c,c,_,_,c,_,_,c,c,_,c,c,_,_,_,c,c,_,c,c,c,c,c,_,c,c,c,_,c,_,c,_},
    {_,c,c,_,_,_,c,c,c,c,_,_,c,_,_,c,_,_,c,c,c,_,_,c,c,_,c,c,c,_,c,_,c,_,c,_,c,c,c,_},
    {_,c,_,_,c,_,_,c,c,c,_,_,c,c,_,c,_,_,c,c,c,c,_,c,c,_,c,c,c,_,c,c,c,_,c,c,c,_,_,_},
    {_,c,_,c,c,c,_,c,c,c,_,_,_,c,_,c,c,_,_,_,_,_,_,_,c,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_},
    {_,c,_,c,c,_,_,c,c,_,_,c,c,c,_,_,c,c,c,_,_,c,c,c,c,c,c,c,c,c,c,c,c,c,c,_,c,c,c,_},
    {_,c,_,c,c,_,c,c,_,_,c,c,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,c,c,c,_,c,_},
    {_,c,c,c,_,_,c,c,_,c,c,_,_,c,c,c,c,c,c,c,c,_,_,_,c,c,c,c,c,c,c,c,c,_,_,_,_,_,c,_},
    {_,c,c,_,_,c,c,c,_,c,_,_,c,c,c,c,c,_,_,_,c,c,c,c,c,_,_,_,_,_,_,_,c,c,c,_,_,_,c,_},
    {_,c,c,c,c,c,c,_,_,c,_,_,c,c,_,_,_,_,_,_,_,_,_,_,_,_,_,c,c,c,c,_,_,_,c,c,c,c,c,_},
    {_,c,c,c,c,c,_,_,c,c,_,_,c,c,c,c,c,c,_,_,_,c,c,c,c,c,c,c,c,c,c,c,c,_,_,_,_,c,_,_},
    {_,c,c,c,c,_,_,c,c,_,_,_,c,c,_,_,_,c,c,c,c,c,_,_,c,c,c,c,c,c,c,c,c,c,c,c,_,_,_,_},
    {_,c,c,c,_,_,c,c,_,_,_,_,_,_,_,_,_,_,_,_,_,c,c,_,_,_,_,c,c,_,_,c,c,c,c,c,c,_,_,_},
    {_,c,c,_,_,c,c,_,_,c,c,c,c,c,c,c,c,c,c,c,_,_,c,_,_,_,c,c,c,_,_,_,_,_,_,c,c,c,_,_},
    {_,c,_,_,c,c,c,_,c,c,_,_,_,_,_,c,c,c,c,c,c,_,c,c,_,c,c,c,c,c,c,c,c,c,_,_,c,c,c,_},
    {_,c,_,_,c,c,_,_,c,_,_,c,c,c,_,_,c,c,c,_,c,_,c,c,_,_,c,c,_,_,_,c,c,c,c,_,_,c,c,_},
    {_,c,_,_,c,c,_,c,c,_,c,c,c,c,c,_,_,_,_,_,c,_,c,c,c,_,_,_,_,c,_,_,_,_,c,c,_,_,c,_},
    {_,c,_,_,c,c,_,c,c,_,c,c,c,c,c,c,c,c,c,c,c,_,c,c,c,c,_,c,c,c,c,c,c,_,_,c,c,_,c,_},
    {_,c,c,_,c,c,_,c,c,_,c,c,c,c,c,_,_,_,_,_,_,_,_,_,c,c,c,c,c,c,c,c,c,c,_,c,c,_,c,_},
    {_,c,c,_,c,c,_,c,c,_,_,c,c,c,_,_,c,c,c,c,c,c,c,_,_,c,c,c,c,_,_,_,c,c,_,c,c,_,c,_},
    {_,c,c,_,c,c,_,c,c,c,_,_,_,_,_,c,c,c,c,c,c,c,c,c,_,_,c,_,_,_,_,c,c,c,_,c,_,_,c,_},
    {_,c,c,_,c,c,_,_,c,c,c,c,c,c,c,c,c,c,_,_,_,c,c,c,c,_,_,_,c,c,c,c,c,_,_,c,_,c,c,_},
    {_,c,c,_,c,c,c,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,c,c,c,c,c,c,c,c,c,_,_,c,c,_,c,c,_},
    {_,c,c,_,_,c,c,c,c,c,_,_,_,c,c,c,c,c,c,c,c,c,_,_,c,c,c,c,_,_,_,_,_,c,c,_,_,c,c,_},
    {_,c,c,_,_,_,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,c,_,_,c,c,_,_,c,c,c,c,c,c,_,c,c,c,_},
    {_,c,c,c,_,_,_,_,_,c,c,c,c,c,_,_,_,_,_,_,c,c,c,c,_,_,_,_,c,c,c,c,c,_,_,_,c,c,c,_},
    {_,c,_,c,c,_,_,_,_,_,_,_,_,_,_,_,c,c,_,_,_,c,c,c,_,c,c,c,c,c,_,_,_,_,_,_,_,c,c,_},
    {_,c,_,_,c,c,_,_,_,c,c,c,c,_,_,c,c,c,c,_,_,c,c,_,_,c,c,c,c,_,_,c,c,c,c,_,_,c,c,_},
    {_,c,_,_,_,c,c,_,_,c,c,c,c,c,c,c,c,c,c,_,_,c,c,_,c,c,c,_,_,_,c,c,c,c,c,c,_,c,c,_},
    {_,c,_,_,c,c,c,c,_,c,c,_,_,_,c,c,c,c,_,_,c,c,_,_,c,c,_,_,c,_,_,c,c,c,c,c,_,c,c,_},
    {_,c,_,c,c,c,c,c,_,c,c,c,_,_,_,c,_,_,_,c,c,_,_,c,c,_,_,c,c,_,_,_,c,c,c,_,_,c,c,_},
    {_,c,_,c,c,_,c,c,_,_,c,c,c,_,_,c,c,_,_,c,c,_,c,c,c,c,c,c,_,_,c,_,c,c,c,_,_,c,c,_},
    {_,c,_,c,_,_,_,c,c,_,_,c,c,c,_,c,c,_,c,c,c,c,c,c,c,c,_,_,_,c,c,c,c,c,_,_,_,_,c,_},
    {_,c,_,c,c,_,c,c,c,c,_,c,c,c,_,_,c,_,c,c,c,c,c,c,c,_,_,c,c,c,c,c,c,c,_,_,_,_,c,_},
    {_,c,_,c,c,c,c,c,c,c,_,_,c,c,c,_,c,_,_,c,c,c,_,_,_,_,c,c,c,c,_,_,c,c,c,_,_,c,c,_},
    {_,c,_,_,_,_,_,_,_,_,_,c,c,c,c,_,c,c,_,_,_,_,_,c,c,c,c,c,c,_,_,_,c,c,c,c,c,c,_,_},
    {_,c,c,c,c,c,c,c,c,c,c,c,c,c,_,_,c,c,c,c,c,c,c,c,c,c,c,_,_,_,_,_,_,c,c,c,c,_,_,_},
    {_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_,_}
};
// clang-format on

#define MAZE_ENTRY(MAZE, GRID_SIZE)                                            \
    (sizeof(RR_MAZE_##MAZE[0]) / sizeof(struct rr_maze_grid)), GRID_SIZE,      \
        &RR_MAZE_##MAZE[0][0]

struct rr_maze_declaration RR_MAZES[rr_biome_id_max] = {
    {MAZE_ENTRY(HELL_CREEK, 1024), 9, {
        {22, 24, 3, 3, 23, 25, 1},   // 0
        {34, 28, 3, 1, 35, 28, 20},  // 1
        {34, 25, 3, 2, 35, 26, 40},  // 2
        {18, 21, 3, 3, 19, 22, 60},  // 3
        {26, 18, 3, 3, 27, 19, 80},  // 4
        {9,  28, 4, 4, 11, 30, 80},  // 5
        {38, 13, 1, 3, 38, 14, 100}, // 6
        {1,  37, 2, 2, 1,  38, 100}, // 7
        {4,  24, 2, 2, 5,  25, 100}, // 8
    }},
    {MAZE_ENTRY(GARDEN, 1024), 1, {
        {3, 4, 1, 1, 3, 4, 1}  // #0
    }},
    {MAZE_ENTRY(BURROW, 512), 0},
    {MAZE_ENTRY(OCEAN, 1024), 3, {
        {11, 17, 3, 3, 12, 19, 1},  // 0
        {18, 3, 2, 2, 18, 3, 20},   // 1
        {5, 30, 2, 2, 5, 30, 40},   // 2
    }},
};

struct rr_maze_declaration RR_WAVE_MAZES[3] = {
    {MAZE_ENTRY(WAVE_HC, 1024), 1, {{0, 0, 5, 5, 2, 2, 1}}},
    {MAZE_ENTRY(WAVE_GA, 1024), 1, {{0, 0, 5, 5, 2, 2, 1}}},
    {MAZE_ENTRY(WAVE_OC, 1024), 1, {{0, 0, 5, 5, 2, 2, 1}}},
};

uint8_t RR_GLOBAL_BIOME = rr_biome_id_hell_creek;
#undef _
#undef c
#undef C
#undef u
#undef U
#undef r
#undef R
#undef e
#undef E
#undef l
#undef L
#undef m
#undef M
#undef x
#undef X
#undef a
#undef A
#undef t
#undef T
#undef n
#undef N
#undef h
#undef H
#undef g
#undef G
#undef s
#undef S
#undef v
#undef V
#undef i
#undef I
#undef o
#undef O
#undef b
#undef B
