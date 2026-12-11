/* ==========================================================================
 *  police_systems.c  -  duty, stations, siren, traffic stops, questioning,
 *                       arrest + booking, dispatch radio
 * --------------------------------------------------------------------------
 *  Menu controls (when the main menu is closed):
 *    L1            emergency lights ON, siren muted (Code 2) / OFF
 *    R3            cycle siren tone (silent -> wail -> yelp)
 *    L3            traffic stop on the car in front
 *    TOUCHPAD      questioning menu (pedestrian or stopped driver)
 *    D-PAD UP      dispatch radio quick menu
 *    D-PAD DOWN    arrest nearest suspect
 *    D-PAD RIGHT   armory at a station / load cuffed suspect into cruiser
 *    D-PAD LEFT    main menu (handled in main.c)
 * ========================================================================== */

#include "natives.h"
#include "stdio.h"
#include "string.h"
#include "stdlib.h"

/* ------------------------------------------------------------------ state */
typedef struct {
    const char *name;
    const char *shortName;
    Vector3 position;
    float heading;
    Vector3 armory;
    Vector3 booking;
} Station;

/* Coordinates are Los Santos reference points. Nudge them if your map/version
 * puts a marker inside a wall. */
static const Station g_stations[] = {
    { "Mission Row Police Department", "Mission Row PD",
      { 441.8f, -981.9f, 30.7f }, 90.0f,
      { 452.8f, -993.5f, 30.7f }, { 441.8f, -993.0f, 30.7f } },

    { "Vespucci Police Department", "Vespucci PD",
      { 846.2f, -1310.5f, 26.6f }, 0.0f,
      { 838.0f, -1316.0f, 26.6f }, { 846.2f, -1304.0f, 26.6f } },

    { "Sandy Shores Sheriff Office", "Sandy Shores SO",
      { 1853.0f, 3689.5f, 34.3f }, 90.0f,
      { 1863.0f, 3690.0f, 34.3f }, { 1853.0f, 3682.0f, 34.3f } },

    { "Paleto Bay Sheriff Office", "Paleto Bay SO",
      { -448.0f, 6008.5f, 31.7f }, 0.0f,
      { -437.0f, 6012.0f, 31.7f }, { -448.0f, 6001.0f, 31.7f } }
};

static const Vector3 g_bolingbroke = { 1684.5f, 2513.0f, 45.6f };

static bool g_onDuty = false;
static int  g_stationIndex = -1;
static bool g_wantedLock = true;
static int  g_wantedLockTick = 0;

/* siren */
static Vehicle g_lightVehicle = 0;
static bool    g_lightsOn = false;
static int     g_sirenMode = 0;   /* 0 silent, 1 wail, 2 yelp */
static int     g_sirenTick = 0;

/* traffic stop */
typedef enum { STOP_NONE = 0, STOP_PULLING, STOP_STOPPED } StopState;
static StopState g_stopState = STOP_NONE;
static Vehicle   g_stopVehicle = 0;
static Ped       g_stopDriver = 0;
static Blip      g_stopBlip = 0;
static int       g_stopTick = 0;

/* questioning */
typedef struct {
    bool    open;
    Ped     ped;
    Vehicle vehicle;
    bool    isDriver;
    int     selected;
    int     licenseState;   /* 0 clean, 1 expired, 2 warrant */
    bool    searched;
    bool    ticketed;
    char    name[48];
    char    dob[16];
} Dialogue;
static Dialogue g_dialogue;

/* arrest */
typedef enum { ARREST_NONE = 0, ARREST_HANDS_UP, ARREST_CUFFED, ARREST_IN_CAR } ArrestState;
static ArrestState g_arrestState = ARREST_NONE;
static Ped   g_arrestPed = 0;
static Vehicle g_arrestVehicle = 0;
static int   g_arrestTick = 0;
static int   g_arrestFollowTick = 0;
static char  g_arrestName[48];
static char  g_arrestDob[16];

/* dispatch */
static bool g_inService = false;
static bool g_radioOpen = false;
static int  g_radioSelected = 0;

typedef struct {
    Vehicle vehicle;
    Ped     cops[2];
    int     copCount;
    bool    exited;
    bool    dismissed;
    int     cleanupAt;
} Unit;
static Unit g_units[4];

static char g_prompt[256];
static char g_bookingName[48];

/* -------------------------------------------------------------- forward */
static void dialogue_open(Ped ped, Vehicle veh, bool isDriver);
static void book_suspect(void);
static void spawn_backup_unit(void);
static void spawn_service_unit(const char *vehModel, const char *pedModel, bool withSiren);
static void dismiss_units(void);

/* ---------------------------------------------------------------- helpers */
static const char *pick(const char *const *list, int count)
{
    return list[rand_int(0, count - 1)];
}

static void say(const char *line)
{
    ui_notify(line);
    ui_subtitle(line, 4500);
}

static bool load_model(Hash model)
{
    if (model == 0) {
        return false;
    }
    n_request_model(model);
    for (int i = 0; i < 100; i++) {
        if (n_has_model_loaded(model)) {
            return true;
        }
        sleep_ms(10);
    }
    return n_has_model_loaded(model);
}

static Vehicle player_vehicle(void)
{
    Ped ped = n_player_ped_id();
    if (ped == 0 || !n_is_ped_in_any_vehicle(ped)) {
        return 0;
    }
    return n_vehicle_ped_is_in(ped);
}

static Vector3 player_position(void)
{
    Ped ped = n_player_ped_id();
    if (ped == 0) {
        Vector3 zero = { 0.0f, 0.0f, 0.0f };
        return zero;
    }
    return n_get_entity_coords(ped);
}

static bool station_valid(int index)
{
    return index >= 0 && index < (int)GTA_ARRAY_LEN(g_stations);
}

