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

#include <Client/Assets/RenderFunctions.h>

#include <math.h>

#include <Client/Renderer/Renderer.h>
#include <Shared/StaticData.h>

struct rr_renderer background_cache;

static uint32_t const RR_GALAXIUM_COLORS[3] = {
    0xffF57F95, 0xffF57F95, 0xffF57F95,
};

static uint32_t const RR_CELESTIAL_COLORS[3] = {
    0xffc86b98, 0xfff09f9c, 0xffffc1a0,
};

static uint32_t const RR_VOID_COLORS[3] = {
    0xff000008, 0xff1a1a3a, 0xff5050a0,
};

static uint32_t const RR_SINGULARITY_COLORS[3] = {
    0xff400040, 0xffc020c0, 0xffff80ff,
};

static uint32_t const RR_SUPERNOVA_COLORS[3] = {
    0xff0b0e25, 0xff5080fb, 0xffe0ebfa,
};

static float const RR_MESH_ANCHOR_POS[3][2] = {
    {0.15f, 0.85f},
    {0.80f, 0.50f},
    {0.30f, 0.15f},
};

static uint32_t const RR_PRISM_COLORS[6] = {
    0xffff5c5c, 0xffffa05c, 0xfffff45c,
    0xff5cff8a, 0xff5c8aff, 0xffb05cff,
};

static float const RR_PRISM_POS[6][2] = {
    {0.500f, 0.150f}, {0.803f, 0.325f}, {0.803f, 0.675f},
    {0.500f, 0.850f}, {0.197f, 0.675f}, {0.197f, 0.325f},
};

static uint32_t rr_mix_mesh_color_n(float u, float v, uint32_t const *anchors,
                                    float const (*pos)[2], int count)
{
    float weights[8];
    float total = 0.0f;
    for (int i = 0; i < count; ++i)
    {
        float dx = u - pos[i][0];
        float dy = v - pos[i][1];
        float dist2 = dx * dx + dy * dy + 0.01f;
        weights[i] = 1.0f / dist2;
        total += weights[i];
    }
    float r = 0.0f, g = 0.0f, b = 0.0f;
    for (int i = 0; i < count; ++i)
    {
        float w = weights[i] / total;
        r += w * ((anchors[i] >> 16) & 0xff);
        g += w * ((anchors[i] >> 8) & 0xff);
        b += w * (anchors[i] & 0xff);
    }
    return 0xff000000u | ((uint32_t)(r + 0.5f) << 16) |
           ((uint32_t)(g + 0.5f) << 8) | (uint32_t)(b + 0.5f);
}

