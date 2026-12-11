/* ==========================================================================
 *  callouts.c  -  entity cleanup manager + 15 dynamic callouts
 * --------------------------------------------------------------------------
 *  Cleanup:
 *      Every callout and every dispatch unit registers what it spawns with
 *      cleanup_track(kind, handle, owner).  CleanupCalloutEntities(owner)
 *      deletes all of them: SET_ENTITY_AS_NO_LONGER_NEEDED -> DELETE_*.
 *      cleanup_tick() also removes dead entities and anything that is more
 *      than CONFIG_CLEANUP_DISTANCE from the player, so nothing leaks in
 *      PS4 RAM when you drive away.
 *
 *  Callouts:
 *      callouts_update() starts a random callout when the player is 10-8
 *      and no callout runs.  Each callout sets a GPS waypoint, a blip and
 *      spawns real peds / vehicles at real Los Santos coordinates.
 * ========================================================================== */

#include "natives.h"
#include "stdio.h"
#include "string.h"

/* ======================================================================
 *  ENTITY CLEANUP MANAGER
 * ==================================================================== */
typedef struct {
    int      kind;
    int      handle;
    uint32_t owner;
} TrackedItem;

static TrackedItem g_tracked[CONFIG_CLEANUP_MAX_TRACKED];
static int g_trackedCount = 0;
static int g_cleanupTick = 0;

void cleanup_init(void)
{
    memset(g_tracked, 0, sizeof(g_tracked));
    g_trackedCount = 0;
    g_cleanupTick = 0;
}

int cleanup_count(void)
{
    return g_trackedCount;
}

void cleanup_track(int kind, int handle, uint32_t owner)
{
    if (handle == 0) {
        return;
    }

    for (int i = 0; i < g_trackedCount; i++) {
        if (g_tracked[i].handle == handle) {
            g_tracked[i].owner = owner;
            return;
        }
    }

    if (g_trackedCount >= CONFIG_CLEANUP_MAX_TRACKED) {
        return;
    }

    g_tracked[g_trackedCount].kind = kind;
    g_tracked[g_trackedCount].handle = handle;
    g_tracked[g_trackedCount].owner = owner;
    g_trackedCount++;
}

void cleanup_untrack(int handle)
{
    for (int i = 0; i < g_trackedCount; i++) {
        if (g_tracked[i].handle == handle) {
            g_tracked[i] = g_tracked[g_trackedCount - 1];
            g_trackedCount--;
            return;
        }
    }
}

void cleanup_delete(int handle)
{
    for (int i = 0; i < g_trackedCount; i++) {
        if (g_tracked[i].handle != handle) {
            continue;
        }

        int kind = g_tracked[i].kind;
        g_tracked[i] = g_tracked[g_trackedCount - 1];
        g_trackedCount--;

        switch (kind) {
            case CLEANUP_PED: {
                Ped ped = (Ped)handle;
                if (n_does_entity_exist(ped) && ped != n_player_ped_id()) {
                    n_release_entity(ped);
                    n_delete_ped(ped);
                }
                break;
            }
            case CLEANUP_VEHICLE: {
                Vehicle veh = (Vehicle)handle;
                if (n_does_entity_exist(veh)) {
                    n_release_entity(veh);
                    n_delete_vehicle(veh);
                }
                break;
            }
            case CLEANUP_OBJECT: {
                Object obj = (Object)handle;
                if (n_does_entity_exist(obj)) {
                    n_release_entity(obj);
                    n_delete_object(obj);
                }
                break;
            }
            case CLEANUP_BLIP:
                n_remove_blip((Blip)handle);
                break;
            default:
                break;
        }
        return;
    }
}

void CleanupCalloutEntities(uint32_t owner)
{
    for (int i = g_trackedCount - 1; i >= 0; i--) {
        if (g_tracked[i].owner == owner) {
            cleanup_delete(g_tracked[i].handle);
        }
    }
}

void cleanup_reset(void)
{
    CleanupCalloutEntities(OWNER_DISPATCH);
    if (callout_owner() != 0) {
        CleanupCalloutEntities(callout_owner());
    }
}

