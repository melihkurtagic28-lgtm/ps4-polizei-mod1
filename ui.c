/* ==========================================================================
 *  ui.c  -  notifications, subtitles, text and menu rendering
 * --------------------------------------------------------------------------
 *  Dispatch messages, 10-codes and suspect answers go through GTA V feed
 *  notifications:
 *      SET_NOTIFICATION_TEXT_ENTRY  (0x202709F4C58A0424)
 *      ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME
 *      DRAW_NOTIFICATION            (0x2ED7843F8F801023)
 *  Those hashes are the old names; GTA V calls the same functions
 *  BEGIN_TEXT_COMMAND_THEFEED_POST / END_TEXT_COMMAND_THEFEED_POST_TICKER.
 * ========================================================================== */

#include "natives.h"
#include "stdio.h"
#include "stdarg.h"
#include "stdlib.h"

#define UI_MAX_PROMPT 256

static char  g_subtitle[256];
static int   g_subtitleUntil = 0;

static void ui_reset_text(void)
{
    n_set_text_font(0);
    n_set_text_centre(false);
    n_set_text_dropshadow(1, 0, 0, 0, 200);
    n_set_text_wrap(0.0f, 1.0f);
}

void ui_init(void)
{
    g_subtitle[0] = '\0';
    g_subtitleUntil = 0;
}

static void ui_colour_split(uint32_t colour, int *r, int *g, int *b, int *a)
{
    *r = (int)((colour >> 24) & 0xFF);
    *g = (int)((colour >> 16) & 0xFF);
    *b = (int)((colour >> 8) & 0xFF);
    *a = (int)(colour & 0xFF);
}

void ui_draw_text(float x, float y, float scale, uint32_t colour, const char *text, bool centre)
{
    if (text == NULL || text[0] == '\0' || !native_is_ready()) {
        return;
    }

    int r, g, b, a;
    ui_colour_split(colour, &r, &g, &b, &a);

    ui_reset_text();
    n_set_text_scale(scale, scale);
    n_set_text_colour(r, g, b, a);
    n_set_text_centre(centre);

    n_begin_text("STRING");
    n_add_text_string(text);
    n_end_text(x, y);
}

void ui_draw_rect(float x, float y, float w, float h, uint32_t colour)
{
    if (!native_is_ready()) {
        return;
    }
    int r, g, b, a;
    ui_colour_split(colour, &r, &g, &b, &a);
    n_draw_rect(x, y, w, h, r, g, b, a);
}

/* ------------------------------------------------------------ feed notify */
void ui_notify(const char *message)
{
    if (message == NULL || message[0] == '\0') {
        return;
    }
    if (!native_is_ready()) {
        printf("[%s] %s\n", CONFIG_PAYLOAD_NAME, message);
        return;
    }

    n_begin_notification("STRING");   /* SET_NOTIFICATION_TEXT_ENTRY */
    n_add_text_string(message);
    n_end_notification(false, false); /* DRAW_NOTIFICATION           */
}

/* --------------------------------------------------------------- subtitle */
void ui_subtitle(const char *text, int durationMs)
{
    if (text == NULL) {
        return;
    }
    strncpy(g_subtitle, text, sizeof(g_subtitle) - 1);
    g_subtitle[sizeof(g_subtitle) - 1] = '\0';

    int timer = n_game_timer();
    if (timer <= 0) {
        timer = 1;
    }
    g_subtitleUntil = timer + durationMs;
}

void ui_clear_prompt(void)
{
    /* Kept for symmetry: prompts are redrawn each frame by ui_draw_prompt. */
}

void ui_tick(void)
{
    if (!native_is_ready()) {
        return;
    }
    if (g_subtitle[0] == '\0') {
        return;
    }

    int timer = n_game_timer();
    if (timer < 0) {
        timer = 0;
    }
    if (g_subtitleUntil <= timer) {
        g_subtitle[0] = '\0';
        return;
    }

    ui_draw_rect(0.19f, 0.845f, 0.62f, 0.058f, 0x000000B4u);
    ui_draw_text(0.50f, 0.856f, 0.36f, 0xFFFFFFFFu, g_subtitle, true);
}

