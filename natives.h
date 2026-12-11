/* ==========================================================================
 *  natives.h  -  shared header for PS4_Polizei_Mod
 * --------------------------------------------------------------------------
 *  Contents:
 *    1. CONFIG  - every value that depends on YOUR GTA V PS4 build
 *    2. Native invoker interface
 *    3. GTA V native hashes and typed n_xxx() wrappers
 *    4. Small shared types and module interfaces
 *
 *  >>>  Read section 1 first. The payload cannot call a single native until
 *  >>>  GTA5_NATIVE_TABLE_ADDR holds the address from your own eboot dump.
 * ========================================================================== */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

/* ==========================================================================
 *  1. CONFIG  -  INSERT YOUR GAME VERSION DATA HERE
 * ========================================================================== */

/* ---- 1.1 Native table ---------------------------------------------------
 *  Absolute address of the 256-bucket native registration table inside your
 *  decrypted eboot.bin.  Find the native dispatcher, then read the
 *  "lea/mov reg, [rip+disp]" that loads the bucket array.
 *  If this is 0 or wrong, every native call is rejected safely (logged),
 *  the console does NOT crash.
 * ----------------------------------------------------------------------- */
#define GTA5_NATIVE_TABLE_ADDR          0x0000000000000000ULL   /* <<< EDIT */

/* NativeRegistration layout. Verify on your dump. */
#define GTA5_NATIVE_TABLE_BUCKETS       256u    /* index = hash & 0xFF       */
#define GTA5_NATIVE_REG_NEXT            0x00u   /* NativeRegistration*       */
#define GTA5_NATIVE_REG_HANDLER         0x08u   /* void (*)(NativeContext*)  */
#define GTA5_NATIVE_REG_HASH            0x10u   /* uint32 hash in low half   */

/* ---- 1.2 Raw memory offsets (optional) ---------------------------------
 *  The mod does all gameplay through natives, so these are not required.
 *  They exist for extra patches of your build (examples only - verify!).
 * ----------------------------------------------------------------------- */
#define GTA5_OFF_ENTITY_MODEL           0x20u
#define GTA5_OFF_ENTITY_POSITION        0x30u
#define GTA5_OFF_ENTITY_HEALTH          0x280u
#define GTA5_OFF_VEHICLE_ENGINE_HEALTH  0x8E4u
#define GTA5_OFF_VEHICLE_DOORS_LOCKED   0x9B8u
#define GTA5_OFF_CPED_PLAYER_INFO       0x10A8u

/* ---- 1.3 Game version -------------------------------------------------- */
#define GTA5_GAME_VERSION               1.56
#define GTA5_NATIVE_BUILD               2372   /* PS4 builds 1.38 - 1.57   */

/* ---- 1.4 Tuning -------------------------------------------------------- */
#define CONFIG_PAYLOAD_NAME             "LSPDFR-PS4"
#define CONFIG_PAYLOAD_VERSION          "0.1.0"
#define CONFIG_FRAME_SLEEP_MS           8
#define CONFIG_UNLOAD_HOLD_MS           1500

#define CONFIG_CLEANUP_DISTANCE         300.0f  /* m, forced delete        */
#define CONFIG_CLEANUP_MAX_TRACKED      192
#define CONFIG_CLEANUP_TICK_MS          500

#define CONFIG_CALLOUT_MIN_MS           60000
#define CONFIG_CALLOUT_MAX_MS           180000
#define CONFIG_CALLOUT_ARRIVE_RADIUS    35.0f

#define CONFIG_INTERACT_RADIUS          3.0f    /* m                       */
#define CONFIG_STOP_MAX_RANGE           45.0f   /* m target car            */
#define CONFIG_JAIL_BOOK_RADIUS         14.0f

#define CONFIG_BLIP_SPRITE_CALLOUT      1
#define CONFIG_BLIP_SPRITE_STOLEN       225
#define CONFIG_BLIP_SPRITE_SUSPECT      1

#define CONFIG_COLOUR_ACCENT            0x1F6FEBFFu
#define CONFIG_COLOUR_TEXT              0xF2F4F7FFu
#define CONFIG_COLOUR_TEXT_DIM          0x9AA4B0FFu
#define CONFIG_COLOUR_PANEL             0x0E1216E6u
#define CONFIG_COLOUR_HEADER            0x18222EFFu
#define CONFIG_COLOUR_SELECTED          0x1F6FEBAAu
#define CONFIG_COLOUR_WARN              0xE6A700FFu
#define CONFIG_COLOUR_BAD               0xE5534BFFu

/* ==========================================================================
 *  2. Shared types
 * ========================================================================== */

typedef int32_t  Entity;
typedef int32_t  Ped;
typedef int32_t  Vehicle;
typedef int32_t  Object;
typedef int32_t  Blip;
typedef int32_t  Player;
typedef uint32_t Hash;

typedef struct {
    float x;
    float y;
    float z;
} Vector3;

#define GTA_ARRAY_LEN(a)  (sizeof(a) / sizeof((a)[0]))
#define GTA_UNUSED(v)      ((void)(v))

#define UI_COLOUR(r, g, b, a) \
    (((uint32_t)(r) << 24) | ((uint32_t)(g) << 16) | ((uint32_t)(b) << 8) | (uint32_t)(a))

/* ==========================================================================
 *  3. Native invoker (invoker.c)
 * ========================================================================== */
