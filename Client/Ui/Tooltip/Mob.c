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

#include <Client/Assets/RenderFunctions.h>
#include <Client/Game.h>
#include <Client/Renderer/Renderer.h>
#include <Client/Ui/Engine.h>

#include <Shared/StaticData.h>
#include <Shared/Utilities.h>

static void get_count(struct rr_ui_element *this, struct rr_game *game)
{
    struct rr_ui_dynamic_text_metadata *data = this->data;
    struct rr_ui_tooltip_metadata *tooltip_data = data->data;
    if (tooltip_data->count)
        sprintf(data->text, "x%u", tooltip_data->count);
    else
        data->text[0] = 0;
}

static void inventory_button_on_render(struct rr_ui_element *this,
                                       struct rr_game *game)
{
    struct rr_id_rarity_pair *data = this->data;
    struct rr_renderer *renderer = game->renderer;
    rr_renderer_scale(renderer, renderer->scale * this->width / 60);
    rr_renderer_draw_background(renderer, data->rarity, 1);
    rr_renderer_draw_petal_with_name(renderer, data->id, data->rarity);
}

static struct rr_ui_element *tooltip_petal_icon_init(uint8_t id, uint8_t rarity)
{
    struct rr_ui_element *this = rr_ui_element_init();
    struct rr_id_rarity_pair *data = malloc(sizeof *data);
    data->id = id;
    data->rarity = rarity;
    this->data = data;
    this->abs_width = this->abs_height = this->width = this->height = 40;
    this->on_render = inventory_button_on_render;
    return this;
}

// ---------------------------------------------------------------------------
// He thong drop rate MOI (Legendary..Eternal). PHAI KHOP TUYET DOI voi ham
// rr_roll_new_drop_rarity() trong Shared/Component/Mob.c (server). Neu 2 noi
// nay lech nhau, tooltip se hien sai % that su - chinh la loai bug da gap
// truoc do (Third Eye). Ly tuong nhat la chuyen bang nay thanh 1 bang dung
// chung ca client va server (vi du dat trong Shared/StaticData.c) thay vi
// duplicate nhu hien tai - de xuat rieng, chua lam trong file nay.
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// He thong drop rate MOI (Legendary..Supernova). PHAI KHOP TUYET DOI voi ham
// rr_roll_new_drop_rarity() trong Shared/Component/Mob.c (server). Neu 2 noi
// nay lech nhau, tooltip se hien sai % that su - chinh la loai bug da gap
// truoc do (Third Eye). Ly tuong nhat la chuyen bang nay thanh 1 bang dung
// chung ca client va server (vi du dat trong Shared/StaticData.c) thay vi
// duplicate nhu hien tai - de xuat rieng, chua lam trong file nay.
// ---------------------------------------------------------------------------
#define RR_NEW_DROP_MAX_FIXED_TIERS_PREVIEW 3

struct rr_new_drop_tier_preview
{
    uint8_t tier;
    float min_pct;
    float max_pct;
    uint32_t quantity;
};

struct rr_new_drop_rule_preview
{
    struct rr_new_drop_tier_preview fixed[RR_NEW_DROP_MAX_FIXED_TIERS_PREVIEW];
    uint8_t fixed_count;
    uint8_t remainder_tier;
    uint32_t remainder_quantity;
};

// Index 0 = mob rarity Legendary(4), ... , index 7 = mob rarity Supernova(11)
// GIA TRI PHAI GIONG HET RR_NEW_DROP_RULES trong Shared/Component/Mob.c
static struct rr_new_drop_rule_preview const RR_NEW_DROP_RULES_PREVIEW[8] = {
    {{{rr_rarity_id_legendary, 0.01f, 0.10f, 1},
      {rr_rarity_id_epic, 0.60f, 0.70f, 1},
      {0, 0, 0, 0}},
     2, rr_rarity_id_rare, 1},
    {{{rr_rarity_id_legendary, 0.60f, 0.90f, 1},
      {rr_rarity_id_mythic, 0.003f, 0.01f, 1},
      {0, 0, 0, 0}},
     2, rr_rarity_id_epic, 1},
    {{{rr_rarity_id_legendary, 0.20f, 0.40f, 1},
      {rr_rarity_id_exotic, 0.003f, 0.01f, 1},
      {0, 0, 0, 0}},
     2, rr_rarity_id_mythic, 1},
    {{{rr_rarity_id_legendary, 0.10f, 0.30f, 1},
      {rr_rarity_id_exotic, 0.22f, 0.65f, 1},
      {0, 0, 0, 0}},
     2, rr_rarity_id_mythic, 1},
    {{{rr_rarity_id_mythic, 0.10f, 0.20f, 5},
      {rr_rarity_id_ancient, 0.001f, 0.01f, 1},
      {0, 0, 0, 0}},
     2, rr_rarity_id_exotic, 2},
    {{{rr_rarity_id_unique, 0.0001f, 0.005f, 1},
      {rr_rarity_id_eternal, 0.01f, 0.10f, 1},
      {rr_rarity_id_ancient, 0.20f, 0.30f, 1}},
     3, rr_rarity_id_exotic, 10},
    {{{rr_rarity_id_unique, 0.03f, 0.09f, 1},
      {rr_rarity_id_eternal, 0.20f, 0.30f, 1},
      {0, 0, 0, 0}},
     2, rr_rarity_id_ancient, 2},
    {{{rr_rarity_id_unique, 0.20f, 0.30f, 5},
      {rr_rarity_id_eternal, 0.10f, 0.20f, 8},
      {0, 0, 0, 0}},
     2, rr_rarity_id_ancient, 12},
};