void cleanup_all(void)
{
    while (g_trackedCount > 0) {
        cleanup_delete(g_tracked[0].handle);
    }
}

void cleanup_tick(void)
{
    int now = n_game_timer();
    if (now - g_cleanupTick < CONFIG_CLEANUP_TICK_MS) {
        return;
    }
    g_cleanupTick = now;

    Ped player = n_player_ped_id();
    Vector3 playerPos = { 0.0f, 0.0f, 0.0f };
    if (player != 0) {
        playerPos = n_get_entity_coords(player);
    }

    for (int i = g_trackedCount - 1; i >= 0; i--) {
        int kind = g_tracked[i].kind;
        int handle = g_tracked[i].handle;

        if (kind == CLEANUP_BLIP) {
            continue;
        }
        if (handle == player) {
            continue;
        }
        if (!n_does_entity_exist(handle)) {
            cleanup_untrack(handle);
            continue;
        }

        Vector3 entityPos = n_get_entity_coords((Entity)handle);
        if (vec_distance(entityPos, playerPos) > CONFIG_CLEANUP_DISTANCE) {
            cleanup_delete(handle);
        }
    }
}

/* ======================================================================
 *  CALLOUT FRAMEWORK
 * ==================================================================== */
typedef struct {
    const char *name;
    const char *area;
    Vector3     position;
    float       heading;
    int         blipSprite;
    void      (*spawn)(uint32_t owner);
} CalloutDef;

static void callout_bank_robbery(uint32_t owner);
static void callout_store_robbery(uint32_t owner);
static void callout_cash_truck(uint32_t owner);
static void callout_jewelry_hostage(uint32_t owner);
static void callout_gang_shootout(uint32_t owner);
static void callout_armed_threat(uint32_t owner);
static void callout_pursuit(uint32_t owner);
static void callout_wrong_way(uint32_t owner);
static void callout_stolen_vehicle(uint32_t owner);
static void callout_traffic_accident(uint32_t owner);
static void callout_hit_and_run(uint32_t owner);
static void callout_drug_deal(uint32_t owner);
static void callout_burglary(uint32_t owner);
static void callout_bar_fight(uint32_t owner);
static void callout_trespass(uint32_t owner);

static const CalloutDef g_callouts[] = {
    { "Major Bank Robbery (211-B)", "Pacific Standard Bank, Vinewood",
      { 232.7f, 216.4f, 106.4f }, 90.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_bank_robbery },

    { "Armed Store Robbery (211)", "24/7 Store, Strawberry",
      { 24.5f, -1347.2f, 29.4f }, 180.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_store_robbery },

    { "Armored Cash Truck Attack (211-A)", "Downtown Los Santos",
      { 7.4f, -1088.0f, 28.0f }, 90.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_cash_truck },

    { "Jewelry Store Hostage Situation (207)", "Vangelico Jewelry, Vinewood",
      { 243.7f, 224.6f, 106.3f }, 90.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_jewelry_hostage },

    { "Shots Fired / Gang Shootout (10-71)", "Chamberlain Hills",
      { -37.0f, -1740.0f, 29.2f }, 0.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_gang_shootout },

    { "Armed Suspect Threatening Civilians (245)", "Legion Square",
      { 215.6f, -810.4f, 30.2f }, 0.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_armed_threat },

    { "High-Speed Pursuit (10-80)", "Del Perro Freeway",
      { -1180.0f, -450.0f, 32.5f }, 0.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_pursuit },

    { "Wrong-Way Driver / Geisterfahrer (502)", "Great Ocean Highway",
      { -2100.0f, 2900.0f, 32.0f }, 0.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_wrong_way },

    { "Stolen Luxury Vehicle (10-60)", "Little Seoul",
      { -695.0f, -935.0f, 21.5f }, 0.0f, CONFIG_BLIP_SPRITE_STOLEN, callout_stolen_vehicle },

    { "Major Traffic Accident (10-50)", "La Puerta intersection",
      { -292.0f, -1375.0f, 31.5f }, 0.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_traffic_accident },

    { "Hit and Run (20002)", "LSIA approach road",
      { 600.0f, -1800.0f, 25.5f }, 0.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_hit_and_run },

    { "Drug Deal in Progress (10-31)", "Strawberry alleyway",
      { -120.0f, -1620.0f, 28.5f }, 0.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_drug_deal },

    { "Mansion Burglary / Silent Alarm (459)", "Rockford Hills",
      { -820.0f, 175.0f, 68.0f }, 0.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_burglary },

    { "Beach Bar Fight / Intoxication (415)", "Vespucci Beach",
      { -1235.0f, -1490.0f, 4.2f }, 0.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_bar_fight },

    { "Restricted Area Trespassing (10-66)", "LSIA security gates",
      { -1035.0f, -2735.0f, 14.0f }, 0.0f, CONFIG_BLIP_SPRITE_CALLOUT, callout_trespass }
};