static void teleport_player(Vector3 pos, float heading)
{
    Ped ped = n_player_ped_id();
    if (ped == 0) {
        return;
    }

    Vehicle veh = player_vehicle();
    if (veh != 0) {
        n_set_entity_coords(veh, pos);
        n_set_entity_heading(veh, heading);
    } else {
        n_set_entity_coords(ped, pos);
        n_set_entity_heading(ped, heading);
    }
}

/* ======================================================================
 *  DUTY / STATION
 * ==================================================================== */
void police_init(void)
{
    g_onDuty = false;
    g_stationIndex = -1;
    g_wantedLock = true;
    g_stopState = STOP_NONE;
    g_arrestState = ARREST_NONE;
    memset(&g_dialogue, 0, sizeof(g_dialogue));
    memset(&g_units, 0, sizeof(g_units));
    g_prompt[0] = '\0';
}

bool police_on_duty(void)
{
    return g_onDuty;
}

int police_station_count(void)
{
    return (int)GTA_ARRAY_LEN(g_stations);
}

const char *police_station_name(int index)
{
    if (!station_valid(index)) {
        return "Unknown";
    }
    return g_stations[index].name;
}

static void apply_uniform(void)
{
    Player player = n_player_id();
    if (player < 0) {
        return;
    }

    Hash model = n_hash("s_m_y_cop_01");
    if (!load_model(model)) {
        ui_notify("Police model not found in this build.");
        return;
    }

    Ped before = n_player_ped_id();
    n_set_player_model(player, model);
    n_release_model(model);

    /* Wait for the game to swap the ped, then dress the new one. */
    for (int i = 0; i < 60; i++) {
        Ped now = n_player_ped_id();
        if (now != 0 && now != before && n_does_entity_exist(now)) {
            break;
        }
        sleep_ms(25);
    }
    sleep_ms(150);
    police_equip_kit();
}

void police_equip_kit(void)
{
    Ped ped = n_player_ped_id();
    if (ped == 0) {
        return;
    }

    n_set_ped_armour(ped, 100);

    n_give_weapon(ped, n_hash("WEAPON_STUNGUN"), 200, false);
    n_give_weapon(ped, n_hash("WEAPON_NIGHTSTICK"), 1, false);
    n_give_weapon(ped, n_hash("WEAPON_PISTOL"), 300, false);
    n_give_weapon(ped, n_hash("WEAPON_FLASHLIGHT"), 1, false);
    n_give_weapon(ped, n_hash("WEAPON_PUMPSHOTGUN"), 60, false);

    n_set_current_weapon(ped, n_hash("WEAPON_PISTOL"), true);
    ui_notify("Police gear equipped: taser, nightstick, pistol, flashlight.");
}

void police_spawn_cruiser(void)
{
    Ped ped = n_player_ped_id();
    if (ped == 0) {
        return;
    }

    Hash model = n_hash("police");
    if (!load_model(model)) {
        ui_notify("Police cruiser model not available.");
        return;
    }

    Vector3 pos = n_get_offset_in_world(ped, 0.0f, 4.0f, 0.0f);
    Vehicle veh = n_create_vehicle(model, pos, n_get_entity_heading(ped), true);
    n_release_model(model);

    if (veh == 0) {
        ui_notify("Could not spawn the cruiser.");
        return;
    }

    n_set_entity_mission(veh);
    n_task_enter_vehicle(ped, veh, -1);
    ui_notify("Patrol cruiser spawned.");
}

void police_go_on_duty(int index)
{
    if (!station_valid(index)) {
        return;
    }

    const Station *station = &g_stations[index];
    teleport_player(station->position, station->heading);
    sleep_ms(250);

    apply_uniform();

    g_onDuty = true;
    g_stationIndex = index;
    g_wantedLock = true;
    police_lock_wanted(true);

    ui_notify("You are 10-8 and on duty.");
    say(fmt("On duty at %s. D-Pad Up for the radio.", station->shortName));
}

void police_go_off_duty(void)
{
    g_onDuty = false;
    g_stationIndex = -1;
    g_wantedLock = false;
    g_lightsOn = false;
    g_stopState = STOP_NONE;
    g_arrestState = ARREST_NONE;
    g_inService = false;
    ui_notify("You are 10-42 and off duty.");
}

void police_lock_wanted(bool lock)
{
    g_wantedLock = lock;
    Player player = n_player_id();
    if (player < 0) {
        return;
    }

    if (lock) {
        n_clear_wanted_level(player);
        n_set_wanted_level(player, 0);
        n_set_wanted_level_now(player);
        n_police_ignore_player(player, true);
    } else {
        n_police_ignore_player(player, false);
    }
    ui_notify(lock ? "Wanted level locked at 0." : "Wanted level lock removed.");
}

/* ======================================================================
 *  SIREN / LIGHTS
 * ==================================================================== */
bool police_lights_on(void)
{
    return g_lightsOn;
}

const char *police_siren_tone(void)
{
    switch (g_sirenMode) {
        case 1:  return "Wail";
        case 2:  return "Yelp";
        default: return "Silent (Code 2)";
    }
}

void police_toggle_lights(void)
{
    Vehicle veh = player_vehicle();
    if (veh == 0) {
        ui_notify("Get in a patrol car first.");
        return;
    }

    if (!g_lightsOn || g_lightVehicle != veh) {
        g_lightVehicle = veh;
        g_lightsOn = true;
        g_sirenMode = 0;
        n_set_vehicle_siren(veh, true);
        /* If your build lacks this hash the lights still work, but the siren
         * stays audible. Check the hash in natives.h for your version. */
        n_set_vehicle_muted_sirens(veh, true);
        ui_notify("Code 2 - emergency lights ON, siren muted.");
        return;
    }

    g_lightsOn = false;
    n_set_vehicle_siren(veh, false);
    n_set_vehicle_muted_sirens(veh, false);
    ui_notify("Emergency lights OFF.");
}