bool     native_init(void);
void     native_set_table(uint64_t address);
bool     native_is_ready(void);
void     native_shutdown(void);
uint32_t native_fail_count(void);

void     native_begin(uint64_t hash);
void     native_push_u64(uint64_t value);
void     native_push_int(int32_t value);
void     native_push_bool(bool value);
void     native_push_float(float value);
void     native_push_str(const char *value);
int      native_call(void);

uint64_t native_ret_u64(void);
int32_t  native_ret_int(void);
float    native_ret_float(void);
Vector3  native_ret_vec3(void);
const char *native_ret_str(void);

/* ==========================================================================
 *  4. GTA V native hashes  -  PS4 build 2372 (game versions 1.38 - 1.57)
 * --------------------------------------------------------------------------
 *  These hashes are taken from a PS4 build 2372 native dump, the build that
 *  PS4 game version 1.56 runs.  PS4 hashes are not the same as PC hashes.
 *  A hash that your build does not have is skipped safely, so one stale
 *  hash disables one feature, it cannot crash the game.
 * ========================================================================== */
#define NAT_PLAYER_ID                           0x4F8644AF03D0E0D6ULL
#define NAT_PLAYER_PED_ID                       0xD80958FC74E988A6ULL
#define NAT_SET_PLAYER_MODEL                    0x00A1CADD00108836ULL
#define NAT_SET_PLAYER_WANTED_LEVEL             0x39FF19C64EF7DA5BULL
#define NAT_SET_PLAYER_WANTED_LEVEL_NOW         0xE0A7D1E497FFCD6FULL
#define NAT_CLEAR_PLAYER_WANTED_LEVEL           0xB302540597885499ULL
#define NAT_SET_POLICE_IGNORE_PLAYER            0x32C62AA929C2DA6AULL
#define NAT_SET_ENTITY_COORDS                   0x06843DA7060A026BULL
#define NAT_SET_ENTITY_HEADING                  0x8E2530AA8ADA980EULL
#define NAT_GET_ENTITY_COORDS                   0x3FEF770D40960D5AULL
#define NAT_GET_ENTITY_HEADING                  0xE83D4F9BA2A38914ULL
#define NAT_GET_ENTITY_VELOCITY                 0x4805D2B1D8CF94A9ULL
#define NAT_DOES_ENTITY_EXIST                   0x7239B21A38F536BAULL
#define NAT_IS_ENTITY_DEAD                      0x5F9532F3B5CC2551ULL
#define NAT_GET_ENTITY_HEALTH                   0xEEF059FAD016D209ULL
#define NAT_SET_ENTITY_HEALTH                   0x6B76DC1F3AE6E6A3ULL
#define NAT_SET_ENTITY_INVINCIBLE               0x3882114BDE571AD4ULL
#define NAT_SET_ENTITY_AS_MISSION_ENTITY        0xAD738C3085FE7E11ULL
#define NAT_SET_ENTITY_AS_NO_LONGER_NEEDED      0xB736A491E64A32CFULL
#define NAT_FREEZE_ENTITY_POSITION              0x428CA6DBD1094446ULL
#define NAT_GET_ENTITY_MODEL                    0x9F47B058362C84B5ULL
#define NAT_DELETE_PED                          0x9614299DCB53E54BULL
#define NAT_DELETE_VEHICLE                      0xEA386986E786A54FULL
#define NAT_DELETE_OBJECT                       0x539E0AE3E6634B9FULL
#define NAT_REQUEST_MODEL                       0x963D27A58DF860ACULL
#define NAT_HAS_MODEL_LOADED                    0x98A4EB5D89A0C952ULL
#define NAT_SET_MODEL_AS_NO_LONGER_NEEDED       0xE532F5D78798DAABULL
#define NAT_GET_HASH_KEY                        0xD24D37CC275948CCULL
#define NAT_CREATE_VEHICLE                      0xAF35D0D2583051B0ULL
#define NAT_CREATE_PED                          0xD49F9B0955C367DEULL
#define NAT_CREATE_OBJECT                       0x509D5878EB39E842ULL
#define NAT_GET_VEHICLE_PED_IS_IN               0x9A9112A0FE9A4713ULL
#define NAT_IS_PED_IN_ANY_VEHICLE               0x997ABD671D25CA0BULL
#define NAT_SET_PED_INTO_VEHICLE                0xF75B0D629E1C063DULL
#define NAT_TASK_ENTER_VEHICLE                  0xC20E50AA46D09CA8ULL
#define NAT_TASK_LEAVE_VEHICLE                  0xD3DBCE61A490BE02ULL
#define NAT_TASK_VEHICLE_DRIVE_TO_COORD         0xE2A2AA2F659D77A7ULL
#define NAT_TASK_VEHICLE_PARK                   0x0F3E34E968EA374EULL
#define NAT_TASK_GO_TO_COORD_ANY_MEANS          0x5BC448CB78FA3E88ULL
#define NAT_TASK_TURN_PED_TO_FACE_ENTITY        0x5AD23D40115353ACULL
#define NAT_TASK_HANDS_UP                       0xF2EAB31979A7F910ULL
#define NAT_TASK_COMBAT_PED                     0xF166E48407BAC484ULL
#define NAT_TASK_SMART_FLEE_COORD               0x94587F17E9C365D5ULL
#define NAT_TASK_PLAY_ANIM                      0xEA47FE3719165B94ULL
#define NAT_SET_VEHICLE_ENGINE_ON               0x2497C4717C8B881EULL
#define NAT_SET_VEHICLE_LIGHTS                  0x34E710FF01247C5AULL
#define NAT_SET_VEHICLE_SIREN                   0xF4924635A19EB37DULL
#define NAT_SET_VEHICLE_HAS_MUTED_SIRENS        0xD8050E0EB60CF274ULL
#define NAT_SET_VEHICLE_DOORS_LOCKED            0xB664292EAECF7FA6ULL
#define NAT_IS_VEHICLE_SEAT_FREE                0x22AC59A870E6A669ULL
#define NAT_GET_VEHICLE_NUMBER_PLATE_TEXT       0x7CE1CCB9B293020EULL
#define NAT_GET_PED_IN_VEHICLE_SEAT             0xBB40DD2270B65366ULL
#define NAT_ADD_BLIP_FOR_ENTITY                 0x5CDE92C702A8FCE7ULL
#define NAT_ADD_BLIP_FOR_COORD                  0x5A039BB0BCA604B6ULL
#define NAT_REMOVE_BLIP                         0x86A652570E5F25DDULL
#define NAT_SET_BLIP_SPRITE                     0xDF735600A4696DAFULL
#define NAT_SET_BLIP_COLOUR                     0x03D7FB09E75D6B7EULL
#define NAT_SET_BLIP_SCALE                      0xD38744167B2FA257ULL
#define NAT_SET_BLIP_ROUTE                      0x4F7D8A9BFB0B43E9ULL
#define NAT_SET_NEW_WAYPOINT                    0xFE43368D2AA4F2FCULL
/* SET_NOTIFICATION_TEXT_ENTRY / DRAW_NOTIFICATION are the old names of: */
#define NAT_BEGIN_TEXT_COMMAND_THEFEED_POST     0x202709F4C58A0424ULL
#define NAT_END_TEXT_COMMAND_THEFEED_POST_TICKER 0x2ED7843F8F801023ULL
#define NAT_BEGIN_TEXT_COMMAND_DISPLAY_TEXT     0x25FBB336DF1804CBULL
#define NAT_END_TEXT_COMMAND_DISPLAY_TEXT       0xCD015E5BB0D96A57ULL
#define NAT_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME 0x6C188BE134E074AAULL
#define NAT_ADD_TEXT_COMPONENT_INTEGER          0x03B504CF259931BCULL
#define NAT_DRAW_RECT                           0x3A618A217E5154F0ULL
#define NAT_DRAW_MARKER                         0x28477EC23D892089ULL
#define NAT_SET_TEXT_FONT                       0x66E0276CC5F6B9DAULL
#define NAT_SET_TEXT_SCALE                      0x07C837F9A01C34C9ULL
#define NAT_SET_TEXT_COLOUR                     0xBE6B23FFA53FB442ULL
#define NAT_SET_TEXT_CENTRE                     0xC02F4DBFB51D988BULL
#define NAT_SET_TEXT_WRAP                       0x63145D9C883A1A70ULL
#define NAT_SET_TEXT_DROPSHADOW                 0x465C84BC39F1C351ULL
#define NAT_GET_GAME_TIMER                      0x9CD27B0045628463ULL
#define NAT_SET_PED_ACCURACY                    0x7AEFB85C1D49DEB6ULL
#define NAT_GIVE_WEAPON_TO_PED                  0xBF0FD6E56C964FCBULL
#define NAT_SET_CURRENT_PED_WEAPON              0xADF692B254977C0CULL
#define NAT_SET_PED_ARMOUR                      0xCEA04D83135264CCULL
#define NAT_SET_PED_COMBAT_ATTRIBUTES           0x9F7794730795E019ULL
#define NAT_SET_PED_CONFIG_FLAG                 0x1913FE4CBF41C463ULL
#define NAT_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS 0x1899F328B0E12848ULL
#define NAT_GET_CLOSEST_VEHICLE                 0xF73EB622C4F1689BULL
#define NAT_GET_CLOSEST_PED                     0xC33AB876A77F8164ULL

