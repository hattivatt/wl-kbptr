// SPDX-License-Identifier: GPL-3.0-only

#include "config.h"
#include "mode.h"
#include "state.h"
#include "utils.h"
#include "utils_cairo.h"

#include <stdlib.h>
#include <xkbcommon/xkbcommon-keysyms.h>

struct action_mode_state {
    struct rect area;
};

struct action {
    xkb_keysym_t keysym;
    char        *key;
    char        *name;
    enum click   click;
};

static const struct action actions[] = {
    {XKB_KEY_l, "l", "Left click", CLICK_LEFT_BTN},
    {XKB_KEY_r, "r", "Right click", CLICK_RIGHT_BTN},
    {XKB_KEY_m, "m", "Middle click", CLICK_MIDDLE_BTN},
    {XKB_KEY_d, "d", "Double click", CLICK_DOUBLE},
    {XKB_KEY_n, "n", "Move only", CLICK_NONE},
};

#define NUM_ACTIONS (sizeof(actions) / sizeof(actions[0]))

static void *action_mode_enter(struct state *state, struct rect area) {
    if (state->drag) {
        enter_next_mode(state, area);
        return NULL;
    }

    struct action_mode_state *ms = malloc(sizeof(*ms));
    ms->area                     = area;
    return ms;
}

static void action_mode_reenter(struct state *state, void *mode_state) {
    if (mode_state == NULL) {
        reenter_prev_mode(state);
    }
}

static void select_action(
    struct state *state, struct action_mode_state *ms, enum click click
) {
    state->click = click;
    enter_next_mode(state, ms->area);
}

static bool action_mode_key(
    struct state *state, void *mode_state, xkb_keysym_t keysym, char *text
) {
    struct action_mode_state *ms = mode_state;

    switch (keysym) {
    case XKB_KEY_BackSpace:
        return reenter_prev_mode(state);

    case XKB_KEY_Escape:
        state->running = false;
        return false;

    case XKB_KEY_Return:
    case XKB_KEY_KP_Enter:
    case XKB_KEY_space:
        select_action(state, ms, CLICK_LEFT_BTN);
        return true;
    }

    xkb_keysym_t lower = xkb_keysym_to_lower(keysym);
    for (size_t i = 0; i < NUM_ACTIONS; i++) {
        if (actions[i].keysym == lower) {
            select_action(state, ms, actions[i].click);
            return true;
        }
    }

    return false;
}

static double clamp_d(double value, double low, double high) {
    if (value > high) {
        value = high;
    }
    return value < low ? low : value;
}

static void
action_mode_render(struct state *state, void *mode_state, cairo_t *cairo) {
    struct action_mode_state  *ms     = mode_state;
    struct mode_action_config *config = &state->config.mode_action;
    struct rect                a      = ms->area;

    cairo_set_operator(cairo, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_u32(cairo, config->unselectable_bg_color);
    cairo_paint(cairo);

    cairo_set_source_rgba(cairo, 0, 0, 0, 0);
    cairo_rectangle(cairo, a.x, a.y, a.w, a.h);
    cairo_fill(cairo);

    cairo_set_operator(cairo, CAIRO_OPERATOR_OVER);
    cairo_set_line_width(cairo, 2);
    cairo_set_source_u32(cairo, config->area_border_color);
    cairo_rectangle(cairo, a.x + 1, a.y + 1, a.w - 2, a.h - 2);
    cairo_stroke(cairo);

    cairo_select_font_face(
        cairo, config->label_font_family, CAIRO_FONT_SLANT_NORMAL,
        CAIRO_FONT_WEIGHT_NORMAL
    );
    cairo_set_font_size(cairo, config->label_font_size);

    cairo_font_extents_t font_extents;
    cairo_font_extents(cairo, &font_extents);

    double key_width  = 0;
    double name_width = 0;
    for (size_t i = 0; i < NUM_ACTIONS; i++) {
        cairo_text_extents_t te;
        cairo_text_extents(cairo, actions[i].key, &te);
        key_width = te.x_advance > key_width ? te.x_advance : key_width;
        cairo_text_extents(cairo, actions[i].name, &te);
        name_width = te.x_advance > name_width ? te.x_advance : name_width;
    }

    const double padding     = config->label_font_size * 0.6;
    const double gap         = config->label_font_size * 0.8;
    const double line_height = font_extents.height;
    const double menu_w      = padding * 2 + key_width + gap + name_width;
    const double menu_h      = padding * 2 + line_height * NUM_ACTIONS;
    const double margin      = 4;

    double menu_x = a.x;
    double menu_y = a.y + a.h + margin;
    if (menu_y + menu_h > state->surface_height) {
        menu_y = a.y - margin - menu_h;
    }
    menu_x = clamp_d(menu_x, 0, state->surface_width - menu_w);
    menu_y = clamp_d(menu_y, 0, state->surface_height - menu_h);

    cairo_set_source_u32(cairo, config->menu_bg_color);
    cairo_rectangle(cairo, menu_x, menu_y, menu_w, menu_h);
    cairo_fill(cairo);

    for (size_t i = 0; i < NUM_ACTIONS; i++) {
        double baseline =
            menu_y + padding + line_height * i + font_extents.ascent;

        cairo_set_source_u32(cairo, config->key_color);
        cairo_move_to(cairo, menu_x + padding, baseline);
        cairo_show_text(cairo, actions[i].key);

        cairo_set_source_u32(cairo, config->label_color);
        cairo_move_to(cairo, menu_x + padding + key_width + gap, baseline);
        cairo_show_text(cairo, actions[i].name);
    }
}

static void action_mode_free(void *mode_state) {
    free(mode_state);
}

static void action_mode_restart(struct state *state, void *mode_state) {}

struct mode_interface action_mode_interface = {
    .name    = "action",
    .enter   = action_mode_enter,
    .reenter = action_mode_reenter,
    .key     = action_mode_key,
    .render  = action_mode_render,
    .free    = action_mode_free,
    .restart = action_mode_restart,
};