void police_cycle_siren_tone(void)
{
    if (!g_lightsOn || g_lightVehicle == 0) {
        ui_notify("Turn the emergency lights on first (L1).");
        return;
    }

    g_sirenMode = (g_sirenMode + 1) % 3;

    if (g_sirenMode == 0) {
        n_set_vehicle_muted_sirens(g_lightVehicle, true);
    } else {
        n_set_vehicle_muted_sirens(g_lightVehicle, false);
        n_set_vehicle_siren(g_lightVehicle, false);
        n_set_vehicle_siren(g_lightVehicle, true);
    }

    ui_notify(fmt("Siren tone: %s", police_siren_tone()));
}

/* ======================================================================
 *  TRAFFIC STOP
 * ==================================================================== */
bool police_traffic_stop_active(void)
{
    return g_stopState != STOP_NONE;
}

void police_traffic_stop_clear(void)
{
    if (g_stopBlip != 0) {
        n_remove_blip(g_stopBlip);
        g_stopBlip = 0;
    }
    g_stopState = STOP_NONE;
    g_stopVehicle = 0;
    g_stopDriver = 0;
}

void police_traffic_stop_try(void)
{
    if (g_stopState != STOP_NONE) {
        ui_notify("A traffic stop is already running. Cancel it in the menu.");
        return;
    }

    Vehicle own = player_vehicle();
    if (own == 0) {
        ui_notify("You must be in a patrol car.");
        return;
    }
    if (!g_lightsOn) {
        ui_notify("Turn the emergency lights on first (L1).");
        return;
    }

    Vector3 pos = player_position();
    Vehicle target = n_get_closest_vehicle(pos, CONFIG_STOP_MAX_RANGE, false);
    if (target == 0 || target == own || !n_does_entity_exist(target)) {
        ui_notify("No vehicle in range.");
        return;
    }

    Ped driver = n_get_ped_in_vehicle_seat(target, -1);
    if (driver == 0) {
        ui_notify("That vehicle has no driver.");
        return;
    }

    Vector3 pullOver = n_get_offset_in_world(target, 6.0f, 14.0f, 0.0f);
    n_task_park(driver, target, pullOver, n_get_entity_heading(target), 1, 12.0f, true);

    g_stopVehicle = target;
    g_stopDriver = driver;
    g_stopState = STOP_PULLING;
    g_stopTick = n_game_timer();

    g_stopBlip = n_add_blip_for_entity(target);
    if (g_stopBlip != 0) {
        n_set_blip_sprite(g_stopBlip, 225);
        n_set_blip_colour(g_stopBlip, 3);
        n_set_blip_scale(g_stopBlip, 0.85f);
        n_set_blip_route(g_stopBlip, true);
    }

    const char *plate = n_get_vehicle_plate(target);
    ui_notify(fmt("10-38 Traffic stop. Plate %s.", (plate != NULL && plate[0]) ? plate : "unknown"));
    ui_subtitle("Pull over to the right and stop the engine.", 5000);
}

static void traffic_stop_update(void)
{
    if (g_stopState == STOP_NONE) {
        return;
    }

    if (g_stopVehicle == 0 || !n_does_entity_exist(g_stopVehicle) || n_is_entity_dead(g_stopVehicle)) {
        police_traffic_stop_clear();
        return;
    }

    int now = n_game_timer();

    if (g_stopState == STOP_PULLING && now - g_stopTick > 5000) {
        n_set_vehicle_engine_on(g_stopVehicle, false, true);
        n_set_vehicle_siren(g_stopVehicle, false);
        g_stopState = STOP_STOPPED;
        ui_notify("Vehicle stopped, engine off.");
    }

    if (g_stopState == STOP_STOPPED) {
        Vector3 vehPos = n_get_entity_coords(g_stopVehicle);
        if (vec_distance(player_position(), vehPos) > 120.0f) {
            ui_notify("Traffic stop cleared (you left the area).");
            police_traffic_stop_clear();
        }
    }
}

/* ======================================================================
 *  QUESTIONING / DIALOGUE
 * ==================================================================== */
static const char *const g_firstNames[] = {
    "Marcus", "Darnell", "Trevor", "Amanda", "Luis", "Oscar", "Brandon",
    "Kevin", "Sofia", "Nina", "Rashid", "Jamal", "Elena", "Victor", "Tyrone"
};
static const char *const g_lastNames[] = {
    "Coleman", "Reyes", "Walker", "Mendez", "Okafor", "Hughes", "Bishop",
    "Delgado", "Novak", "Freeman", "Castillo", "Brennan", "Watts", "Lee"
};
static const char *const g_alibiFrom[] = {
    "Just left my cousin's place on Grove Street.",
    "I was at the liquor store, ask the clerk.",
    "Coming back from work at the docks.",
    "I was visiting my girl, officer.",
    "Nowhere special. Just driving around.",
    "I don't remember. Why are you stopping me?"
};
static const char *const g_alibiGoing[] = {
    "Home. I live two blocks away.",
    "To pick up my kid from school.",
    "Meeting a friend at Legion Square.",
    "Work. I am already late.",
    "None of your business, honestly.",
    "Just to the store and back."
};
static const char *const g_searchResults[] = {
    "Nothing illegal found.",
    "Concealed switchblade in the jacket.",
    "Bag of narcotics in the waistband.",
    "Unlicensed firearm in the glovebox.",
    "Nothing illegal found.",
    "Brass knuckles in the pocket."
};