/* ---- Input (PAD namespace) --------------------------------------------- */
#define NAT_IS_CONTROL_PRESSED                  0xF3A21BCD95725A4AULL
#define NAT_IS_CONTROL_JUST_PRESSED             0x580417101DDB492FULL
#define NAT_IS_CONTROL_JUST_RELEASED            0x50F940259D3841E6ULL
#define NAT_IS_CONTROL_RELEASED                 0x648EE3E7F38877DDULL
#define NAT_IS_DISABLED_CONTROL_PRESSED         0xE2587F8CBBD87B1DULL
#define NAT_DISABLE_CONTROL_ACTION              0xFE99B66D079CF6BCULL
#define NAT_SET_INPUT_EXCLUSIVE                 0xEDE476E5EE29EDB1ULL

/* ==========================================================================
 *  5. Typed wrappers
 * ========================================================================== */

static inline Ped n_player_ped_id(void) { native_begin(NAT_PLAYER_PED_ID); native_call(); return (Ped)native_ret_int(); }
static inline Player n_player_id(void) { native_begin(NAT_PLAYER_ID); native_call(); return (Player)native_ret_int(); }

static inline void n_set_player_model(Player p, Hash model) { native_begin(NAT_SET_PLAYER_MODEL); native_push_int(p); native_push_u64(model); native_call(); }
static inline void n_set_wanted_level(Player p, int level) { native_begin(NAT_SET_PLAYER_WANTED_LEVEL); native_push_int(p); native_push_int(level); native_push_bool(true); native_call(); }
static inline void n_set_wanted_level_now(Player p) { native_begin(NAT_SET_PLAYER_WANTED_LEVEL_NOW); native_push_int(p); native_push_bool(true); native_call(); }
static inline void n_clear_wanted_level(Player p) { native_begin(NAT_CLEAR_PLAYER_WANTED_LEVEL); native_push_int(p); native_call(); }
static inline void n_police_ignore_player(Player p, bool ignore) { native_begin(NAT_SET_POLICE_IGNORE_PLAYER); native_push_int(p); native_push_bool(ignore); native_call(); }