#define CALLOUT_COUNT ((int)GTA_ARRAY_LEN(g_callouts))

static bool     g_active = false;
static int      g_activeIndex = -1;
static uint32_t g_activeOwner = 0;
static Blip     g_activeBlip = 0;
static bool     g_arrived = false;
static int      g_nextCalloutAt = 0;
static bool     g_auto = true;

uint32_t callout_owner(void)
{
    return g_active ? g_activeOwner : 0;
}

int callout_count(void)
{
    return CALLOUT_COUNT;
}

const char *callout_name(int index)
{
    if (index < 0 || index >= CALLOUT_COUNT) {
        return "";
    }
    return g_callouts[index].name;
}

bool callout_active(void)
{
    return g_active;
}

const char *callout_title(void)
{
    if (!g_active || g_activeIndex < 0 || g_activeIndex >= CALLOUT_COUNT) {
        return "No active callout";
    }
    return g_callouts[g_activeIndex].name;
}

/* --------------------------------------------------------- spawn helpers */
static Vector3 off(Vector3 base, float x, float y, float z)
{
    Vector3 out;
    out.x = base.x + x;
    out.y = base.y + y;
    out.z = base.z + z;
    return out;
}

static Vector3 player_pos(void)
{
    Ped ped = n_player_ped_id();
    Vector3 zero = { 0.0f, 0.0f, 0.0f };
    if (ped == 0) {
        return zero;
    }
    return n_get_entity_coords(ped);
}

static bool request_model(const char *name)
{
    Hash hash = n_hash(name);
    if (hash == 0) {
        return false;
    }
    n_request_model(hash);
    for (int i = 0; i < 120; i++) {
        if (n_has_model_loaded(hash)) {
            return true;
        }
        sleep_ms(10);
    }
    return n_has_model_loaded(hash);
}

static Vehicle spawn_vehicle_at(const char *model, Vector3 pos, float heading, uint32_t owner)
{
    if (!request_model(model)) {
        return 0;
    }
    Hash hash = n_hash(model);
    Vehicle veh = n_create_vehicle(hash, pos, heading, true);
    n_release_model(hash);

    if (veh == 0) {
        return 0;
    }
    n_set_entity_mission(veh);
    cleanup_track(CLEANUP_VEHICLE, veh, owner);
    return veh;
}

static Ped spawn_ped_at(const char *model, Vector3 pos, float heading, uint32_t owner)
{
    if (!request_model(model)) {
        return 0;
    }
    Hash hash = n_hash(model);
    Ped ped = n_create_ped(4, hash, pos, heading, true);
    n_release_model(hash);

    if (ped == 0) {
        return 0;
    }
    n_set_entity_mission(ped);
    cleanup_track(CLEANUP_PED, ped, owner);
    return ped;
}

static Ped spawn_armed(const char *model, Vector3 pos, float heading,
                       const char *weapon, int accuracy, uint32_t owner)
{
    Ped ped = spawn_ped_at(model, pos, heading, owner);
    if (ped == 0) {
        return 0;
    }
    n_give_weapon(ped, n_hash(weapon), 250, true);
    n_set_ped_accuracy(ped, accuracy);
    n_set_ped_armour(ped, 50);
    n_set_ped_config_flag(ped, 281, true);   /* can attack when armed */
    return ped;
}