static void random_identity(char *name, size_t nameSize, char *dob, size_t dobSize)
{
    const char *first = pick(g_firstNames, (int)GTA_ARRAY_LEN(g_firstNames));
    const char *last = pick(g_lastNames, (int)GTA_ARRAY_LEN(g_lastNames));
    snprintf(name, nameSize, "%s %s", first, last);

    int month = rand_int(1, 12);
    int day = rand_int(1, 28);
    int year = rand_int(1960, 2004);
    snprintf(dob, dobSize, "%02d/%02d/%04d", day, month, year);
}

static const char *const g_dialogueLabels[] = {
    "Ask for ID / License",
    "Where are you coming from?",
    "Where are you going?",
    "Pat-down search",
    "Check plate / registration",
    "Issue citation / warning",
    "Order out of vehicle",
    "Dismiss / let go"
};

static int dialogue_build(const char **labels)
{
    int count = 0;
    for (int i = 0; i < (int)GTA_ARRAY_LEN(g_dialogueLabels); i++) {
        if (i == 6 && !g_dialogue.isDriver) {
            continue;
        }
        labels[count++] = g_dialogueLabels[i];
    }
    return count;
}

static int dialogue_logical_index(int visual)
{
    int count = 0;
    for (int i = 0; i < (int)GTA_ARRAY_LEN(g_dialogueLabels); i++) {
        if (i == 6 && !g_dialogue.isDriver) {
            continue;
        }
        if (count == visual) {
            return i;
        }
        count++;
    }
    return 0;
}

static int dialogue_visual_count(void)
{
    return g_dialogue.isDriver ? (int)GTA_ARRAY_LEN(g_dialogueLabels)
                               : (int)GTA_ARRAY_LEN(g_dialogueLabels) - 1;
}

static void dialogue_suspect_flees(void)
{
    if (g_dialogue.ped == 0) {
        return;
    }
    n_freeze_entity(g_dialogue.ped, false);
    n_task_flee_coord(g_dialogue.ped, player_position(), 200.0f, -1);
    ui_notify("Suspect is fleeing on foot!");
    ui_subtitle("Suspect ran! Call it in.", 4000);
    g_dialogue.open = false;
}

static void dialogue_suspect_attacks(void)
{
    if (g_dialogue.ped == 0) {
        return;
    }
    Ped player = n_player_ped_id();
    n_freeze_entity(g_dialogue.ped, false);
    n_give_weapon(g_dialogue.ped, n_hash("WEAPON_PISTOL"), 120, true);
    n_set_ped_accuracy(g_dialogue.ped, 35);
    n_task_combat_ped(g_dialogue.ped, player, -1);
    ui_notify("Suspect drew a weapon!");
    ui_subtitle("Shots fired! Code 3 backup needed.", 4000);
    g_dialogue.open = false;
}

static void dialogue_action(int logical)
{
    switch (logical) {
        case 0: {
            say(fmt("%s, DOB %s.", g_dialogue.name, g_dialogue.dob));
            if (g_dialogue.licenseState == 0) {
                ui_notify("License status: VALID / CLEAN.");
            } else if (g_dialogue.licenseState == 1) {
                ui_notify("License status: EXPIRED.");
            } else {
                ui_notify("License status: ACTIVE ARREST WARRANT.");
                if (rand_int(0, 1) == 0) {
                    dialogue_suspect_flees();
                } else {
                    dialogue_suspect_attacks();
                }
            }
            break;
        }
        case 1:
            say(fmt("\"%s\"", pick(g_alibiFrom, (int)GTA_ARRAY_LEN(g_alibiFrom))));
            break;

        case 2:
            say(fmt("\"%s\"", pick(g_alibiGoing, (int)GTA_ARRAY_LEN(g_alibiGoing))));
            break;

        case 3: {
            const char *result = pick(g_searchResults, (int)GTA_ARRAY_LEN(g_searchResults));
            g_dialogue.searched = true;
            say(result);
            if (strstr(result, "Nothing") == NULL) {
                ui_notify("Illegal item found. Consider an arrest.");
            }
            break;
        }
        case 4: {
            const char *plate = "unknown";
            if (g_dialogue.vehicle != 0 && n_does_entity_exist(g_dialogue.vehicle)) {
                const char *p = n_get_vehicle_plate(g_dialogue.vehicle);
                if (p != NULL && p[0] != '\0') {
                    plate = p;
                }
            }
            ui_notify(fmt("Plate %s - registered, no flags.", plate));
            ui_subtitle("Registration comes back clean.", 3500);
            break;
        }
        case 5:
            g_dialogue.ticketed = true;
            ui_notify(fmt("Citation issued to %s.", g_dialogue.name));
            ui_subtitle("Citation issued. Driver may be released.", 3500);
            break;

        case 6:
            if (g_dialogue.vehicle != 0 && g_dialogue.ped != 0) {
                n_freeze_entity(g_dialogue.ped, false);
                n_task_leave_vehicle(g_dialogue.ped, g_dialogue.vehicle);
                ui_notify("Driver ordered out of the vehicle.");
            }
            break;

        case 7:
            if (g_dialogue.ped != 0) {
                n_freeze_entity(g_dialogue.ped, false);
                n_task_face_entity(g_dialogue.ped, n_player_ped_id(), 2000);
            }
            g_dialogue.open = false;
            ui_notify("Suspect released. Have a nice day.");
            break;

        default:
            break;
    }
}

