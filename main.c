/* ==========================================================================
 *  main.c  -  payload entry, controller input, main loop, police menu
 * --------------------------------------------------------------------------
 *  Controls:
 *    D-PAD LEFT     open / close the police menu
 *    D-PAD UP       dispatch radio (in police_systems.c)
 *    D-PAD DOWN     arrest nearest suspect
 *    D-PAD RIGHT    armory / load cuffed suspect
 *    TOUCHPAD       questioning menu (control 244, the game's touchpad key)
 *    L1             emergency lights, siren muted (Code 2)
 *    R3             siren tone
 *    L3             traffic stop
 *    L1+R1+OPTIONS  hold 1.5 s -> clean up and unload the payload
 * ========================================================================== */

#include "natives.h"

#include <orbis/libkernel.h>

#include "stdio.h"
#include "stdlib.h"
#include "stdarg.h"
#include "string.h"

/* ======================================================================
 *  SHARED HELPERS (used by every .c file)
 * ==================================================================== */
static uint32_t g_randState = 0x9E3779B9u;

int rand_int(int min, int max)
{
    if (max <= min) {
        return min;
    }
    g_randState ^= g_randState << 13;
    g_randState ^= g_randState >> 17;
    g_randState ^= g_randState << 5;
    return min + (int)(g_randState % (uint32_t)(max - min + 1));
}

float vec_distance(Vector3 a, Vector3 b)
{
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    float dz = a.z - b.z;
    return __builtin_sqrtf(dx * dx + dy * dy + dz * dz);
}