/* ------------------------------------------------------------- menu panel */
void ui_draw_list(const char *title, const char *subtitle,
                  const char *const *labels, const char *const *values,
                  int count, int selected, bool rightSide)
{
    if (!native_is_ready() || count <= 0) {
        return;
    }

    const float panelW = 0.345f;
    const float panelX = rightSide ? (0.995f - panelW) : 0.02f;
    const float panelY = 0.095f;
    const float headerH = 0.062f;
    const float footerH = 0.030f;
    const float rowH = 0.040f;

    int visibleRows = count;
    if (visibleRows > 12) {
        visibleRows = 12;
    }

    float panelH = headerH + footerH + (float)visibleRows * rowH;

    ui_draw_rect(panelX, panelY, panelW, panelH, CONFIG_COLOUR_PANEL);
    ui_draw_rect(panelX, panelY, panelW, headerH, CONFIG_COLOUR_HEADER);
    ui_draw_rect(panelX, panelY, 0.004f, panelH, CONFIG_COLOUR_ACCENT);

    ui_draw_text(panelX + 0.014f, panelY + 0.016f, 0.40f, CONFIG_COLOUR_TEXT, title, false);
    ui_draw_text(panelX + panelW - 0.010f, panelY + 0.020f, 0.26f, CONFIG_COLOUR_TEXT_DIM, CONFIG_PAYLOAD_NAME, true);

    if (subtitle != NULL && subtitle[0] != '\0') {
        ui_draw_text(panelX + 0.014f, panelY + headerH + 0.006f, 0.26f, CONFIG_COLOUR_ACCENT, subtitle, false);
    }

    int first = 0;
    if (selected >= visibleRows) {
        first = selected - visibleRows + 1;
    }

    float y = panelY + headerH + (subtitle && subtitle[0] ? 0.032f : 0.012f);

    for (int row = 0; row < visibleRows; row++) {
        int index = first + row;
        if (index >= count) {
            break;
        }

        float rowY = y + (float)row * rowH;

        if (index == selected) {
            ui_draw_rect(panelX + 0.006f, rowY - 0.004f, panelW - 0.012f, rowH - 0.004f,
                         CONFIG_COLOUR_SELECTED);
            ui_draw_rect(panelX + 0.006f, rowY - 0.004f, 0.003f, rowH - 0.004f,
                         0xFFFFFFFFu);
        }

        ui_draw_text(panelX + 0.016f, rowY, 0.30f, CONFIG_COLOUR_TEXT, labels[index], false);

        if (values != NULL && values[index] != NULL && values[index][0] != '\0') {
            ui_draw_text(panelX + panelW - 0.012f, rowY, 0.28f,
                         (index == selected) ? 0xFFFFFFFFu : CONFIG_COLOUR_TEXT_DIM,
                         values[index], true);
        }
    }

    ui_draw_text(panelX + 0.014f, panelY + panelH - 0.024f, 0.24f, CONFIG_COLOUR_TEXT_DIM,
                 "X select    O back", false);
}

/* ------------------------------------------------------------ status badge */
void ui_draw_badge(const char *line1, const char *line2)
{
    if (!native_is_ready()) {
        return;
    }
    ui_draw_rect(0.755f, 0.012f, 0.235f, 0.058f, CONFIG_COLOUR_PANEL);
    ui_draw_rect(0.755f, 0.012f, 0.235f, 0.004f, CONFIG_COLOUR_ACCENT);
    ui_draw_text(0.868f, 0.020f, 0.30f, CONFIG_COLOUR_TEXT, line1, true);
    if (line2 != NULL && line2[0] != '\0') {
        ui_draw_text(0.868f, 0.045f, 0.24f, CONFIG_COLOUR_TEXT_DIM, line2, true);
    }
}

/* ----------------------------------------------------------------- prompt */
void ui_draw_prompt(const char *text)
{
    if (text == NULL || text[0] == '\0' || !native_is_ready()) {
        return;
    }
    ui_draw_rect(0.015f, 0.905f, 0.44f, 0.040f, 0x000000C8u);
    ui_draw_rect(0.015f, 0.905f, 0.003f, 0.040f, CONFIG_COLOUR_ACCENT);
    ui_draw_text(0.028f, 0.915f, 0.28f, CONFIG_COLOUR_TEXT, text, false);
}