static inline void n_set_entity_coords(Entity e, Vector3 v) {
    native_begin(NAT_SET_ENTITY_COORDS);
    native_push_int(e); native_push_float(v.x); native_push_float(v.y); native_push_float(v.z);
    native_push_bool(false); native_push_bool(false); native_push_bool(false); native_push_bool(false);
    native_call();
}
static inline void n_set_entity_heading(Entity e, float heading) { native_begin(NAT_SET_ENTITY_HEADING); native_push_int(e); native_push_float(heading); native_call(); }
static inline Vector3 n_get_entity_coords(Entity e) { native_begin(NAT_GET_ENTITY_COORDS); native_push_int(e); native_push_bool(true); native_call(); return native_ret_vec3(); }
static inline float n_get_entity_heading(Entity e) { native_begin(NAT_GET_ENTITY_HEADING); native_push_int(e); native_call(); return native_ret_float(); }
static inline Vector3 n_get_entity_velocity(Entity e) { native_begin(NAT_GET_ENTITY_VELOCITY); native_push_int(e); native_call(); return native_ret_vec3(); }
static inline bool n_does_entity_exist(Entity e) { native_begin(NAT_DOES_ENTITY_EXIST); native_push_int(e); native_call(); return native_ret_int() != 0; }
static inline bool n_is_entity_dead(Entity e) { native_begin(NAT_IS_ENTITY_DEAD); native_push_int(e); native_call(); return native_ret_int() != 0; }
static inline float n_get_entity_health(Entity e) { native_begin(NAT_GET_ENTITY_HEALTH); native_push_int(e); native_call(); return native_ret_float(); }
static inline void n_set_entity_health(Entity e, float health) { native_begin(NAT_SET_ENTITY_HEALTH); native_push_int(e); native_push_float(health); native_call(); }
static inline void n_set_entity_invincible(Entity e, bool on) { native_begin(NAT_SET_ENTITY_INVINCIBLE); native_push_int(e); native_push_bool(on); native_call(); }
static inline void n_set_entity_mission(Entity e) { native_begin(NAT_SET_ENTITY_AS_MISSION_ENTITY); native_push_int(e); native_push_bool(true); native_push_bool(true); native_call(); }
/* The delete/release natives take a POINTER to the handle, not the value. */
static inline void n_release_entity(Entity e) { native_begin(NAT_SET_ENTITY_AS_NO_LONGER_NEEDED); native_push_u64((uint64_t)(uintptr_t)&e); native_call(); }
static inline void n_freeze_entity(Entity e, bool on) { native_begin(NAT_FREEZE_ENTITY_POSITION); native_push_int(e); native_push_bool(on); native_call(); }
static inline Hash n_get_entity_model(Entity e) { native_begin(NAT_GET_ENTITY_MODEL); native_push_int(e); native_call(); return (Hash)native_ret_int(); }
static inline void n_delete_ped(Ped p) { native_begin(NAT_DELETE_PED); native_push_u64((uint64_t)(uintptr_t)&p); native_call(); }
static inline void n_delete_vehicle(Vehicle v) { native_begin(NAT_DELETE_VEHICLE); native_push_u64((uint64_t)(uintptr_t)&v); native_call(); }
static inline void n_delete_object(Object o) { native_begin(NAT_DELETE_OBJECT); native_push_u64((uint64_t)(uintptr_t)&o); native_call(); }

static inline Hash n_hash(const char *text) { native_begin(NAT_GET_HASH_KEY); native_push_str(text); native_call(); return (Hash)native_ret_int(); }
static inline bool n_has_model_loaded(Hash model) { native_begin(NAT_HAS_MODEL_LOADED); native_push_u64(model); native_call(); return native_ret_int() != 0; }
static inline void n_request_model(Hash model) { native_begin(NAT_REQUEST_MODEL); native_push_u64(model); native_call(); }
static inline void n_release_model(Hash model) { native_begin(NAT_SET_MODEL_AS_NO_LONGER_NEEDED); native_push_u64(model); native_call(); }

static inline Vehicle n_create_vehicle(Hash model, Vector3 pos, float heading, bool mission) {
    native_begin(NAT_CREATE_VEHICLE);
    native_push_u64(model);
    native_push_float(pos.x); native_push_float(pos.y); native_push_float(pos.z);
    native_push_float(heading); native_push_bool(false); native_push_bool(mission); native_push_bool(false);
    native_call();
    return (Vehicle)native_ret_int();
}
static inline Ped n_create_ped(int type, Hash model, Vector3 pos, float heading, bool mission) {
    native_begin(NAT_CREATE_PED);
    native_push_int(type); native_push_u64(model);
    native_push_float(pos.x); native_push_float(pos.y); native_push_float(pos.z);
    native_push_float(heading); native_push_bool(false); native_push_bool(mission);
    native_call();
    return (Ped)native_ret_int();
}

