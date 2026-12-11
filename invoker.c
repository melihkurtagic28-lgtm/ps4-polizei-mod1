/* ==========================================================================
 *  invoker.c  -  GTA V native invoker for a PS4 payload
 * --------------------------------------------------------------------------
 *  How it works:
 *    1. native_init() reads the native registration table address you put in
 *       natives.h (GTA5_NATIVE_TABLE_ADDR).
 *    2. native_begin(hash) finds the handler for that hash in the table.
 *    3. native_push_xxx() adds one 8-byte argument slot.
 *    4. native_call() builds a NativeContext and calls the handler.
 *
 *  Safety rules that keep the PS4 alive:
 *    - No table or no handler  -> the call is skipped and counted.
 *    - NULL / wild handler     -> rejected by an address check.
 *    - More than MAX_ARGS      -> extra pushes are ignored.
 *    - Recursive native_call() -> rejected (a native that calls itself).
 *  A wrong hash or a wrong table gives you a disabled feature and a log line,
 *  not a crash.
 * ========================================================================== */

#include "natives.h"
#include "stdio.h"
#include "stdarg.h"

#define MAX_NATIVE_ARGS   64
#define MAX_RET_SLOTS     16
#define MAX_TABLE_WALK    512

/* --- GTA V script native call context --------------------------------
 *  Field order is the one the game expects. Some builds have a 6th field
 *  (script handler). If your build uses a different layout, adjust here
 *  and nowhere else.
 * -------------------------------------------------------------------- */
typedef struct {
    uint64_t *ret;              /* +0x00  pointer to return storage      */
    uint32_t argCount;          /* +0x08  number of argument slots       */
    uint32_t dataCount;         /* +0x0C  data/vector count, usually 0   */
    uint64_t *args;             /* +0x10  argument slots                 */
    void *scriptHandler;        /* +0x18  unused for a payload           */
} NativeContext;

typedef void (*NativeHandler)(NativeContext *);

static uint64_t g_table = 0;
static NativeHandler g_handler = NULL;
static uint64_t g_hash = 0;
static bool g_ready = false;
static bool g_inCall = false;
static uint32_t g_failCount = 0;
static uint32_t g_lastFailHash = 0;

static uint64_t g_args[MAX_NATIVE_ARGS];
static uint64_t g_ret[MAX_RET_SLOTS];
static uint32_t g_argCount = 0;

/* ----------------------------------------------------------------- reads */
static uint64_t read_u64(uint64_t address)
{
    if (address == 0 || (address & 7u) != 0) {
        return 0;
    }
    return *(volatile uint64_t *)address;
}

/* ---------------------------------------------------------- table lookup */
static NativeHandler table_lookup(uint64_t hash, bool *found)
{
    *found = false;
    if (g_table == 0) {
        return NULL;
    }

    uint32_t bucket = (uint32_t)(hash & (uint64_t)(GTA5_NATIVE_TABLE_BUCKETS - 1u));
    uint64_t reg = read_u64(g_table + (uint64_t)bucket * 8u);
    int walk = 0;

    while (reg != 0 && walk++ < MAX_TABLE_WALK) {
        uint64_t regHash = read_u64(reg + GTA5_NATIVE_REG_HASH);
        if ((uint32_t)regHash == (uint32_t)hash) {
            NativeHandler handler = (NativeHandler)read_u64(reg + GTA5_NATIVE_REG_HANDLER);
            if (handler != NULL && (uint64_t)handler > 0x1000u) {
                *found = true;
                return handler;
            }
            return NULL;
        }
        reg = read_u64(reg + GTA5_NATIVE_REG_NEXT);
    }
    return NULL;
}

/* ----------------------------------------------------------- public init */
void native_set_table(uint64_t address)
{
    g_table = address;
    g_ready = false;
    if (address == 0) {
        return;
    }
    /* Sanity check: bucket 0 must be readable and point into the module. */
    uint64_t first = read_u64(address);
    if (first == 0 || first < 0x400000u) {
        printf("[%s] native table 0x%llX looks invalid (bucket0=0x%llX)\n",
               CONFIG_PAYLOAD_NAME,
               (unsigned long long)address,
               (unsigned long long)first);
        return;
    }
    g_ready = true;
}