static void attack_player(Ped ped)
{
    if (ped == 0) {
        return;
    }
    Ped player = n_player_ped_id();
    if (player != 0) {
        n_task_combat_ped(ped, player, -1);
    }
}

static void flee_from_player(Ped ped)
{
    if (ped == 0) {
        return;
    }
    n_task_flee_coord(ped, player_pos(), 200.0f, -1);
}

static void make_hostage(Ped ped)
{
    if (ped != 0) {
        n_task_hands_up(ped, -1);
    }
}

static Vehicle spawn_driver_vehicle(const char *vehModel, const char *pedModel,
                                    Vector3 pos, float heading, Vector3 driveTo,
                                    float speed, uint32_t owner)
{
    Vehicle veh = spawn_vehicle_at(vehModel, pos, heading, owner);
    if (veh == 0) {
        return 0;
    }
    Ped driver = spawn_ped_at(pedModel, pos, heading, owner);
    if (driver != 0) {
        n_set_ped_into_vehicle(driver, veh, -1);
        n_task_drive_to_coord(driver, veh, driveTo, speed, 786603, 5.0f);
    }
    return veh;
}

static void tag_vehicle_blip(Vehicle veh, int sprite)
{
    if (veh == 0) {
        return;
    }
    Blip blip = n_add_blip_for_entity(veh);
    if (blip != 0) {
        n_set_blip_sprite(blip, sprite);
        n_set_blip_colour(blip, 1);
        n_set_blip_scale(blip, 0.8f);
        cleanup_track(CLEANUP_BLIP, blip, g_activeOwner);
    }
}

/* ======================================================================
 *  15 CALLOUT SPAWNS
 * ==================================================================== */

/* 1. 211-B - heavily armed robbers, armored getaway car */
static void callout_bank_robbery(uint32_t owner)
{
    Vector3 base = { 232.7f, 216.4f, 106.4f };
    spawn_vehicle_at("kuruma2", off(base, -12.0f, 6.0f, 0.0f), 90.0f, owner);

    for (int i = 0; i < 3; i++) {
        Ped robber = spawn_armed("a_m_y_business_01",
                                 off(base, (float)(i * 2) - 2.0f, 3.0f, 0.0f),
                                 180.0f, "WEAPON_CARBINERIFLE", 45, owner);
        attack_player(robber);
    }

    make_hostage(spawn_ped_at("a_f_y_business_01", off(base, 2.5f, 1.5f, 0.0f), 180.0f, owner));
}

/* 2. 211 - armed store robbery with a hostage */
static void callout_store_robbery(uint32_t owner)
{
    Vector3 base = { 24.5f, -1347.2f, 29.4f };
    spawn_vehicle_at("sultan", off(base, 6.0f, 9.0f, 0.0f), 180.0f, owner);

    for (int i = 0; i < 2; i++) {
        Ped robber = spawn_armed("g_m_y_lost_01",
                                 off(base, (float)i * 2.0f - 1.0f, 2.0f, 0.0f),
                                 180.0f, "WEAPON_PISTOL", 40, owner);
        attack_player(robber);
    }

    make_hostage(spawn_ped_at("a_m_y_business_02", off(base, 1.0f, 0.5f, 0.0f), 180.0f, owner));
}

/* 3. 211-A - crew attacking a Gruppe Sechs stockade */
static void callout_cash_truck(uint32_t owner)
{
    Vector3 base = { 7.4f, -1088.0f, 28.0f };
    spawn_vehicle_at("stockade", base, 90.0f, owner);
    spawn_vehicle_at("kuruma", off(base, 8.0f, 5.0f, 0.0f), 90.0f, owner);

    for (int i = 0; i < 2; i++) {
        Ped robber = spawn_armed("a_m_y_business_01",
                                 off(base, (float)i * 3.0f - 1.5f, 3.0f, 0.0f),
                                 0.0f, "WEAPON_CARBINERIFLE", 50, owner);
        attack_player(robber);
    }
}