struct rr_ui_element *rr_ui_mob_tooltip_init(uint8_t id, uint8_t rarity)
{
    char *hp = malloc((sizeof *hp) * 16);
    rr_sprintf(hp,
               RR_MOB_DATA[id].health * RR_MOB_RARITY_SCALING[rarity].health);
    char *dmg = malloc((sizeof *dmg) * 16);
    rr_sprintf(dmg,
               RR_MOB_DATA[id].damage * RR_MOB_RARITY_SCALING[rarity].damage);

    struct rr_ui_tooltip_metadata *tooltip_data = malloc(sizeof *tooltip_data);
    tooltip_data->id = id;
    tooltip_data->rarity = rarity;
    struct rr_ui_element *count = rr_ui_dynamic_text_init(16, 0xffffffff,
                                                          get_count);
    struct rr_ui_dynamic_text_metadata *d_data = count->data;
    d_data->data = tooltip_data;
    struct rr_ui_element *this = rr_ui_set_background(
        rr_ui_v_container_init(
            rr_ui_tooltip_container_init(), 10, 5,
            rr_ui_set_justify(
                rr_ui_h_container_init(rr_ui_container_init(), 0, 10,
                    rr_ui_text_init(RR_MOB_NAMES[id], 24, 0xffffffff),
                    count,
                    NULL
                ),
            -1, -1),
            rr_ui_set_justify(rr_ui_text_init(RR_RARITY_NAMES[rarity], 16,
                                              RR_RARITY_COLORS[rarity]),
                              -1, -1),
            rr_ui_static_space_init(10),
            rr_ui_set_justify(rr_ui_h_container_init(
                                  rr_ui_container_init(), 0, 0,
                                  rr_ui_text_init("Health: ", 12, 0xff44ff44),
                                  rr_ui_text_init(hp, 12, 0xffffffff), NULL),
                              -1, 0),
            rr_ui_set_justify(rr_ui_h_container_init(
                                  rr_ui_container_init(), 0, 0,
                                  rr_ui_text_init("Damage: ", 12, 0xffff4444),
                                  rr_ui_text_init(dmg, 12, 0xffffffff), NULL),
                              -1, 0),
            NULL),
        0x80000000);
    struct rr_ui_container_metadata *data = this->data;
    data->data = tooltip_data;