bool native_init(void)
{
    g_ready = false;
    g_handler = NULL;
    g_hash = 0;
    g_argCount = 0;
    g_failCount = 0;
    memset(g_args, 0, sizeof(g_args));
    memset(g_ret, 0, sizeof(g_ret));

    if (GTA5_NATIVE_TABLE_ADDR == 0) {
        printf("[%s] WARNING: GTA5_NATIVE_TABLE_ADDR is 0.\n", CONFIG_PAYLOAD_NAME);
        printf("[%s] WARNING: edit natives.h -> CONFIG section 1.1. "
               "All native calls are disabled for now.\n", CONFIG_PAYLOAD_NAME);
        return false;
    }

    native_set_table(GTA5_NATIVE_TABLE_ADDR);

    if (g_ready) {
        printf("[%s] native table ready at 0x%llX (%u buckets)\n",
               CONFIG_PAYLOAD_NAME,
               (unsigned long long)g_table,
               (unsigned int)GTA5_NATIVE_TABLE_BUCKETS);
    }
    return g_ready;
}

bool native_is_ready(void)
{
    return g_ready;
}

void native_shutdown(void)
{
    g_ready = false;
    g_handler = NULL;
    g_hash = 0;
}

uint32_t native_fail_count(void)
{
    return g_failCount;
}

uint64_t native_table_address(void)
{
    return g_table;
}

/* --------------------------------------------------------------- pushing */
void native_begin(uint64_t hash)
{
    g_argCount = 0;
    g_hash = hash;
    g_handler = NULL;

    if (!g_ready || hash == 0) {
        return;
    }

    bool found = false;
    g_handler = table_lookup(hash, &found);
    if (!found) {
        g_failCount++;
        /* Log once per hash so a broken build does not flood the console. */
        if (g_lastFailHash != (uint32_t)hash) {
            g_lastFailHash = (uint32_t)hash;
            printf("[%s] native 0x%08X not found in table\n",
                   CONFIG_PAYLOAD_NAME, (unsigned int)(uint32_t)hash);
        }
    }
}

void native_push_u64(uint64_t value)
{
    if (g_argCount < MAX_NATIVE_ARGS) {
        g_args[g_argCount++] = value;
    }
}

void native_push_int(int32_t value)
{
    native_push_u64((uint64_t)(uint32_t)value);
}

void native_push_bool(bool value)
{
    native_push_u64(value ? 1u : 0u);
}

void native_push_float(float value)
{
    union { float f; uint32_t u; } cast;
    cast.f = value;
    native_push_u64((uint64_t)cast.u);
}

void native_push_str(const char *value)
{
    native_push_u64((uint64_t)(uintptr_t)value);
}

/* ------------------------------------------------------------------ call */
int native_call(void)
{
    if (!g_ready || g_handler == NULL) {
        return 0;
    }
    if (g_inCall) {
        printf("[%s] recursive native call blocked\n", CONFIG_PAYLOAD_NAME);
        return 0;
    }

    NativeContext ctx;
    memset(g_ret, 0, sizeof(g_ret));
    ctx.ret = g_ret;
    ctx.argCount = g_argCount;
    ctx.dataCount = 0;
    ctx.args = g_args;
    ctx.scriptHandler = NULL;

    g_inCall = true;
    g_handler(&ctx);
    g_inCall = false;

    return 1;
}

/* -------------------------------------------------------------- returns */
uint64_t native_ret_u64(void)
{
    return g_ret[0];
}

int32_t native_ret_int(void)
{
    return (int32_t)(uint32_t)g_ret[0];
}

float native_ret_float(void)
{
    union { float f; uint32_t u; } cast;
    cast.u = (uint32_t)g_ret[0];
    return cast.f;
}

Vector3 native_ret_vec3(void)
{
    /* A Vector3 return is 3 packed floats at the start of the return block,
     * not three 8-byte slots. */
    Vector3 out;
    const float *floats = (const float *)g_ret;
    out.x = floats[0];
    out.y = floats[1];
    out.z = floats[2];
    return out;
}

const char *native_ret_str(void)
{
    /* String natives return a pointer to game memory. Reject obvious junk. */
    uint64_t pointer = g_ret[0];
    if (pointer < 0x10000ULL || pointer > 0x00007FFFFFFFFFFFULL) {
        return "";
    }
    return (const char *)(uintptr_t)pointer;
}