/* 4. 207 - jewelry store hostage situation */
static void callout_jewelry_hostage(uint32_t owner)
{
    Vector3 base = { 243.7f, 224.6f, 106.3f };
    for (int i = 0; i < 2; i++) {
        Ped robber = spawn_armed("g_m_y_famca_01",
                                 off(base, (float)i * 2.5f - 1.0f, 2.0f, 0.0f),
                                 180.0f, "WEAPON_PISTOL", 42, owner);
        attack_player(robber);
    }
    make_hostage(spawn_ped_at("a_f_y_hipster_01", off(base, -1.0f, 0.5f, 0.0f), 180.0f, owner));
    make_hostage(spawn_ped_at("a_m_y_hipster_01", off(base, 1.5f, 0.5f, 0.0f), 180.0f, owner));
}

/* 5. 10-71 - two rival gangs shooting at each other */
static void callout_gang_shootout(uint32_t owner)
{
    Vector3 base = { -37.0f, -1740.0f, 29.2f };
    Ped ballas[3];
    Ped families[3];

    for (int i = 0; i < 3; i++) {
        ballas[i] = spawn_armed("g_m_y_ballaeast_01",
                                off(base, (float)i * 2.0f - 3.0f, 0.0f, 0.0f),
                                0.0f, "WEAPON_MICROSMG", 35, owner);
        families[i] = spawn_armed("g_m_y_famca_01",
                                  off(base, (float)i * 2.0f - 3.0f, 12.0f, 0.0f),
                                  180.0f, "WEAPON_PISTOL", 35, owner);
    }

    for (int i = 0; i < 3; i++) {
        if (ballas[i] != 0 && families[i] != 0) {
            n_task_combat_ped(ballas[i], families[i], -1);
            n_task_combat_ped(families[i], ballas[i], -1);
        }
    }
}

/* 6. 245 - armed man threatening civilians */
static void callout_armed_threat(uint32_t owner)
{
    Vector3 base = { 215.6f, -810.4f, 30.2f };
    Ped suspect = spawn_armed("a_m_y_musclbeac_01", base, 0.0f,
                              "WEAPON_PUMPSHOTGUN", 40, owner);
    attack_player(suspect);

    for (int i = 0; i < 2; i++) {
        flee_from_player(spawn_ped_at("a_f_y_tourist_01",
                                      off(base, (float)i * 3.0f - 1.5f, -4.0f, 0.0f),
                                      0.0f, owner));
    }
}

/* 7. 10-80 - street racer in a zentorno */
static void callout_pursuit(uint32_t owner)
{
    Vector3 base = { -1180.0f, -450.0f, 32.5f };
    Vector3 away = { -2000.0f, -560.0f, 30.0f };

    Vehicle racer = spawn_driver_vehicle("zentorno", "a_m_y_business_01",
                                         base, 0.0f, away, 45.0f, owner);
    tag_vehicle_blip(racer, 225);
}

/* 8. 502 - wrong-way driver on the Great Ocean Highway */
static void callout_wrong_way(uint32_t owner)
{
    Vector3 base = { -2100.0f, 2900.0f, 32.0f };
    Vector3 away = { -1500.0f, 2400.0f, 30.0f };

    Vehicle car = spawn_driver_vehicle("banshee", "a_m_y_beach_01",
                                       base, 180.0f, away, 42.0f, owner);
    tag_vehicle_blip(car, 225);
}

/* 9. 10-60 - stolen adder flagged by ALPR */
static void callout_stolen_vehicle(uint32_t owner)
{
    Vector3 base = { -695.0f, -935.0f, 21.5f };
    Vector3 away = { -300.0f, -1200.0f, 30.0f };

    Vehicle adder = spawn_driver_vehicle("adder", "a_m_y_business_01",
                                         base, 0.0f, away, 32.0f, owner);
    tag_vehicle_blip(adder, CONFIG_BLIP_SPRITE_STOLEN);
    ui_notify("ALPR: stolen vehicle flagged. Attempt a traffic stop.");
}