static void dialogue_open(Ped ped, Vehicle veh, bool isDriver)
{
    if (ped == 0 || !n_does_entity_exist(ped)) {
        return;
    }

    memset(&g_dialogue, 0, sizeof(g_dialogue));
    g_dialogue.open = true;
    g_dialogue.ped = ped;
    g_dialogue.vehicle = veh;
    g_dialogue.isDriver = isDriver;
    g_dialogue.selected = 0;
    g_dialogue.licenseState = rand_int(0, 2) == 2 ? 2 : (rand_int(0, 3) == 0 ? 1 : 0);

    random_identity(g_dialogue.name, sizeof(g_dialogue.name), g_dialogue.dob, sizeof(g_dialogue.dob));

    /* Do not freeze: a frozen ped cannot rotate. The face task stops the
     * current task and holds the ped in place while you question them. */
    n_task_face_entity(ped, n_player_ped_id(), 30000);

    ui_notify("Police questioning - choose a line.");
}

void police_dialogue_try_open(void)
{
    if (g_dialogue.open) {
        police_dialogue_close();
        return;
    }

    Vector3 pos = player_position();
    Ped player = n_player_ped_id();

    if (g_stopState == STOP_STOPPED && g_stopDriver != 0 && n_does_entity_exist(g_stopDriver)) {
        Vector3 driverPos = n_get_entity_coords(g_stopDriver);
        if (vec_distance(driverPos, pos) <= CONFIG_INTERACT_RADIUS + 1.0f) {
            dialogue_open(g_stopDriver, g_stopVehicle, true);
            return;
        }
    }

    Ped ped = n_get_closest_ped(pos, CONFIG_INTERACT_RADIUS + 1.0f);
    if (ped != 0 && ped != player && n_does_entity_exist(ped)) {
        Vehicle veh = n_vehicle_ped_is_in(ped);
        dialogue_open(ped, veh, false);
        return;
    }

    ui_notify("No pedestrian close enough.");
}

bool police_dialogue_open(void)
{
    return g_dialogue.open;
}

void police_dialogue_close(void)
{
    if (g_dialogue.open && g_dialogue.ped != 0) {
        n_freeze_entity(g_dialogue.ped, false);
    }
    g_dialogue.open = false;
}

static void dialogue_input(void)
{
    int count = dialogue_visual_count();

    if (input_pressed(BTN_DOWN)) {
        g_dialogue.selected = (g_dialogue.selected + 1) % count;
    } else if (input_pressed(BTN_UP)) {
        g_dialogue.selected = (g_dialogue.selected + count - 1) % count;
    } else if (input_pressed(BTN_CROSS)) {
        dialogue_action(dialogue_logical_index(g_dialogue.selected));
    } else if (input_pressed(BTN_CIRCLE) || input_pressed(BTN_TOUCHPAD)) {
        police_dialogue_close();
    }
}

static void dialogue_render(void)
{
    const char *labels[8];
    int count = dialogue_build(labels);
    ui_draw_list("POLICE QUESTIONING", g_dialogue.name, labels, NULL, count,
                 g_dialogue.selected, true);
}

/* ======================================================================
 *  ARREST / BOOKING
 * ==================================================================== */
bool police_can_load_suspect(void)
{
    if (g_arrestState != ARREST_CUFFED || g_arrestPed == 0) {
        return false;
    }
    Vehicle veh = player_vehicle();
    if (veh == 0) {
        Vector3 pos = player_position();
        veh = n_get_closest_vehicle(pos, 6.0f, true);
    }
    if (veh == 0 || !n_does_entity_exist(veh)) {
        return false;
    }
    return n_is_vehicle_seat_free(veh, 1) || n_is_vehicle_seat_free(veh, 2);
}

void police_load_suspect(void)
{
    if (!police_can_load_suspect()) {
        ui_notify("No cuffed suspect or no free back seat.");
        return;
    }

    Vehicle veh = player_vehicle();
    if (veh == 0) {
        veh = n_get_closest_vehicle(player_position(), 6.0f, true);
    }
    if (veh == 0) {
        return;
    }

    int seat = n_is_vehicle_seat_free(veh, 1) ? 1 : 2;
    n_set_ped_into_vehicle(g_arrestPed, veh, seat);

    g_arrestVehicle = veh;
    g_arrestState = ARREST_IN_CAR;
    ui_notify("Suspect placed in the back seat. Drive to a station or Bolingbroke to book.");
    ui_subtitle("Prisoner in custody. Book at Mission Row, Vespucci, Sandy Shores, Paleto Bay or Bolingbroke.", 5000);
}

void police_arrest_nearest(void)
{
    if (g_arrestState != ARREST_NONE) {
        ui_notify("You already have a suspect.");
        return;
    }

    Vector3 pos = player_position();
    Ped player = n_player_ped_id();
    Ped ped = n_get_closest_ped(pos, CONFIG_INTERACT_RADIUS + 1.0f);
    if (ped == 0 || ped == player || !n_does_entity_exist(ped)) {
        ui_notify("No suspect close enough.");
        return;
    }
    if (n_is_ped_in_any_vehicle(ped)) {
        ui_notify("Order the suspect out of the vehicle first.");
        return;
    }

    g_arrestPed = ped;
    g_arrestState = ARREST_HANDS_UP;
    g_arrestTick = n_game_timer();
    g_arrestFollowTick = 0;
    random_identity(g_arrestName, sizeof(g_arrestName), g_arrestDob, sizeof(g_arrestDob));

    n_task_hands_up(ped, -1);
    n_task_face_entity(ped, player, 5000);
    ui_notify("Suspect is complying. Hands up.");
}