float vec_length(Vector3 v)
{
    return __builtin_sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

const char *fmt(const char *format, ...)
{
    static char buffers[6][256];
    static int index = 0;

    char *out = buffers[index];
    index = (index + 1) % 6;

    va_list args;
    va_start(args, format);
    vsnprintf(out, 256, format, args);
    va_end(args);
    return out;
}

void sleep_ms(unsigned int ms)
{
    sceKernelUsleep(ms * 1000u);
}

/* ======================================================================
 *  CONTROLLER  -  read through the game's control table
 * --------------------------------------------------------------------
 *  IS_CONTROL_PRESSED asks the game which control is down.  There is no
 *  libScePad handle, no scePadInit and no pad library to load, so the
 *  payload keeps its input in every scene and in every game build.
 * ==================================================================== */
static const int g_controlForButton[BTN_COUNT] = {
    [BTN_CROSS]    = CTRL_JUMP,
    [BTN_CIRCLE]   = CTRL_RELOAD,
    [BTN_SQUARE]   = CTRL_MELEE_BLOCK,
    [BTN_TRIANGLE] = CTRL_ENTER,
    [BTN_UP]       = CTRL_PHONE,
    [BTN_DOWN]     = CTRL_CHARACTER_WHEEL,
    [BTN_LEFT]     = CTRL_PREV_WEAPON,
    [BTN_RIGHT]    = CTRL_NEXT_WEAPON,
    [BTN_L1]       = CTRL_SELECT_WEAPON,
    [BTN_R1]       = CTRL_COVER,
    [BTN_L2]       = CTRL_AIM,
    [BTN_R2]       = CTRL_ATTACK,
    [BTN_L3]       = CTRL_DUCK,
    [BTN_R3]       = CTRL_LOOK_BEHIND,
    [BTN_OPTIONS]  = CTRL_FRONTEND_PAUSE,
    [BTN_TOUCHPAD] = CTRL_INTERACTION_MENU
};

static uint32_t g_current = 0;
static uint32_t g_previous = 0;
static uint32_t g_pressed = 0;
static uint32_t g_released = 0;

void input_init(void)
{
    /* Nothing to open.  Natives do all the work in input_update(). */
    printf("[%s] input: game control table (no pad library)\n", CONFIG_PAYLOAD_NAME);
}

void input_update(void)
{
    uint32_t mask = 0;

    for (int i = 0; i < BTN_COUNT; i++) {
        int control = g_controlForButton[i];
        if (control < 0) {
            continue;
        }
        if (n_is_control_pressed(GTA_CONTROL_PLAYER, control)) {
            mask |= (1u << i);
        }
    }

    g_previous = g_current;
    g_current = mask;
    g_pressed = g_current & ~g_previous;
    g_released = ~g_current & g_previous;
}

bool input_down(int button)
{
    if (button < 0 || button >= BTN_COUNT) {
        return false;
    }
    return (g_current & (1u << button)) != 0;
}

bool input_pressed(int button)
{
    if (button < 0 || button >= BTN_COUNT) {
        return false;
    }
    return (g_pressed & (1u << button)) != 0;
}

bool input_released(int button)
{
    if (button < 0 || button >= BTN_COUNT) {
        return false;
    }
    return (g_released & (1u << button)) != 0;
}

void input_consume(void)
{
    g_pressed = 0;
}

/* ======================================================================
 *  POLICE MENU
 * ==================================================================== */
#define MENU_ITEM_COUNT 21

static bool g_menuOpen = false;
static int  g_menuSelected = 0;

static const char *const g_menuLabels[MENU_ITEM_COUNT] = {
    "Go On Duty - Mission Row PD",
    "Go On Duty - Vespucci PD",
    "Go On Duty - Sandy Shores Sheriff",
    "Go On Duty - Paleto Bay Sheriff",
    "Go Off Duty (10-42)",
    "Armory / Wardrobe - uniform + kit",
    "Spawn Patrol Cruiser",
    "Emergency Lights (Code 2 / silent)",
    "Cycle Siren Tone",
    "Cancel Traffic Stop",
    "Arrest Nearest Suspect",
    "Load Suspect Into Cruiser",
    "Request Code 3 Backup (10-32)",
    "Request Prisoner Transport (10-15)",
    "Request Tow Truck + Coroner",
    "Toggle 10-8 / 10-7 Status",
    "Force Random Callout",
    "Code 4 - Clear Callout",
    "Toggle Wanted Level Lock",
    "Delete All Spawned Entities",
    "Close Menu"
};

static void menu_action(int index)
{
    printf("[%s] menu action %d\n", CONFIG_PAYLOAD_NAME, index);

    switch (index) {
        case 0: police_go_on_duty(0); g_menuOpen = false; break;
        case 1: police_go_on_duty(1); g_menuOpen = false; break;
        case 2: police_go_on_duty(2); g_menuOpen = false; break;
        case 3: police_go_on_duty(3); g_menuOpen = false; break;
        case 4: police_go_off_duty(); break;
        case 5: police_equip_kit(); break;
        case 6: police_spawn_cruiser(); break;
        case 7: police_toggle_lights(); break;
        case 8: police_cycle_siren_tone(); break;
        case 9: police_traffic_stop_clear(); ui_notify("Traffic stop cancelled."); break;
        case 10: police_arrest_nearest(); break;
        case 11: police_load_suspect(); break;
        case 12: police_request_backup(); break;
        case 13: police_request_transport(); break;
        case 14: police_request_tow_coroner(); break;
        case 15: police_set_in_service(!police_in_service()); break;
        case 16: callout_start_random(); break;
        case 17: police_request_code4(); break;
        case 18:
            if (police_on_duty()) {
                static bool lockState = true;
                lockState = !lockState;
                police_lock_wanted(lockState);
            } else {
                ui_notify("Go on duty first.");
            }
            break;
        case 19: cleanup_all(); ui_notify("All spawned entities deleted."); break;
        case 20: g_menuOpen = false; break;
        default: break;
    }
}

static void menu_update(void)
{
    if (input_pressed(BTN_DOWN)) {
        g_menuSelected = (g_menuSelected + 1) % MENU_ITEM_COUNT;
    } else if (input_pressed(BTN_UP)) {
        g_menuSelected = (g_menuSelected + MENU_ITEM_COUNT - 1) % MENU_ITEM_COUNT;
    } else if (input_pressed(BTN_CROSS)) {
        menu_action(g_menuSelected);
    } else if (input_pressed(BTN_CIRCLE) || input_pressed(BTN_LEFT)) {
        g_menuOpen = false;
    }

    /* Keep the game from steering, jumping or cycling weapons while the
     * menu is open.  The disable lasts one frame only, so repeat it. */
    n_disable_control_action(GTA_CONTROL_PLAYER, CTRL_JUMP, true);
    n_disable_control_action(GTA_CONTROL_PLAYER, CTRL_ENTER, true);
    n_disable_control_action(GTA_CONTROL_PLAYER, CTRL_PHONE, true);
    n_disable_control_action(GTA_CONTROL_PLAYER, CTRL_CHARACTER_WHEEL, true);
    n_disable_control_action(GTA_CONTROL_PLAYER, CTRL_PREV_WEAPON, true);
    n_disable_control_action(GTA_CONTROL_PLAYER, CTRL_NEXT_WEAPON, true);
}

static void menu_render(void)
{
    const char *values[MENU_ITEM_COUNT];
    for (int i = 0; i < MENU_ITEM_COUNT; i++) {
        values[i] = NULL;
    }

    values[4] = police_on_duty() ? "ON DUTY" : "OFF DUTY";
    values[7] = police_lights_on() ? "ON" : "OFF";
    values[8] = police_siren_tone();
    values[15] = police_in_service() ? "10-8" : "10-7";
    values[16] = callout_active() ? "ACTIVE" : "";
    values[17] = callout_active() ? "CLEAR" : "";

    ui_draw_list("LSPDFR PS4 - POLICE MENU", police_status_text(),
                 g_menuLabels, values, MENU_ITEM_COUNT, g_menuSelected, false);
}

/* ======================================================================
 *  MAIN
 * ==================================================================== */
int main(void)
{
    sleep_ms(800);   /* let the game finish loading its script system */

    printf("\n[%s] v%s loading\n", CONFIG_PAYLOAD_NAME, CONFIG_PAYLOAD_VERSION);

    g_randState = (uint32_t)n_game_timer() ^ 0x9E3779B9u;
    if (g_randState == 0) {
        g_randState = 0x9E3779B9u;
    }

    input_init();
    native_init();
    ui_init();
    police_init();
    cleanup_init();
    callouts_init();

    if (!native_is_ready()) {
        printf("[%s] natives are OFF. Edit GTA5_NATIVE_TABLE_ADDR in natives.h.\n",
               CONFIG_PAYLOAD_NAME);
    } else {
        ui_notify("LSPDFR-PS4 loaded. D-Pad Left opens the police menu.");
        ui_subtitle("Press D-Pad Left for the police menu. L1 = lights.", 6000);
    }

    int unloadHoldMs = 0;

    for (;;) {
        input_update();

        if (g_menuOpen) {
            menu_update();
        } else if (input_pressed(BTN_LEFT) && !police_dialogue_open()) {
            g_menuOpen = true;
            g_menuSelected = 0;
        }

        police_update(!g_menuOpen);
        callouts_update();

        ui_draw_badge(police_status_text(),
                      callout_active() ? callout_title() : "No active callout");

        if (g_menuOpen) {
            menu_render();
        }

        ui_tick();

        if (input_down(BTN_L1) && input_down(BTN_R1) && input_down(BTN_OPTIONS)) {
            unloadHoldMs += CONFIG_FRAME_SLEEP_MS;
            if (unloadHoldMs >= CONFIG_UNLOAD_HOLD_MS) {
                break;
            }
        } else {
            unloadHoldMs = 0;
        }

        sleep_ms(CONFIG_FRAME_SLEEP_MS);
    }

    ui_notify("LSPDFR-PS4: cleaning up and unloading.");
    cleanup_all();
    police_clear_dispatch_entities();
    native_shutdown();

    printf("[%s] unloaded, %u native failures\n",
           CONFIG_PAYLOAD_NAME, native_fail_count());
    return 0;
}