/* 10. 10-50 - wrecked cars, injured people, scene security */
static void callout_traffic_accident(uint32_t owner)
{
    Vector3 base = { -292.0f, -1375.0f, 31.5f };

    Vehicle carA = spawn_vehicle_at("sultan", base, 30.0f, owner);
    Vehicle carB = spawn_vehicle_at("buffalo", off(base, 4.0f, -3.0f, 0.0f), 200.0f, owner);

    if (carA != 0) {
        n_set_vehicle_engine_on(carA, false, true);
        n_set_entity_health(carA, 400.0f);
    }
    if (carB != 0) {
        n_set_vehicle_engine_on(carB, false, true);
        n_set_entity_health(carB, 350.0f);
    }

    for (int i = 0; i < 2; i++) {
        Ped injured = spawn_ped_at("a_m_y_business_03",
                                   off(base, (float)i * 2.5f - 1.0f, -1.0f, 0.0f),
                                   0.0f, owner);
        if (injured != 0) {
            n_set_entity_health(injured, 60.0f);
            n_task_play_anim(injured, "random@arrests", "kneeling_arrest_idle", -1, 1);
        }
    }
}

/* 11. 20002 - hit and run, suspect flees in a dominator */
static void callout_hit_and_run(uint32_t owner)
{
    Vector3 base = { 600.0f, -1800.0f, 25.5f };
    Vector3 away = { 900.0f, -2200.0f, 20.0f };

    Vehicle runner = spawn_driver_vehicle("dominator", "a_m_y_business_02",
                                          base, 0.0f, away, 40.0f, owner);
    tag_vehicle_blip(runner, 225);

    Ped victim = spawn_ped_at("a_m_y_business_03", off(base, -3.0f, -2.0f, 0.0f), 0.0f, owner);
    if (victim != 0) {
        n_set_entity_health(victim, 70.0f);
        n_task_play_anim(victim, "random@arrests", "kneeling_arrest_idle", -1, 1);
    }
}

/* 12. 10-31 - armed drug deal in a Strawberry alley */
static void callout_drug_deal(uint32_t owner)
{
    Vector3 base = { -120.0f, -1620.0f, 28.5f };
    spawn_vehicle_at("gresley", off(base, 3.0f, 5.0f, 0.0f), 0.0f, owner);

    for (int i = 0; i < 3; i++) {
        Ped dealer = spawn_armed("g_m_y_ballasout_01",
                                 off(base, (float)i * 1.8f - 1.8f, 0.0f, 0.0f),
                                 0.0f, (i == 0) ? "WEAPON_MICROSMG" : "WEAPON_PISTOL", 38, owner);
        attack_player(dealer);
    }
}

/* 13. 459 - silent alarm at a Rockford Hills mansion */
static void callout_burglary(uint32_t owner)
{
    Vector3 base = { -820.0f, 175.0f, 68.0f };
    spawn_vehicle_at("felon", off(base, 8.0f, -6.0f, 0.0f), 90.0f, owner);

    Ped burglar = spawn_armed("a_m_y_business_01", off(base, 3.0f, 2.0f, 0.0f),
                              0.0f, "WEAPON_PISTOL", 30, owner);
    attack_player(burglar);
}

/* 14. 415 - violent brawl at Vespucci Beach */
static void callout_bar_fight(uint32_t owner)
{
    Vector3 base = { -1235.0f, -1490.0f, 4.2f };
    Ped drunks[4];

    for (int i = 0; i < 4; i++) {
        drunks[i] = spawn_ped_at("a_m_y_beach_02",
                                 off(base, (float)i * 1.6f - 2.4f, 0.0f, 0.0f),
                                 0.0f, owner);
    }

    for (int i = 0; i < 4; i++) {
        for (int j = i + 1; j < 4; j++) {
            if (drunks[i] != 0 && drunks[j] != 0) {
                n_task_combat_ped(drunks[i], drunks[j], -1);
            }
        }
    }
}