static void arrest_update(void)
{
    if (g_arrestState == ARREST_NONE) {
        return;
    }
    if (g_arrestPed == 0 || !n_does_entity_exist(g_arrestPed) || n_is_entity_dead(g_arrestPed)) {
        ui_notify("Suspect is down.");
        g_arrestState = ARREST_NONE;
        g_arrestPed = 0;
        return;
    }

    int now = n_game_timer();

    if (g_arrestState == ARREST_HANDS_UP && now - g_arrestTick > 2000) {
        n_task_play_anim(g_arrestPed, "random@arrests", "kneeling_arrest_idle", -1, 1);
        g_arrestState = ARREST_CUFFED;
        ui_notify(fmt("%s is handcuffed. Follow me.", g_arrestName));
        ui_subtitle("Suspect cuffed. D-Pad Right at the cruiser to load.", 5000);
    }

    if (g_arrestState == ARREST_CUFFED && now - g_arrestFollowTick > 1000) {
        g_arrestFollowTick = now;
        Vector3 playerPos = player_position();
        Vector3 suspectPos = n_get_entity_coords(g_arrestPed);
        if (vec_distance(playerPos, suspectPos) > 3.0f) {
            Vector3 followPos = n_get_offset_in_world(n_player_ped_id(), 0.0f, -1.8f, 0.0f);
            n_task_go_to_coord(g_arrestPed, followPos, 1.0f, false, 0);
        }
    }

    if (g_arrestState == ARREST_IN_CAR) {
        if (g_arrestVehicle == 0 || !n_does_entity_exist(g_arrestVehicle)) {
            g_arrestState = ARREST_NONE;
            g_arrestPed = 0;
            return;
        }
        book_suspect();
    }
}

static bool near_booking_zone(Vector3 pos, float *distanceOut, const char **zoneName)
{
    bool found = false;
    float best = 999999.0f;

    for (int i = 0; i < (int)GTA_ARRAY_LEN(g_stations); i++) {
        float d = vec_distance(pos, g_stations[i].booking);
        if (d < best) {
            best = d;
            if (zoneName) {
                *zoneName = g_stations[i].shortName;
            }
        }
    }

    float dBoling = vec_distance(pos, g_bolingbroke);
    if (dBoling < best) {
        best = dBoling;
        if (zoneName) {
            *zoneName = "Bolingbroke Penitentiary";
        }
    }

    if (best <= CONFIG_JAIL_BOOK_RADIUS) {
        found = true;
    }
    if (distanceOut) {
        *distanceOut = best;
    }
    return found;
}

static void book_suspect(void)
{
    Vector3 pos = player_position();
    const char *zone = "the station";
    float distance = 999999.0f;

    if (!near_booking_zone(pos, &distance, &zone)) {
        return;
    }

    Vehicle veh = player_vehicle();
    if (veh != 0) {
        Vector3 vel = n_get_entity_velocity(veh);
        if (vec_length(vel) > 3.0f) {
            return;
        }
    }

    snprintf(g_bookingName, sizeof(g_bookingName), "%s", g_arrestName);
    ui_notify("ARREST REPORT");
    ui_notify(fmt("Suspect: %s", g_bookingName));
    ui_notify(fmt("Charge: resisting / assault on an officer"));
    ui_notify(fmt("Booked at %s. Prisoner accepted.", zone));

    n_delete_ped(g_arrestPed);
    cleanup_untrack(g_arrestPed);

    g_arrestState = ARREST_NONE;
    g_arrestPed = 0;
    g_arrestVehicle = 0;
}

/* ======================================================================
 *  DISPATCH RADIO
 * ==================================================================== */
static const char *const g_radioLabels[] = {
    "10-8  In service / available",
    "10-7  Out of service / busy",
    "10-23 Arrived on scene",
    "10-32 Need Code 3 backup",
    "10-15 Request prisoner transport",
    "Request tow truck + coroner",
    "10-4  Code 4 - under control"
};

bool police_in_service(void)
{
    return g_inService;
}

void police_set_in_service(bool on)
{
    if (!g_onDuty) {
        ui_notify("Go on duty first (main menu, D-Pad Left).");
        return;
    }
    g_inService = on;
    if (on) {
        ui_notify("Dispatch: 10-8, in service and available.");
        ui_subtitle("10-8 in service. Callouts enabled.", 4000);
    } else {
        ui_notify("Dispatch: 10-7, out of service.");
        ui_subtitle("10-7 out of service. New callouts paused.", 4000);
    }
}

void police_arrived_on_scene(void)
{
    if (!callout_active()) {
        ui_notify("Dispatch: no active callout.");
        return;
    }
    ui_notify(fmt("Dispatch: 10-23 on scene - %s.", callout_title()));
    ui_subtitle("10-23 arrived on scene.", 3000);
}

void police_request_backup(void)
{
    spawn_backup_unit();
    ui_notify("Dispatch: 10-32, Code 3 backup rolling.");
    ui_subtitle("Backup unit responding with lights and siren.", 4000);
}

void police_request_transport(void)
{
    spawn_service_unit("policet", "s_m_y_cop_01", false);
    ui_notify("Dispatch: 10-15, prisoner transport en route.");
}

void police_request_tow_coroner(void)
{
    spawn_service_unit("towtruck", "s_m_m_trucker_01", false);
    spawn_service_unit("ambulance", "s_m_m_paramedic_01", false);
    ui_notify("Dispatch: tow truck and coroner unit en route.");
}

void police_request_code4(void)
{
    ui_notify("Dispatch: 10-4, Code 4. Situation under control.");
    ui_subtitle("Code 4. Units can clear the scene.", 4000);

    g_inService = true;
    callout_end_code4();
    g_stopState = STOP_NONE;
    if (g_stopBlip != 0) {
        n_remove_blip(g_stopBlip);
        g_stopBlip = 0;
    }

    dismiss_units();
}

void police_clear_dispatch_entities(void)
{
    CleanupCalloutEntities(OWNER_DISPATCH);
    memset(g_units, 0, sizeof(g_units));
}