void rr_renderer_draw_background(struct rr_renderer *renderer, uint8_t rarity,
                                 uint8_t flags)
{
    if (flags & 1)
    {
        rr_renderer_draw_clipped_image(renderer, &background_cache,
                                       34 + 68 * rarity, 34, 68, 68, 0, 0);
        if (rarity >= rr_rarity_id_max)
            return;
        rr_renderer_begin_path(renderer);
        rr_renderer_round_rect(renderer, -27.0f, -27.0f, 54.0f, 54.0f, 3.0f);
        rr_renderer_clip(renderer);
    }
    else
    {
        if (rarity == rr_rarity_id_max + 2)
        {
            rr_renderer_set_fill(renderer, 0xff777777);
            renderer->state.filter.amount = 0.2f;
            rr_renderer_set_stroke(renderer, 0xff777777);
            rr_renderer_set_line_width(renderer, 6.0f);
            rr_renderer_begin_path(renderer);
            rr_renderer_round_rect(renderer, -30.0f, -30.0f, 60.0f, 60.0f,
                                   6.0f);
            rr_renderer_fill(renderer);
            rr_renderer_stroke(renderer);
            renderer->state.filter.amount = 0.0f;
            return;
        }
        else if (rarity == rr_rarity_id_max + 1)
        {
            rr_renderer_set_fill(renderer, 0xffcccccc);
            renderer->state.filter.amount = 0.2f;
            rr_renderer_set_stroke(renderer, 0xffcccccc);
            rr_renderer_set_line_width(renderer, 6.0f);
            rr_renderer_begin_path(renderer);
            rr_renderer_round_rect(renderer, -30.0f, -30.0f, 60.0f, 60.0f,
                                   6.0f);
            rr_renderer_fill(renderer);
            rr_renderer_stroke(renderer);
            renderer->state.filter.amount = 0.0f;
            return;
        }
        else if (rarity == rr_rarity_id_max)
        {
            rr_renderer_set_fill(renderer, 0x40ffffff);
            rr_renderer_begin_path(renderer);
            rr_renderer_round_rect(renderer, -32.0f, -32.0f, 64.0f, 64.0f,
                                   6.0f);
            rr_renderer_fill(renderer);
            return;
        }
        if (rarity >= rr_rarity_id_galaxium)
        {
            uint32_t idx = rarity - rr_rarity_id_galaxium;
            if (idx == 5)
            {
                rr_renderer_begin_path(renderer);
                rr_renderer_round_rect(renderer, -33.0f, -33.0f, 66.0f, 66.0f, 6.0f);
                rr_renderer_clip(renderer);
                {
                    int const g = 18;
                    float const c = 66.0f / g;
                    for (int gy = 0; gy < g; ++gy)
                        for (int gx = 0; gx < g; ++gx) {
                            float u = (gx + 0.5f) / g;
                            float v = (gy + 0.5f) / g;
                            rr_renderer_set_fill(renderer, rr_mix_mesh_color_n(u, v, RR_PRISM_COLORS, RR_PRISM_POS, 6));
                            rr_renderer_fill_rect(renderer, -33.0f + gx * c, -33.0f + gy * c, c + 0.5f, c + 0.5f);
                        }
                }
                /* border dùng màu cầu vồng (PRISM) */
                rr_renderer_begin_path(renderer);
                rr_renderer_round_rect(renderer, -27.0f, -27.0f, 54.0f, 54.0f, 3.0f);
                rr_renderer_clip(renderer);
                {
                    int const grid = 14;
                    float const cell = 54.0f / grid;
                    for (int gy = 0; gy < grid; ++gy)
                        for (int gx = 0; gx < grid; ++gx) {
                            float u = (gx + 0.5f) / grid;
                            float v = (gy + 0.5f) / grid;
                            rr_renderer_set_fill(renderer, rr_mix_mesh_color_n(u, v, RR_PRISM_COLORS, RR_PRISM_POS, 6));
                            rr_renderer_fill_rect(renderer, -27.0f + gx * cell, -27.0f + gy * cell, cell + 0.5f, cell + 0.5f);
                        }
                }
                return;
            }
            renderer->state.filter.amount = 0.1f;
            rr_renderer_set_fill(renderer, RR_RARITY_COLORS[rarity]);
            rr_renderer_begin_path(renderer);
            rr_renderer_round_rect(renderer, -33.0f, -33.0f, 66.0f, 66.0f, 6.0f);
            rr_renderer_fill(renderer);
            renderer->state.filter.amount = 0.0f;
            rr_renderer_begin_path(renderer);
            rr_renderer_round_rect(renderer, -27.0f, -27.0f, 54.0f, 54.0f, 3.0f);
            rr_renderer_clip(renderer);
            uint32_t const *mesh_anchors;
            float const (*mesh_pos)[2];
            int mesh_count;
            if (idx == 0)
            {
                mesh_anchors = RR_GALAXIUM_COLORS;
                mesh_pos = RR_MESH_ANCHOR_POS;
                mesh_count = 3;
            }
            else if (idx == 1)
            {
                mesh_anchors = RR_CELESTIAL_COLORS;
                mesh_pos = RR_MESH_ANCHOR_POS;
                mesh_count = 3;
            }
            else if (idx == 2)
            {
                mesh_anchors = RR_VOID_COLORS;
                mesh_pos = RR_MESH_ANCHOR_POS;
                mesh_count = 3;
            }
            else if (idx == 3)
            {
                mesh_anchors = RR_SINGULARITY_COLORS;
                mesh_pos = RR_MESH_ANCHOR_POS;
                mesh_count = 3;
            }
            else
            {
                mesh_anchors = RR_SUPERNOVA_COLORS;
                mesh_pos = RR_MESH_ANCHOR_POS;
                mesh_count = 3;
            }
            int const grid = 14;
            float const cell = 54.0f / grid;
            for (int gy = 0; gy < grid; ++gy)
            {
                for (int gx = 0; gx < grid; ++gx)
                {
                    float u = (gx + 0.5f) / grid;
                    float v = (gy + 0.5f) / grid;
                    rr_renderer_set_fill(renderer, rr_mix_mesh_color_n(u, v, mesh_anchors, mesh_pos, mesh_count));
                    rr_renderer_fill_rect(renderer, -27.0f + gx * cell, -27.0f + gy * cell,
                                          cell + 0.5f, cell + 0.5f);
                }
            }
            return;
        }
        renderer->state.filter.amount = 0.2f;
        rr_renderer_set_fill(renderer, RR_RARITY_COLORS[rarity]);
        rr_renderer_set_line_width(renderer, 6.0f);
        rr_renderer_begin_path(renderer);
        rr_renderer_round_rect(renderer, -33.0f, -33.0f, 66.0f, 66.0f, 6.0f);
        rr_renderer_fill(renderer);
        renderer->state.filter.amount = 0.0f;
        rr_renderer_set_fill(renderer, RR_RARITY_COLORS[rarity]);
        rr_renderer_begin_path(renderer);
        rr_renderer_round_rect(renderer, -27.0f, -27.0f, 54.0f, 54.0f, 3.0f);
        rr_renderer_fill(renderer);
        rr_renderer_clip(renderer);
    }
}

static void rr_renderer_background_cache_draw()
{
    rr_renderer_set_transform(&background_cache, 1, 0, 0, 0, 1, 0);
    rr_renderer_translate(&background_cache, 34, 34);
    struct rr_renderer_context_state state;
    for (uint32_t i = 0; i <= rr_rarity_id_max + 2; ++i)
    {
        rr_renderer_context_state_init(&background_cache, &state);
        rr_renderer_draw_background(&background_cache, i, 0);
        rr_renderer_context_state_free(&background_cache, &state);
        rr_renderer_translate(&background_cache, 68, 0);
    }
}

static void rr_renderer_background_cache_redraw(void *captures)
{
    rr_renderer_background_cache_draw();
}

void rr_renderer_background_cache_init()
{
    rr_renderer_init(&background_cache);
    rr_renderer_set_dimensions(&background_cache, 68 * (rr_rarity_id_max + 3),
                               68);
    background_cache.on_context_restore = rr_renderer_background_cache_redraw;
    rr_renderer_background_cache_draw();
}