/* 15. 10-66 - suspicious person at the LSIA security gate */
static void callout_trespass(uint32_t owner)
{
    Vector3 base = { -1035.0f, -2735.0f, 14.0f };
    Ped suspect = spawn_ped_at("a_m_y_business_02", base, 90.0f, owner);
    if (suspect != 0) {
        n_freeze_entity(suspect, true);   /* loiters until questioned or spooked */
    }
}

/* ======================================================================
 *  CALLOUT LIFECYCLE
 * ==================================================================== */
static int callout_interval(void)
{
    return rand_int(CONFIG_CALLOUT_MIN_MS, CONFIG_CALLOUT_MAX_MS);
}

void callouts_init(void)
{
    g_active = false;
    g_activeIndex = -1;
    g_activeOwner = 0;
    g_activeBlip = 0;
    g_arrived = false;
    g_auto = true;
    g_nextCalloutAt = n_game_timer() + 20000;
}

static void callout_stop_entities(void)
{
    if (g_activeOwner != 0) {
        CleanupCalloutEntities(g_activeOwner);
    }
    if (g_activeBlip != 0) {
        n_remove_blip(g_activeBlip);
        g_activeBlip = 0;
    }
}

void callout_start(int index)
{
    if (index < 0 || index >= CALLOUT_COUNT) {
        return;
    }

    if (g_active) {
        callout_stop_entities();
    }

    const CalloutDef *def = &g_callouts[index];

    g_active = true;
    g_activeIndex = index;
    g_activeOwner = 0x2000u + (uint32_t)index;
    g_arrived = false;

    n_set_waypoint(def->position.x, def->position.y);

    g_activeBlip = n_add_blip_for_coord(def->position);
    if (g_activeBlip != 0) {
        n_set_blip_sprite(g_activeBlip, def->blipSprite);
        n_set_blip_colour(g_activeBlip, 3);
        n_set_blip_scale(g_activeBlip, 1.0f);
        n_set_blip_route(g_activeBlip, true);
        cleanup_track(CLEANUP_BLIP, g_activeBlip, g_activeOwner);
    }

    ui_notify("DISPATCH: new callout.");
    ui_notify(def->name);
    ui_subtitle(def->area, 5000);

    if (def->spawn != NULL) {
        def->spawn(g_activeOwner);
    }

    printf("[%s] callout %d started: %s\n", CONFIG_PAYLOAD_NAME, index, def->name);
}

void callout_start_random(void)
{
    if (g_active) {
        ui_notify("A callout is already active.");
        return;
    }

    int index = rand_int(0, CALLOUT_COUNT - 1);
    if (CALLOUT_COUNT > 1 && index == g_activeIndex) {
        index = (index + 1) % CALLOUT_COUNT;
    }
    callout_start(index);
}

void callout_end_code4(void)
{
    if (!g_active) {
        return;
    }

    ui_notify(fmt("Code 4 on %s. Callout closed.", g_callouts[g_activeIndex].name));

    callout_stop_entities();

    g_active = false;
    g_activeIndex = -1;
    g_activeOwner = 0;
    g_arrived = false;
    g_nextCalloutAt = n_game_timer() + callout_interval();
}

void callouts_update(void)
{
    cleanup_tick();

    int now = n_game_timer();

    if (g_active) {
        if (!g_arrived && g_activeIndex >= 0 && g_activeIndex < CALLOUT_COUNT) {
            if (vec_distance(player_pos(), g_callouts[g_activeIndex].position)
                < CONFIG_CALLOUT_ARRIVE_RADIUS) {
                g_arrived = true;
                ui_notify("Dispatch: 10-23, unit on scene.");
                ui_subtitle("You are on scene. Handle the call.", 4000);
            }
        }
        return;
    }

    if (!g_auto || !police_in_service()) {
        return;
    }

    if (now > g_nextCalloutAt) {
        callout_start_random();
        g_nextCalloutAt = now + callout_interval();
    }
}