const char *police_status_text(void)
{
    if (!g_onDuty) {
        return "OFF DUTY";
    }
    if (g_arrestState == ARREST_IN_CAR) {
        return "10-15 PRISONER";
    }
    if (g_stopState != STOP_NONE) {
        return "10-38 TRAFFIC STOP";
    }
    if (callout_active()) {
        return "10-23 ON SCENE";
    }
    return g_inService ? "10-8 IN SERVICE" : "10-7 OUT OF SERVICE";
}

/* ------------------------------------------------------------ spawn units */
static void register_unit(Vehicle veh, Ped cop1, Ped cop2)
{
    for (int i = 0; i < (int)GTA_ARRAY_LEN(g_units); i++) {
        if (g_units[i].vehicle == 0) {
            g_units[i].vehicle = veh;
            g_units[i].cops[0] = cop1;
            g_units[i].cops[1] = cop2;
            g_units[i].copCount = (cop2 != 0) ? 2 : 1;
            g_units[i].exited = false;
            g_units[i].dismissed = false;
            g_units[i].cleanupAt = 0;
            return;
        }
    }
}

static void spawn_patrol_near_player(const char *vehModel, const char *pedModel,
                                     int copCount, bool siren, bool driveToPlayer)
{
    Ped player = n_player_ped_id();
    if (player == 0) {
        return;
    }

    Hash vehHash = n_hash(vehModel);
    if (!load_model(vehHash)) {
        ui_notify(fmt("Model %s not available.", vehModel));
        return;
    }

    Vector3 spawnPos = n_get_offset_in_world(player, 0.0f, -14.0f, 0.0f);
    Vehicle veh = n_create_vehicle(vehHash, spawnPos, n_get_entity_heading(player), true);
    n_release_model(vehHash);
    if (veh == 0) {
        return;
    }

    n_set_entity_mission(veh);
    cleanup_track(CLEANUP_VEHICLE, veh, OWNER_DISPATCH);

    if (siren) {
        n_set_vehicle_siren(veh, true);
        n_set_vehicle_muted_sirens(veh, false);
    }

    Hash pedHash = n_hash(pedModel);
    if (!load_model(pedHash)) {
        return;
    }

    Ped cops[2] = { 0, 0 };
    for (int i = 0; i < copCount && i < 2; i++) {
        Ped cop = n_create_ped(4, pedHash, spawnPos, 0.0f, true);
        if (cop == 0) {
            continue;
        }
        n_set_entity_mission(cop);
        n_give_weapon(cop, n_hash("WEAPON_PISTOL"), 200, true);
        n_set_ped_armour(cop, 100);
        n_set_ped_accuracy(cop, 45);
        cleanup_track(CLEANUP_PED, cop, OWNER_DISPATCH);
        n_set_ped_into_vehicle(cop, veh, i == 0 ? -1 : 0);
        cops[i] = cop;
    }
    n_release_model(pedHash);

    register_unit(veh, cops[0], cops[1]);

    if (driveToPlayer && cops[0] != 0) {
        n_task_drive_to_coord(cops[0], veh, n_get_entity_coords(player), 28.0f, 786603, 8.0f);
    }
}

static void spawn_backup_unit(void)
{
    spawn_patrol_near_player("police2", "s_m_y_cop_01", 2, true, true);
}

static void spawn_service_unit(const char *vehModel, const char *pedModel, bool withSiren)
{
    spawn_patrol_near_player(vehModel, pedModel, 1, withSiren, true);
}

static void dismiss_units(void)
{
    int now = n_game_timer();
    for (int i = 0; i < (int)GTA_ARRAY_LEN(g_units); i++) {
        Unit *unit = &g_units[i];
        if (unit->vehicle == 0 || !n_does_entity_exist(unit->vehicle)) {
            unit->vehicle = 0;
            continue;
        }
        if (unit->dismissed) {
            continue;
        }
        unit->dismissed = true;
        unit->cleanupAt = now + 12000;

        if (unit->cops[0] != 0 && n_does_entity_exist(unit->cops[0])) {
            Vector3 away = n_get_offset_in_world(unit->vehicle, 0.0f, 120.0f, 0.0f);
            n_task_drive_to_coord(unit->cops[0], unit->vehicle, away, 20.0f, 786603, 10.0f);
        }
    }
}

static void units_update(void)
{
    int now = n_game_timer();
    Ped player = n_player_ped_id();
    bool cleanupNeeded = false;

    for (int i = 0; i < (int)GTA_ARRAY_LEN(g_units); i++) {
        Unit *unit = &g_units[i];
        if (unit->vehicle == 0) {
            continue;
        }

        if (!n_does_entity_exist(unit->vehicle)) {
            unit->vehicle = 0;
            continue;
        }

        if (!unit->exited && !unit->dismissed) {
            Vector3 vehPos = n_get_entity_coords(unit->vehicle);
            if (vec_distance(vehPos, player_position()) < 18.0f) {
                for (int c = 0; c < unit->copCount; c++) {
                    if (unit->cops[c] != 0 && n_does_entity_exist(unit->cops[c])) {
                        n_task_leave_vehicle(unit->cops[c], unit->vehicle);
                    }
                }
                unit->exited = true;
            }
        }

        if (unit->dismissed && unit->cleanupAt != 0 && now > unit->cleanupAt) {
            cleanupNeeded = true;
        }
    }

    GTA_UNUSED(player);
    if (cleanupNeeded) {
        CleanupCalloutEntities(OWNER_DISPATCH);
        memset(g_units, 0, sizeof(g_units));
    }
}

static void radio_select(int index)
{
    switch (index) {
        case 0: police_set_in_service(true); break;
        case 1: police_set_in_service(false); break;
        case 2: police_arrived_on_scene(); break;
        case 3: police_request_backup(); break;
        case 4: police_request_transport(); break;
        case 5: police_request_tow_coroner(); break;
        case 6: police_request_code4(); break;
        default: break;
    }
    g_radioOpen = false;
}

