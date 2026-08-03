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

#include <Client/Game.h>
#include <Client/InputData.h>
#include <Client/Renderer/Renderer.h>

#include <Shared/Utilities.h>
#include <Shared/Bitset.h>

struct scroll_container_metadata
{
    float y;
    float lerp_y;
    float x;
    float lerp_x;
    uint8_t scroll_focus;
    uint8_t scroll_focus_x;
};

static void scroll_container_poll_events(struct rr_ui_element *this,
                                         struct rr_game *game)
{
    if (this->completely_hidden)
        return;
    rr_ui_element_check_if_focused(this, game);
    if (game->focused != this)
        return;
    struct scroll_container_metadata *data = this->data;
    this->elements.start[0]->poll_events(this->elements.start[0], game);
}

static void scroll_container_on_render(struct rr_ui_element *this,
                                       struct rr_game *game)
{
    struct scroll_container_metadata *data = this->data;
    float child_w = this->elements.start[0]->abs_width;
    float child_h = this->elements.start[0]->abs_height;
    uint8_t shift = rr_bitset_get_bit(game->input_data->keys_pressed, 16);

    if (rr_ui_mouse_over(this, game))
    {
        if (shift && child_w > this->abs_width)
        {
            game->block_fov_adjustment = 1;
            data->x += game->input_data->scroll_delta * 1.2;
        }
        else if (child_h > this->abs_height)
        {
            game->block_fov_adjustment = 1;
            data->y += game->input_data->scroll_delta * 1.2;
        }
        else if (child_w > this->abs_width)
        {
            game->block_fov_adjustment = 1;
            data->x += game->input_data->scroll_delta * 1.2;
        }
    }

    if (data->x > child_w - this->abs_width)
        data->x = child_w - this->abs_width;
    if (data->x < 0)
        data->x = 0;
    if (data->y > child_h - this->abs_height)
        data->y = child_h - this->abs_height;
    if (data->y < 0)
        data->y = 0;
    data->lerp_x = rr_lerp(data->lerp_x, data->x, 12 * game->lerp_delta);
    data->lerp_y = rr_lerp(data->lerp_y, data->y, 12 * game->lerp_delta);

    struct rr_renderer *renderer = game->renderer;
    rr_renderer_set_stroke(renderer, 0x80000000);
    rr_renderer_set_line_width(renderer, 5);
    rr_renderer_set_line_cap(renderer, 1);

    if (child_h > this->abs_height)
    {
        struct rr_renderer_context_state state;
        rr_renderer_context_state_init(renderer, &state);
        float height = this->abs_height * this->abs_height / child_h;
        float y = data->lerp_y * (this->abs_height - height) /
                  (child_h - this->abs_height);
        rr_renderer_translate(renderer,
                              renderer->scale * (this->abs_width / 2 - 5),
                              renderer->scale * (y - this->abs_height / 2));
        rr_renderer_scale(renderer, renderer->scale);
        rr_renderer_begin_path(renderer);
        rr_renderer_move_to(renderer, 0, 0);
        rr_renderer_line_to(renderer, 0, height);
        rr_renderer_stroke(renderer);
        float sx = renderer->state.transform_matrix[2];
        float sy = renderer->state.transform_matrix[5];
        if (fabsf(sx - game->input_data->mouse_x) < 7.5 &&
            game->input_data->mouse_y > sy &&
            game->input_data->mouse_y < sy + height * renderer->scale)
        {
            if (game->input_data->mouse_buttons & 1)
                data->scroll_focus = 1;
            game->cursor = rr_game_cursor_pointer;
        }
        if (data->scroll_focus &&
            game->input_data->mouse_buttons_up_this_tick & 1)
        {
            data->scroll_focus = 0;
            game->block_ui_input = 1;
        }
        if (data->scroll_focus)
        {
            data->y +=
                (game->input_data->mouse_y - game->input_data->prev_mouse_y) /
                (this->abs_height - height) * (child_h - this->abs_height);
            if (data->y > child_h - this->abs_height)
                data->y = child_h - this->abs_height;
            if (data->y < 0)
                data->y = 0;
        }
        rr_renderer_context_state_free(renderer, &state);
    }