static inline Vehicle n_vehicle_ped_is_in(Ped ped) { native_begin(NAT_GET_VEHICLE_PED_IS_IN); native_push_int(ped); native_push_bool(false); native_call(); return (Vehicle)native_ret_int(); }
static inline bool n_is_ped_in_any_vehicle(Ped ped) { native_begin(NAT_IS_PED_IN_ANY_VEHICLE); native_push_int(ped); native_push_bool(false); native_call(); return native_ret_int() != 0; }
static inline void n_set_ped_into_vehicle(Ped ped, Vehicle veh, int seat) { native_begin(NAT_SET_PED_INTO_VEHICLE); native_push_int(ped); native_push_int(veh); native_push_int(seat); native_call(); }
static inline void n_task_enter_vehicle(Ped ped, Vehicle veh, int seat) {
    native_begin(NAT_TASK_ENTER_VEHICLE);
    native_push_int(ped); native_push_int(veh); native_push_int(-1); native_push_int(seat);
    native_push_float(1.0f); native_push_int(1); native_push_int(0);
    native_call();
}
static inline void n_task_leave_vehicle(Ped ped, Vehicle veh) { native_begin(NAT_TASK_LEAVE_VEHICLE); native_push_int(ped); native_push_int(veh); native_push_int(0); native_call(); }
static inline void n_task_drive_to_coord(Ped driver, Vehicle veh, Vector3 pos, float speed, int style, float stopRange) {
    native_begin(NAT_TASK_VEHICLE_DRIVE_TO_COORD);
    native_push_int(driver); native_push_int(veh);
    native_push_float(pos.x); native_push_float(pos.y); native_push_float(pos.z);
    native_push_float(speed); native_push_int(1); native_push_u64(0);
    native_push_int(style); native_push_float(stopRange); native_push_bool(false);
    native_call();
}
static inline void n_task_park(Ped driver, Vehicle veh, Vector3 pos, float heading, int mode, float radius, bool keepEngine) {
    native_begin(NAT_TASK_VEHICLE_PARK);
    native_push_int(driver); native_push_int(veh);
    native_push_float(pos.x); native_push_float(pos.y); native_push_float(pos.z);
    native_push_float(heading); native_push_int(mode); native_push_float(radius); native_push_bool(keepEngine);
    native_call();
}
static inline void n_task_go_to_coord(Ped ped, Vector3 pos, float speed, bool inVehicle, int walkFlags) {
    /* TASK_GO_TO_COORD_ANY_MEANS(ped, x,y,z, speed, p5, vehicle, p7, walkFlags) */
    native_begin(NAT_TASK_GO_TO_COORD_ANY_MEANS);
    native_push_int(ped);
    native_push_float(pos.x); native_push_float(pos.y); native_push_float(pos.z);
    native_push_float(speed); native_push_int(0);
    native_push_int(0); native_push_bool(inVehicle); native_push_int(walkFlags);
    native_call();
}
static inline void n_task_face_entity(Ped ped, Entity target, int duration) { native_begin(NAT_TASK_TURN_PED_TO_FACE_ENTITY); native_push_int(ped); native_push_int(target); native_push_int(duration); native_call(); }
static inline void n_task_hands_up(Ped ped, int duration) { native_begin(NAT_TASK_HANDS_UP); native_push_int(ped); native_push_int(duration); native_push_bool(false); native_push_bool(true); native_call(); }
static inline void n_task_combat_ped(Ped ped, Ped target, int duration) { native_begin(NAT_TASK_COMBAT_PED); native_push_int(ped); native_push_int(target); native_push_int(duration); native_push_int(0); native_call(); }
static inline void n_task_flee_coord(Ped ped, Vector3 pos, float distance, int time) {
    native_begin(NAT_TASK_SMART_FLEE_COORD);
    native_push_int(ped);
    native_push_float(pos.x); native_push_float(pos.y); native_push_float(pos.z);
    native_push_float(distance); native_push_int(time); native_push_int(0); native_push_int(0);
    native_call();
}
static inline void n_task_play_anim(Ped ped, const char *dict, const char *anim, int duration, int flags) {
    native_begin(NAT_TASK_PLAY_ANIM);
    native_push_int(ped); native_push_str(dict); native_push_str(anim);
    native_push_float(8.0f); native_push_float(-8.0f);
    native_push_int(duration); native_push_int(flags); native_push_float(0.0f);
    native_push_bool(false); native_push_bool(false); native_push_bool(false); native_push_int(0);
    native_call();
}