/* ======================================================================
 *  UPDATE / RENDER
 * ==================================================================== */
static void police_hotkeys(void)
{
    if (input_pressed(BTN_L1)) {
        police_toggle_lights();
    }
    if (input_pressed(BTN_R3)) {
        police_cycle_siren_tone();
    }
    if (input_pressed(BTN_L3)) {
        police_traffic_stop_try();
    }
    if (input_pressed(BTN_TOUCHPAD)) {
        police_dialogue_try_open();
    }
    if (input_pressed(BTN_DOWN) && !police_dialogue_open()) {
        police_arrest_nearest();
    }
    if (input_pressed(BTN_RIGHT)) {
        if (police_can_load_suspect()) {
            police_load_suspect();
        } else if (station_valid(g_stationIndex)) {
            Vector3 pos = player_position();
            if (vec_distance(pos, g_stations[g_stationIndex].armory) < 3.0f) {
                apply_uniform();
                ui_notify("Armory / wardrobe used.");
            } else {
                ui_notify("Nothing to interact with here.");
            }
        }
    }
    if (input_pressed(BTN_UP)) {
        g_radioOpen = true;
        g_radioSelected = 0;
    }
}

static void update_wanted_lock(void)
{
    if (!g_wantedLock || !g_onDuty) {
        return;
    }
    int now = n_game_timer();
    if (now - g_wantedLockTick < 500) {
        return;
    }
    g_wantedLockTick = now;

    Player player = n_player_id();
    if (player < 0) {
        return;
    }
    n_clear_wanted_level(player);
    n_set_wanted_level(player, 0);
    n_set_wanted_level_now(player);
    n_police_ignore_player(player, true);
}

static void update_siren_hold(void)
{
    if (!g_lightsOn || g_lightVehicle == 0) {
        return;
    }
    int now = n_game_timer();
    if (now - g_sirenTick < 250) {
        return;
    }
    g_sirenTick = now;

    if (n_does_entity_exist(g_lightVehicle)) {
        n_set_vehicle_siren(g_lightVehicle, true);
        n_set_vehicle_muted_sirens(g_lightVehicle, g_sirenMode == 0);
    } else {
        g_lightsOn = false;
        g_lightVehicle = 0;
    }
}

static void draw_duty_markers(void)
{
    if (!g_onDuty || !station_valid(g_stationIndex)) {
        return;
    }

    const Station *station = &g_stations[g_stationIndex];
    Vector3 size = { 1.0f, 1.0f, 1.0f };
    n_draw_marker(1, station->armory, size, 31, 111, 235, 140);
    n_draw_marker(1, station->booking, size, 64, 200, 100, 140);
}

static void build_prompt(void)
{
    if (g_dialogue.open) {
        snprintf(g_prompt, sizeof(g_prompt), "D-Pad up/down: line   X: ask   O: end");
    } else if (g_radioOpen) {
        snprintf(g_prompt, sizeof(g_prompt), "D-Pad up/down: 10-code   X: send   O: close");
    } else if (police_can_load_suspect()) {
        snprintf(g_prompt, sizeof(g_prompt), "D-Pad Right: load suspect into the cruiser");
    } else if (g_arrestState == ARREST_CUFFED) {
        snprintf(g_prompt, sizeof(g_prompt), "Walk to the cruiser, then D-Pad Right");
    } else if (g_stopState == STOP_STOPPED) {
        snprintf(g_prompt, sizeof(g_prompt), "Touchpad: question the driver   D-Pad Down: arrest");
    } else if (g_lightsOn) {
        snprintf(g_prompt, sizeof(g_prompt), "L3: traffic stop   R3: siren tone   Touchpad: question   D-Pad Up: radio");
    } else if (g_onDuty) {
        snprintf(g_prompt, sizeof(g_prompt), "L1: lights   D-Pad Up: radio   Touchpad: question   L3: traffic stop");
    } else {
        snprintf(g_prompt, sizeof(g_prompt), "D-Pad Left: police menu   Go on duty to start patrol");
    }
}

void police_update(bool allowInput)
{
    update_wanted_lock();
    update_siren_hold();
    traffic_stop_update();
    arrest_update();
    units_update();

    if (allowInput) {
        if (g_radioOpen) {
            if (input_pressed(BTN_DOWN)) {
                g_radioSelected = (g_radioSelected + 1) % (int)GTA_ARRAY_LEN(g_radioLabels);
            } else if (input_pressed(BTN_UP)) {
                g_radioSelected = (g_radioSelected + (int)GTA_ARRAY_LEN(g_radioLabels) - 1)
                                  % (int)GTA_ARRAY_LEN(g_radioLabels);
            } else if (input_pressed(BTN_CROSS)) {
                radio_select(g_radioSelected);
            } else if (input_pressed(BTN_CIRCLE)) {
                g_radioOpen = false;
            }
        } else if (g_dialogue.open) {
            dialogue_input();
        } else {
            police_hotkeys();
        }
    }

    draw_duty_markers();
    build_prompt();

    if (g_dialogue.open) {
        dialogue_render();
    }

    if (g_radioOpen) {
        const char *values[7];
        for (int i = 0; i < 7; i++) {
            values[i] = NULL;
        }
        values[0] = g_inService ? "ACTIVE" : NULL;
        values[1] = !g_inService ? "ACTIVE" : NULL;

        ui_draw_list("DISPATCH RADIO", "10-codes", g_radioLabels, values,
                     (int)GTA_ARRAY_LEN(g_radioLabels), g_radioSelected, false);
    }

    ui_draw_prompt(g_prompt);
}