    if (child_w > this->abs_width)
    {
        struct rr_renderer_context_state state;
        rr_renderer_context_state_init(renderer, &state);
        float width = this->abs_width * this->abs_width / child_w;
        float x = data->lerp_x * (this->abs_width - width) /
                  (child_w - this->abs_width);
        rr_renderer_translate(renderer,
                              renderer->scale * (x - this->abs_width / 2),
                              renderer->scale * (this->abs_height / 2 - 5));
        rr_renderer_scale(renderer, renderer->scale);
        rr_renderer_begin_path(renderer);
        rr_renderer_move_to(renderer, 0, 0);
        rr_renderer_line_to(renderer, width, 0);
        rr_renderer_stroke(renderer);
        float sx = renderer->state.transform_matrix[2] + width * renderer->scale;
        float sy = renderer->state.transform_matrix[5];
        if (game->input_data->mouse_x > renderer->state.transform_matrix[2] &&
            game->input_data->mouse_x < sx &&
            fabsf(sy - game->input_data->mouse_y) < 7.5)
        {
            if (game->input_data->mouse_buttons & 1)
                data->scroll_focus_x = 1;
            game->cursor = rr_game_cursor_pointer;
        }
        if (data->scroll_focus_x &&
            game->input_data->mouse_buttons_up_this_tick & 1)
        {
            data->scroll_focus_x = 0;
            game->block_ui_input = 1;
        }
        if (data->scroll_focus_x)
        {
            data->x +=
                (game->input_data->mouse_x - game->input_data->prev_mouse_x) /
                (this->abs_width - width) * (child_w - this->abs_width);
            if (data->x > child_w - this->abs_width)
                data->x = child_w - this->abs_width;
            if (data->x < 0)
                data->x = 0;
        }
        rr_renderer_context_state_free(renderer, &state);
    }

    rr_renderer_begin_path(renderer);
    rr_renderer_rect(renderer, renderer->scale * (-this->abs_width / 2),
                     renderer->scale * (-this->abs_height / 2),
                     renderer->scale * (this->abs_width),
                     renderer->scale * (this->abs_height));
    rr_renderer_clip(renderer);
    rr_renderer_translate(renderer, -data->lerp_x * renderer->scale,
                          -data->lerp_y * renderer->scale);
    rr_ui_render_element(this->elements.start[0], game);
}

struct rr_ui_element *rr_ui_scroll_container_init(struct rr_ui_element *c,
                                                  float static_h)
{
    struct rr_ui_element *this = rr_ui_element_init();
    struct scroll_container_metadata *data = malloc(sizeof *data);
    rr_ui_container_add_element(this, c);
    data->y = data->lerp_y = 0;
    data->x = data->lerp_x = 0;
    data->scroll_focus = 0;
    data->scroll_focus_x = 0;
    c->h_justify = -1;
    c->v_justify = -1;
    this->data = data;
    this->abs_height = this->height = static_h;
    this->abs_width = this->width = c->width + 10;
    this->on_render = scroll_container_on_render;
    this->poll_events = scroll_container_poll_events;
    this->resizeable = rr_ui_scroll_container;
    return this;
}

void rr_ui_scroll_container_scroll_to_bottom(struct rr_ui_element *this)
{
    struct scroll_container_metadata *data = this->data;
    float child_h = this->elements.start[0]->abs_height;
    data->y = child_h - this->abs_height;
    if (data->y < 0)
        data->y = 0;
    data->lerp_y = data->y;
}

void rr_ui_scroll_container_scroll(struct rr_ui_element *this, float delta)
{
    struct scroll_container_metadata *data = this->data;
    float child_h = this->elements.start[0]->abs_height;
    if (child_h <= this->abs_height)
        return;
    data->y += delta;
    if (data->y > child_h - this->abs_height)
        data->y = child_h - this->abs_height;
    if (data->y < 0)
        data->y = 0;
}