static inline void n_set_vehicle_engine_on(Vehicle veh, bool on, bool instant) { native_begin(NAT_SET_VEHICLE_ENGINE_ON); native_push_int(veh); native_push_bool(on); native_push_bool(instant); native_push_bool(true); native_call(); }
static inline void n_set_vehicle_lights(Vehicle veh, int state) { native_begin(NAT_SET_VEHICLE_LIGHTS); native_push_int(veh); native_push_int(state); native_call(); }
static inline void n_set_vehicle_siren(Vehicle veh, bool on) { native_begin(NAT_SET_VEHICLE_SIREN); native_push_int(veh); native_push_bool(on); native_call(); }
static inline void n_set_vehicle_muted_sirens(Vehicle veh, bool muted) { native_begin(NAT_SET_VEHICLE_HAS_MUTED_SIRENS); native_push_int(veh); native_push_bool(muted); native_call(); }
static inline void n_set_vehicle_doors_locked(Vehicle veh, int state) { native_begin(NAT_SET_VEHICLE_DOORS_LOCKED); native_push_int(veh); native_push_int(state); native_call(); }
static inline bool n_is_vehicle_seat_free(Vehicle veh, int seat) { native_begin(NAT_IS_VEHICLE_SEAT_FREE); native_push_int(veh); native_push_int(seat); native_push_bool(false); native_call(); return native_ret_int() != 0; }
static inline const char *n_get_vehicle_plate(Vehicle veh) { native_begin(NAT_GET_VEHICLE_NUMBER_PLATE_TEXT); native_push_int(veh); native_call(); return native_ret_str(); }
static inline Ped n_get_ped_in_vehicle_seat(Vehicle veh, int seat) { native_begin(NAT_GET_PED_IN_VEHICLE_SEAT); native_push_int(veh); native_push_int(seat); native_push_bool(false); native_call(); return (Ped)native_ret_int(); }

static inline Blip n_add_blip_for_entity(Entity e) { native_begin(NAT_ADD_BLIP_FOR_ENTITY); native_push_int(e); native_call(); return (Blip)native_ret_int(); }
static inline Blip n_add_blip_for_coord(Vector3 v) { native_begin(NAT_ADD_BLIP_FOR_COORD); native_push_float(v.x); native_push_float(v.y); native_push_float(v.z); native_call(); return (Blip)native_ret_int(); }
static inline void n_remove_blip(Blip blip) { native_begin(NAT_REMOVE_BLIP); native_push_int(blip); native_call(); }
static inline void n_set_blip_sprite(Blip blip, int sprite) { native_begin(NAT_SET_BLIP_SPRITE); native_push_int(blip); native_push_int(sprite); native_call(); }
static inline void n_set_blip_colour(Blip blip, int colour) { native_begin(NAT_SET_BLIP_COLOUR); native_push_int(blip); native_push_int(colour); native_call(); }
static inline void n_set_blip_scale(Blip blip, float scale) { native_begin(NAT_SET_BLIP_SCALE); native_push_int(blip); native_push_float(scale); native_call(); }
static inline void n_set_blip_route(Blip blip, bool on) { native_begin(NAT_SET_BLIP_ROUTE); native_push_int(blip); native_push_bool(on); native_call(); }
static inline void n_set_waypoint(float x, float y) { native_begin(NAT_SET_NEW_WAYPOINT); native_push_float(x); native_push_float(y); native_call(); }

static inline void n_begin_notification(const char *gxt) { native_begin(NAT_BEGIN_TEXT_COMMAND_THEFEED_POST); native_push_str(gxt); native_call(); }
static inline void n_end_notification(bool important, bool brief) { native_begin(NAT_END_TEXT_COMMAND_THEFEED_POST_TICKER); native_push_bool(important); native_push_bool(brief); native_call(); }
static inline void n_begin_text(const char *gxt) { native_begin(NAT_BEGIN_TEXT_COMMAND_DISPLAY_TEXT); native_push_str(gxt); native_call(); }
static inline void n_end_text(float x, float y) { native_begin(NAT_END_TEXT_COMMAND_DISPLAY_TEXT); native_push_float(x); native_push_float(y); native_push_int(0); native_call(); }
static inline void n_add_text_string(const char *text) { native_begin(NAT_ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME); native_push_str(text); native_call(); }
static inline void n_add_text_int(int value) { native_begin(NAT_ADD_TEXT_COMPONENT_INTEGER); native_push_int(value); native_call(); }

static inline void n_draw_rect(float x, float y, float w, float h, int r, int g, int b, int a) {
    native_begin(NAT_DRAW_RECT);
    native_push_float(x); native_push_float(y); native_push_float(w); native_push_float(h);
    native_push_int(r); native_push_int(g); native_push_int(b); native_push_int(a);
    native_call();
}
static inline void n_draw_marker(int type, Vector3 pos, Vector3 size, int r, int g, int b, int a) {
    native_begin(NAT_DRAW_MARKER);
    native_push_int(type);
    native_push_float(pos.x); native_push_float(pos.y); native_push_float(pos.z);
    native_push_float(0.0f); native_push_float(0.0f); native_push_float(0.0f);
    native_push_float(0.0f); native_push_float(0.0f); native_push_float(0.0f);
    native_push_float(size.x); native_push_float(size.y); native_push_float(size.z);
    native_push_int(r); native_push_int(g); native_push_int(b); native_push_int(a);
    native_push_bool(false); native_push_bool(true); native_push_int(2);
    native_push_bool(false); native_push_str(NULL); native_push_str(NULL); native_push_bool(false);
    native_call();
}
static inline void n_set_text_font(int font) { native_begin(NAT_SET_TEXT_FONT); native_push_int(font); native_call(); }
static inline void n_set_text_scale(float sx, float sy) { native_begin(NAT_SET_TEXT_SCALE); native_push_float(sx); native_push_float(sy); native_call(); }
static inline void n_set_text_colour(int r, int g, int b, int a) { native_begin(NAT_SET_TEXT_COLOUR); native_push_int(r); native_push_int(g); native_push_int(b); native_push_int(a); native_call(); }
static inline void n_set_text_centre(bool centre) { native_begin(NAT_SET_TEXT_CENTRE); native_push_bool(centre); native_call(); }
static inline void n_set_text_wrap(float start, float end) { native_begin(NAT_SET_TEXT_WRAP); native_push_float(start); native_push_float(end); native_call(); }
static inline void n_set_text_dropshadow(int distance, int r, int g, int b, int a) { native_begin(NAT_SET_TEXT_DROPSHADOW); native_push_int(distance); native_push_int(r); native_push_int(g); native_push_int(b); native_push_int(a); native_call(); }