    if (id == rr_mob_id_pteranodon)
    {
        char *extra = malloc((sizeof *extra) * 8);
        rr_sprintf(extra, 5 * RR_MOB_RARITY_SCALING[rarity].health);
        rr_ui_container_add_element(
            this, rr_ui_set_justify(
                      rr_ui_h_container_init(
                          rr_ui_container_init(), 0, 0,
                          rr_ui_text_init("Shell health: ", 12, 0xff44ff44),
                          rr_ui_text_init(extra, 12, 0xffffffff), NULL),
                      -1, 0));
        extra = malloc((sizeof *extra) * 8);
        rr_sprintf(extra, 10 * RR_MOB_RARITY_SCALING[rarity].damage);
        rr_ui_container_add_element(
            this, rr_ui_set_justify(
                      rr_ui_h_container_init(
                          rr_ui_container_init(), 0, 0,
                          rr_ui_text_init("Shell damage: ", 12, 0xffff4444),
                          rr_ui_text_init(extra, 12, 0xffffffff), NULL),
                      -1, 0));
    }
    else if (id == rr_mob_id_edmontosaurus)
    {
        char *extra = malloc((sizeof *extra) * 8);
        rr_sprintf(extra, 10 * RR_MOB_RARITY_SCALING[rarity].damage);
        rr_ui_container_add_element(
            this, rr_ui_set_justify(
                      rr_ui_h_container_init(
                          rr_ui_container_init(), 0, 0,
                          rr_ui_text_init("Damage reduction: ", 12, 0xff666666),
                          rr_ui_text_init(extra, 12, 0xffffffff), NULL),
                      -1, 0));
    }
    rr_ui_container_add_element(this, rr_ui_static_space_init(10));
    for (uint8_t i = 0; i < 4; ++i)
    {
        if (RR_MOB_DATA[id].loot[i].id == 0)
            break;
        uint8_t p_id = RR_MOB_DATA[id].loot[i].id;
        float seed = RR_MOB_DATA[id].loot[i].seed;
        uint8_t mob_r = rarity;
        uint8_t min_rar = RR_PETAL_DATA[p_id].min_rarity;
        struct rr_ui_element *temp =
            rr_ui_h_container_init(rr_ui_container_init(), 0, 10, NULL);

        double merged[rr_rarity_id_max] = {0};
        uint32_t merged_qty[rr_rarity_id_max]; // quantity item neu roll trung rarity nay (mac dinh 1)
        for (uint8_t r = 0; r < rr_rarity_id_max; ++r)
            merged_qty[r] = 1;

        if (mob_r >= rr_rarity_id_legendary && mob_r <= rr_rarity_id_supernova)
        {
            // He thong MOI: 2-3 tier co dinh (noi suy theo seed, kep tran tai
            // seed=1.0) + 1 tier nhan phan con lai, moi tier co quantity
            // rieng. THAY THE hoan toan 3 nhanh dac biet cu (mythic/exotic/
            // ancient) va viec dung cong thuc "general" cho legendary/
            // eternal/unique/celestial/supernova.
            uint8_t idx = mob_r - rr_rarity_id_legendary;
            struct rr_new_drop_rule_preview const *rule =
                &RR_NEW_DROP_RULES_PREVIEW[idx];
            float pos = seed > 1.0f ? 1.0f : seed;
            float pcts[RR_NEW_DROP_MAX_FIXED_TIERS_PREVIEW];
            float used = 0.0f;
            for (uint8_t k = 0; k < rule->fixed_count; ++k)
            {
                float pct = rule->fixed[k].min_pct +
                            pos * (rule->fixed[k].max_pct - rule->fixed[k].min_pct);
                if (used + pct > 1.0f)
                    pct = 1.0f - used;
                if (pct < 0.0f)
                    pct = 0.0f;
                pcts[k] = pct;
                used += pct;
                merged[rule->fixed[k].tier] += pct;
                merged_qty[rule->fixed[k].tier] = rule->fixed[k].quantity;
            }
            merged[rule->remainder_tier] += 1.0 - used;
            merged_qty[rule->remainder_tier] = rule->remainder_quantity;
        }
        else
        {
            uint8_t cap = mob_r >= rr_rarity_id_ancient ? mob_r - 1 : mob_r;
            uint8_t min_drop = mob_r < 3 ? 0 : mob_r - 2;
            double coeff = RR_MOB_LOOT_RARITY_COEFFICIENTS[mob_r];
            if (mob_r >= rr_rarity_id_eternal)
                coeff *= 0.15;
            double prev = 0;
            double threshold_0 = 0;

            for (uint8_t d = 0; d <= cap + 1; ++d)
            {
                double end;
                if (d == cap + 1)
                    end = 1;
                else
                    end = RR_DROP_RARITY_COEFFICIENTS[d];
                double curr = pow(1 - (1 - end) * seed, coeff);
                if (d == 0)
                    threshold_0 = curr;
                else
                    merged[d - 1] = curr - prev;
                prev = curr;
            }
            merged[0] += threshold_0;

            for (uint8_t r = 0; r < min_drop; ++r)
            {
                if (r < min_rar)
                    continue;
                merged[min_drop] += merged[r];
                merged[r] = 0;
            }
        }

        // FIX: truoc day cac rarity duoi min_rar bi merged[r]=0 va BIEN MAT
        // hoan toan (tong % hien thi < 100%, khong giai thich duoc phan
        // thieu la gi - day la nguon goc lech giua UI va hanh vi server that
        // su). Gio: cong don phan bi loai thanh "miss" va hien thi ro rang.
        double miss = 0;
        for (uint8_t r = 0; r < min_rar; ++r)
        {
            miss += merged[r];
            merged[r] = 0;
        }

        for (uint8_t r = 0; r < rr_rarity_id_max; ++r)
        {
            if (merged[r] < 0.00001)
                continue;
            char *d = malloc(24);
            float pct = (float)(merged[r] * 100);
            char pct_str[16];
            if (pct > 1)
                sprintf(pct_str, "%.1f%%", pct);
            else if (pct > 0.1)
                sprintf(pct_str, "%.2f%%", pct);
            else
                sprintf(pct_str, "%.3f%%", pct);
            if (merged_qty[r] > 1)
                sprintf(d, "%s x%u", pct_str, merged_qty[r]);
            else
                sprintf(d, "%s", pct_str);
            rr_ui_container_add_element(
                temp, rr_ui_v_container_init(
                          rr_ui_container_init(), 0, 5,
                          tooltip_petal_icon_init(p_id, r),
                          rr_ui_text_init(d, 11, 0xffffffff), NULL));
        }
        if (miss > 0.00001)
        {
            char *d = malloc(24);
            float pct = (float)(miss * 100);
            if (pct > 1)
                sprintf(d, "Miss %.1f%%", pct);
            else if (pct > 0.1)
                sprintf(d, "Miss %.2f%%", pct);
            else
                sprintf(d, "Miss %.3f%%", pct);
            rr_ui_container_add_element(
                temp, rr_ui_set_justify(
                          rr_ui_text_init(d, 11, 0xff888888), -1, -1));
        }
        rr_ui_h_container_set(temp);
        temp->width = temp->abs_width;
        temp->height = temp->abs_height;
        rr_ui_container_add_element(this, rr_ui_set_justify(temp, -1, -1));
    }
    rr_ui_set_justify(this, -1, -1);
    rr_ui_v_container_set(this);
    return this;
}