static inline int n_game_timer(void) { native_begin(NAT_GET_GAME_TIMER); native_call(); return native_ret_int(); }
static inline void n_set_ped_accuracy(Ped ped, int accuracy) { native_begin(NAT_SET_PED_ACCURACY); native_push_int(ped); native_push_int(accuracy); native_call(); }
static inline void n_give_weapon(Ped ped, Hash weapon, int ammo, bool equip) { native_begin(NAT_GIVE_WEAPON_TO_PED); native_push_int(ped); native_push_u64(weapon); native_push_int(ammo); native_push_bool(equip); native_push_bool(false); native_call(); }
static inline void n_set_current_weapon(Ped ped, Hash weapon, bool equip) { native_begin(NAT_SET_CURRENT_PED_WEAPON); native_push_int(ped); native_push_u64(weapon); native_push_bool(equip); native_call(); }
static inline void n_set_ped_armour(Ped ped, int armour) { native_begin(NAT_SET_PED_ARMOUR); native_push_int(ped); native_push_int(armour); native_call(); }
static inline void n_set_ped_combat_attribute(Ped ped, int attribute, bool on) { native_begin(NAT_SET_PED_COMBAT_ATTRIBUTES); native_push_int(ped); native_push_int(attribute); native_push_bool(on); native_call(); }
static inline void n_set_ped_config_flag(Ped ped, int flag, bool on) { native_begin(NAT_SET_PED_CONFIG_FLAG); native_push_int(ped); native_push_int(flag); native_push_bool(on); native_call(); }
static inline Vector3 n_get_offset_in_world(Entity e, float ox, float oy, float oz) {
    native_begin(NAT_GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS);
    native_push_int(e); native_push_float(ox); native_push_float(oy); native_push_float(oz);
    native_call();
    return native_ret_vec3();
}
static inline Vehicle n_get_closest_vehicle(Vector3 pos, float radius, bool onFoot) {
    /* GET_CLOSEST_VEHICLE(x,y,z, radius, modelHash=0 (any), flags=70) */
    native_begin(NAT_GET_CLOSEST_VEHICLE);
    native_push_float(pos.x); native_push_float(pos.y); native_push_float(pos.z);
    native_push_float(radius); native_push_int(0); native_push_int(70);
    GTA_UNUSED(onFoot);
    native_call();
    return (Vehicle)native_ret_int();
}

static inline Ped n_get_closest_ped(Vector3 pos, float radius) {
    /* GET_CLOSEST_PED writes the ped into an out pointer. Never pass NULL. */
    Ped out = 0;
    native_begin(NAT_GET_CLOSEST_PED);
    native_push_float(pos.x); native_push_float(pos.y); native_push_float(pos.z);
    native_push_float(radius);
    native_push_bool(true); native_push_bool(true);
    native_push_u64((uint64_t)(uintptr_t)&out);
    native_push_bool(true); native_push_bool(true);
    native_push_int(0);
    native_call();
    return out;
}

/* ==========================================================================
 *  6. Controller
 * --------------------------------------------------------------------------
 *  Input comes from the game, not from libScePad.  IS_CONTROL_PRESSED reads
 *  the control table of the running game, so the payload needs no pad
 *  handle, no pad init and no system pad library.
 * ========================================================================== */
#define GTA_CONTROL_PLAYER              0
#define GTA_CONTROL_FRONTEND            2

/* Index numbers from the GTA V control table (gamepad column). */
#define CTRL_JUMP                       22      /* Cross                  */
#define CTRL_ENTER                      23      /* Triangle               */
#define CTRL_ATTACK                     24      /* R2                     */
#define CTRL_AIM                        25      /* L2                     */
#define CTRL_LOOK_BEHIND                26      /* R3                     */
#define CTRL_PHONE                      27      /* D-Pad Up               */
#define CTRL_DUCK                       36      /* L3                     */
#define CTRL_SELECT_WEAPON              37      /* L1                     */
#define CTRL_COVER                      44      /* R1                     */
#define CTRL_RELOAD                     45      /* Circle                 */
#define CTRL_MELEE_BLOCK                143     /* Square                 */
#define CTRL_FRONTEND_PAUSE             199     /* Options                */
#define CTRL_CHARACTER_WHEEL            19      /* D-Pad Down             */
#define CTRL_INTERACTION_MENU           244     /* Touchpad               */
#define CTRL_PREV_WEAPON                261     /* D-Pad Left             */
#define CTRL_NEXT_WEAPON                262     /* D-Pad Right            */

static inline bool n_is_control_pressed(int group, int control)
{
    native_begin(NAT_IS_CONTROL_PRESSED);
    native_push_int(group); native_push_int(control);
    native_call();
    return native_ret_int() != 0;
}
static inline bool n_is_control_just_pressed(int group, int control)
{
    native_begin(NAT_IS_CONTROL_JUST_PRESSED);
    native_push_int(group); native_push_int(control);
    native_call();
    return native_ret_int() != 0;
}
static inline bool n_is_control_just_released(int group, int control)
{
    native_begin(NAT_IS_CONTROL_JUST_RELEASED);
    native_push_int(group); native_push_int(control);
    native_call();
    return native_ret_int() != 0;
}
static inline bool n_is_control_released(int group, int control)
{
    native_begin(NAT_IS_CONTROL_RELEASED);
    native_push_int(group); native_push_int(control);
    native_call();
    return native_ret_int() != 0;
}
static inline bool n_is_disabled_control_pressed(int group, int control)
{
    native_begin(NAT_IS_DISABLED_CONTROL_PRESSED);
    native_push_int(group); native_push_int(control);
    native_call();
    return native_ret_int() != 0;
}
/* DISABLE_CONTROL_ACTION lasts one frame, so call it every frame. */
static inline void n_disable_control_action(int group, int control, bool disable)
{
    native_begin(NAT_DISABLE_CONTROL_ACTION);
    native_push_int(group); native_push_int(control); native_push_bool(disable);
    native_call();
}
static inline void n_set_input_exclusive(int group, int control)
{
    native_begin(NAT_SET_INPUT_EXCLUSIVE);
    native_push_int(group); native_push_int(control);
    native_call();
}

enum {
    BTN_CROSS = 0,
    BTN_CIRCLE,
    BTN_SQUARE,
    BTN_TRIANGLE,
    BTN_UP,
    BTN_DOWN,
    BTN_LEFT,
    BTN_RIGHT,
    BTN_L1,
    BTN_R1,
    BTN_L2,
    BTN_R2,
    BTN_L3,
    BTN_R3,
    BTN_OPTIONS,
    BTN_TOUCHPAD,
    BTN_COUNT
};

void input_update(void);
bool input_down(int button);
bool input_pressed(int button);
bool input_released(int button);
void input_consume(void);

/* ==========================================================================
 *  7. UI (ui.c)
 * ========================================================================== */
void ui_init(void);
void ui_tick(void);
void ui_notify(const char *message);
void ui_subtitle(const char *text, int durationMs);
void ui_draw_text(float x, float y, float scale, uint32_t colour, const char *text, bool centre);
void ui_draw_rect(float x, float y, float w, float h, uint32_t colour);
void ui_draw_list(const char *title, const char *subtitle,
                  const char *const *labels, const char *const *values,
                  int count, int selected, bool rightSide);
void ui_draw_badge(const char *line1, const char *line2);
void ui_draw_prompt(const char *text);
void ui_clear_prompt(void);

/* ==========================================================================
 *  8. Police systems (police_systems.c)
 * ========================================================================== */
void police_init(void);
void police_update(bool allowInput);

bool police_on_duty(void);
int  police_station_count(void);
const char *police_station_name(int index);
void police_go_on_duty(int index);
void police_go_off_duty(void);
void police_equip_kit(void);
void police_spawn_cruiser(void);
void police_lock_wanted(bool lock);

void police_toggle_lights(void);
bool police_lights_on(void);
void police_cycle_siren_tone(void);
const char *police_siren_tone(void);

void police_traffic_stop_try(void);
bool police_traffic_stop_active(void);
void police_traffic_stop_clear(void);

void police_dialogue_try_open(void);
bool police_dialogue_open(void);
void police_dialogue_close(void);

void police_arrest_nearest(void);
void police_load_suspect(void);
bool police_can_load_suspect(void);

void police_set_in_service(bool on);
bool police_in_service(void);
void police_arrived_on_scene(void);
void police_request_backup(void);
void police_request_transport(void);
void police_request_tow_coroner(void);
void police_request_code4(void);
void police_clear_dispatch_entities(void);
const char *police_status_text(void);

/* ==========================================================================
 *  9. Callouts + entity cleanup (callouts.c)
 * ========================================================================== */
enum { CLEANUP_PED = 0, CLEANUP_VEHICLE, CLEANUP_OBJECT, CLEANUP_BLIP };

#define OWNER_DISPATCH  0x1001u

void cleanup_init(void);
void cleanup_reset(void);
void cleanup_track(int kind, int handle, uint32_t owner);
void cleanup_untrack(int handle);
void cleanup_delete(int handle);
void CleanupCalloutEntities(uint32_t owner);   /* requested entry point */
void cleanup_all(void);
void cleanup_tick(void);
int  cleanup_count(void);
uint32_t callout_owner(void);

void callouts_init(void);
void callouts_update(void);
int  callout_count(void);
const char *callout_name(int index);
void callout_start(int index);
void callout_start_random(void);
bool callout_active(void);
const char *callout_title(void);
void callout_end_code4(void);

/* ==========================================================================
 *  10. Small helpers shared by every .c file
 * ========================================================================== */
float vec_distance(Vector3 a, Vector3 b);
float vec_length(Vector3 v);
const char *fmt(const char *format, ...);
int rand_int(int min, int max);
void sleep_ms(unsigned int ms);
