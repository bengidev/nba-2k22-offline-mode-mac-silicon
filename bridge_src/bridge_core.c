#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <ctype.h>
#include <errno.h>

#include "bridge_offsets.h"
#include "bridge_ipc.h"

/* Runtime module & worker state */
static HMODULE g_hModule = NULL;
static HANDLE g_worker_thread = NULL;
static volatile LONG g_stop_requested = 0;

static char g_game_dir[MAX_PATH * 2] = {0};
static char g_bridge_dir[MAX_PATH * 2] = {0};
static char g_log_path[MAX_PATH * 2] = {0};
static char g_cfg_path[MAX_PATH * 2] = {0};
static char g_cmd_path[MAX_PATH * 2] = {0};
static char g_state_path[MAX_PATH * 2] = {0};
static char g_state_tmp_path[MAX_PATH * 2] = {0};
static char g_inv_path[MAX_PATH * 2] = {0};
static char g_anim_inv_path[MAX_PATH * 2] = {0};
static char g_badge_persist_path[MAX_PATH * 2] = {0};
static char g_tattoo_persist_path[MAX_PATH * 2] = {0};
static char g_tattoo_pack_cmd_path[MAX_PATH * 2] = {0};
static char g_tattoo_slots_path[MAX_PATH * 2] = {0};
static char g_tattoo_slots_tmp_path[MAX_PATH * 2] = {0};
static char g_acc_persist_path[MAX_PATH * 2] = {0};
static char g_acc_cmd_path[MAX_PATH * 2] = {0};
static char g_acc_state_path[MAX_PATH * 2] = {0};
static char g_acc_state_tmp_path[MAX_PATH * 2] = {0};
static char g_wardrobe_catalog_path[MAX_PATH * 2] = {0};
static char g_wardrobe_catalog_tmp_path[MAX_PATH * 2] = {0};
static char g_wardrobe_state_path[MAX_PATH * 2] = {0};
static char g_wardrobe_state_tmp_path[MAX_PATH * 2] = {0};
static char g_wardrobe_cmd_path[MAX_PATH * 2] = {0};

static int g_hook_gamemode_ok = 0;
static int g_sig_validate_clothes_ok = 0;
static int g_validate_clothes_bypassed = 0;
static int g_hook_cart_ok = 0;
static int g_hook_anim_sync_ok = 0;
static int g_hook_inv_reset_ok = 0;
static int g_hook_tattoo_provider_ok = 0;
static int g_hook_tattoo_live_ok = 0;
static int g_hook_netmode_ok = 0;
static int g_hook_tkworld_activate_ok = 0;
static int g_hook_tkworld_deactivate_ok = 0;
static int g_sig_deferred_switch_ok = 0;
static int g_hook_prelude_practice_ok = 0;
static int g_hook_story_practice_ok = 0;
static int g_hook_ws_load_ok = 0;
static int g_hook_season_clamp_ok = 0;
static int g_prog_sigs_ok = 0;
static int g_badge_sigs_ok = 0;
static int g_hook_badge_commit_ok = 0;
static int g_sig_mark_ud_dirty_ok = 0;
static volatile LONG g_ud_dirty_req = 0;
static int g_acc_sigs_ok = 0;
static int g_wardrobe_sigs_ok = 0;
static int g_looyh_dinput8_chained = 0;
static int g_looyh_d3d11_present = 0;
static int g_nba2k_hook_loaded = 0;

static int64_t g_last_cmd_seq = 0;
static char g_last_status[768] = "Initializing bridge...";

static BridgeConfig g_cfg = {
    .cutscene_bridge = 1,
    .bypass_validate_clothes = 1,
    .freeze_sp = 0,
    .freeze_sp_val = 9999999U,
    .freeze_vc = 0,
    .freeze_vc_val = 9999999LL,
    .auto_max_badges = 0,
    .offline_store_purchase = 1,
    .offline_practice_fix = 1,
    .max_all_include_ovr = 1,
    .offline_neighborhood_guard = 1,
    .auto_unlock_wardrobe = 1
};

/* Lock-free counters updated in Hook_GameMode_GetMode & Hook_CartUpdateState */
static volatile LONG64 g_hits_dir_story = 0;
static volatile LONG64 g_hits_story_env = 0;
static volatile LONG64 g_hits_director2 = 0;
static volatile LONG64 g_hits_timeline  = 0;
static volatile uintptr_t g_last_cutscene_ra = 0;

static volatile LONG64 g_offline_purchases_ok = 0;
static volatile LONG64 g_offline_items_granted = 0;
static volatile LONG64 g_last_purchase_vc = 0;

/* TK_WORLD & Offline Practice hook counters and transient routing state */
static volatile LONG64 g_tkworld_netmode_forced_offline = 0;
static volatile LONG64 g_practice_routes_fixed = 0;
static volatile LONG g_practice_req_pending = 0;
static volatile LONG64 g_practice_req_tick = 0;
static volatile LONG g_netmode_logged_mask = 0;
static volatile LONG g_netmode_logged_other = 0;
static volatile LONG g_season_last_orig = 0;
static volatile LONG64 g_season_clamped_count = 0;
static volatile LONG g_season_clamp_logged = 0;
static volatile LONG64 g_neighborhood_blocks = 0;
static volatile LONG64 g_story_event_heals = 0;

static volatile LONG g_wardrobe_unlocked_once = 0;
static volatile LONG g_wardrobe_catalog_written = 0;
static volatile LONG g_wardrobe_catalog_force_export = 0;
static volatile LONG g_wardrobe_state_written_once = 0;
static volatile LONG g_wardrobe_wearable_total = 0;
static volatile LONG g_wardrobe_unlocked_count = 0;
static volatile LONG g_wardrobe_user_inv_count = 0;
static volatile LONG g_wardrobe_req_mode = 0; /* 0=idle, 1=unlock+snapshot, 2=snapshot, 3=equip, 4=unequip */
static volatile LONG g_wardrobe_done_seq = 0;
static volatile LONG g_wardrobe_last_ok = 0;
static uint32_t g_wardrobe_req_crc = 0;
static uint32_t g_wardrobe_req_slot_crc = 0;
static int      g_wardrobe_req_closet = -1;
static char     g_wardrobe_result_msg[192] = {0};

static int IsMyPlayerUserDataReady(void);
static void MarkMyPlayerUserDataDirtySafe(void);
static int IsWearableStoreItemPtr(const uint8_t *it, uint32_t *out_crc, uint8_t *out_slot, int *out_is_shoe);
static int UnlockWardrobeOwnedBitsMainThread(void);
static int ExportWardrobeCatalogWorkerThread(void);
static void SnapshotWardrobeEquippedMainThread(void);
static int GetRealGameMode(void);
static uintptr_t GetCareerDataPtr(void);
static void ApplyValidateClothesBypass(int enable);

#define MAX_SAVED_STORE_CRCS 2048
#define MAX_SAVED_ANIM_CRCS  2048
static uint32_t g_saved_store_crcs[MAX_SAVED_STORE_CRCS];
static int g_saved_store_crc_count = 0;
static uint32_t g_saved_anim_crcs[MAX_SAVED_ANIM_CRCS];
static int g_saved_anim_crc_count = 0;
static volatile LONG g_saved_inv_bits_applied = 0;
static volatile LONG g_saved_inv_vec_applied = 0;
static CRITICAL_SECTION g_inv_cs;
static int g_inv_cs_init = 0;

/* Live 3D tattoo compositor state & persistence */
typedef struct TattooSlotRaw {
    uint64_t next;       /* +0x00: linked-list next pointer (0 in flat array) */
    uint64_t reserved08; /* +0x08 */
    uint8_t  pos_x;      /* +0x10 */
    uint8_t  pos_y;      /* +0x11 */
    uint8_t  scale_x;    /* +0x12 */
    uint8_t  scale_y;    /* +0x13 */
    uint32_t rot_zone;   /* +0x14: byte0=rot_u8, bits 24..27=zone(0..6), bits 28..31=style(0..7) */
    uint32_t id_flags;   /* +0x18: bits 0..10=tattoo_id (1..1163, 0=empty) */
    uint32_t pad1c;      /* +0x1c */
} TattooSlotRaw;
_Static_assert(sizeof(TattooSlotRaw) == TATTOO_SLOT_STRIDE, "TattooSlotRaw size mismatch");

typedef struct TattooSlotSpec {
    int   zone;
    int   id;
    float x;
    float y;
    float sx;
    float sy;
    float rot;
    int   style;
} TattooSlotSpec;

typedef void (*FnTattooClear)(void *slot);
typedef void (*FnTattooGetPos)(const void *slot, float *x, float *y);
typedef void (*FnTattooGetRotDeg)(const void *slot, float *deg);
typedef void (*FnTattooGetScale)(const void *slot, float *sx, float *sy);
typedef void (*FnTattooSetPos)(void *slot, float x, float y);
typedef void (*FnTattooSetRotDeg)(void *slot, float deg);
typedef void (*FnTattooSetScale)(void *slot, float sx, float sy);
typedef void (*FnCreateTattooRTs)(void *userdata_override);
typedef void (*FnMarkUserDataDirty)(void *userdata, int dirty);
typedef uint32_t (*FnCompGetFlags)(void *comp);
typedef const void* (*FnProviderGetNext)(void *self, void *player_ri, const void *prev);

static TattooSlotRaw g_live_tattoo_nodes[TATTOO_MAX_SLOTS];
static volatile LONG g_live_tattoo_count = 0;
static volatile LONG g_live_tattoo_part_mask = 0;
static TattooSlotSpec g_saved_tattoos[TATTOO_MAX_SLOTS];
static int g_saved_tattoo_count = 0;
static char g_active_preset[64] = "";
static char g_active_scope[32] = "";
static volatile LONG g_saved_tattoos_applied = 0;
static void *g_custom_provider_vt[18];
static void *g_tattoo_rts[4] = { NULL, NULL, NULL, NULL };
static volatile LONG g_tattoo_rts_ready = 0;
static volatile LONG g_tattoo_rts_attempted = 0;
static volatile LONG64 g_tattoo_live_hits = 0;
static volatile LONG64 g_tattoo_get_next_hits = 0;
static volatile LONG64 g_tattoo_use_live_hits = 0;
static volatile LONG64 g_tattoo_composited_hits = 0;
static volatile LONG   g_tattoo_diag_log_count = 0;
static volatile LONG   g_tattoo_getrt_logged_mask = 0;
static volatile LONG   g_tattoo_composited_logged_mask = 0;
static volatile LONG   g_tattoo_usels_logged_mask = 0;
static volatile LONG   g_tattoo_diag_part = -1;
static volatile LONG   g_tattoo_diag_slots = 0;
static volatile LONG   g_tattoo_diag_tex_nonnull = 0;
static volatile LONG   g_tattoo_diag_tex_ready = 0;
static volatile LONG   g_tattoo_diag_tex0_status = -1;
static volatile LONG   g_tattoo_diag_tex0_res_state = -1;
static volatile LONG   g_tattoo_diag_tex0_arc_ok = 0;
static volatile LONG   g_tattoo_diag_scene_ok = 0;
static volatile LONG   g_tattoo_diag_static_baked_ok = 0;
static CRITICAL_SECTION g_tat_cs;
static int g_tat_cs_init = 0;

/* Logging helper */
static void BridgeLog(const char *fmt, ...) {
    if (!g_log_path[0]) return;
    FILE *f = fopen(g_log_path, "a");
    if (!f) return;

    SYSTEMTIME st;
    GetLocalTime(&st);
    fprintf(f, "[%04u-%02u-%02u %02u:%02u:%02u.%03u] ",
            st.wYear, st.wMonth, st.wDay,
            st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fprintf(f, "\n");
    fclose(f);
}

static uintptr_t g_self_base = 0;
static uintptr_t g_self_end = 0;
static PVOID g_veh_handle = NULL;
static volatile LONG g_crash_logged = 0;

/* VirtualQuery memory safety helpers */
static int IsReadablePtr(uintptr_t addr, size_t len) {
    if (addr < 0x10000ULL || len == 0) return 0;
    uintptr_t cur = addr;
    uintptr_t end = addr + len;
    if (end < cur) return 0;

    while (cur < end) {
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery((LPCVOID)cur, &mbi, sizeof(mbi)) == 0) {
            return 0;
        }
        if (mbi.State != MEM_COMMIT) return 0;
        DWORD prot = mbi.Protect & 0xFFU;
        if ((mbi.Protect & PAGE_GUARD) || (mbi.Protect & PAGE_NOACCESS)) return 0;
        if (prot != PAGE_READONLY &&
            prot != PAGE_READWRITE &&
            prot != PAGE_WRITECOPY &&
            prot != PAGE_EXECUTE_READ &&
            prot != PAGE_EXECUTE_READWRITE &&
            prot != PAGE_EXECUTE_WRITECOPY) {
            return 0;
        }
        uintptr_t region_end = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
        if (region_end <= cur) return 0;
        cur = region_end;
    }
    return 1;
}

static int IsWritablePtr(uintptr_t addr, size_t len) {
    if (addr < 0x10000ULL || len == 0) return 0;
    uintptr_t cur = addr;
    uintptr_t end = addr + len;
    if (end < cur) return 0;

    while (cur < end) {
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery((LPCVOID)cur, &mbi, sizeof(mbi)) == 0) {
            return 0;
        }
        if (mbi.State != MEM_COMMIT) return 0;
        DWORD prot = mbi.Protect & 0xFFU;
        if ((mbi.Protect & PAGE_GUARD) || (mbi.Protect & PAGE_NOACCESS)) return 0;
        if (prot != PAGE_READWRITE &&
            prot != PAGE_WRITECOPY &&
            prot != PAGE_EXECUTE_READWRITE &&
            prot != PAGE_EXECUTE_WRITECOPY) {
            return 0;
        }
        uintptr_t region_end = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
        if (region_end <= cur) return 0;
        cur = region_end;
    }
    return 1;
}

static int SafeReadU64(uintptr_t addr, uint64_t *out) {
    if (!IsReadablePtr(addr, sizeof(uint64_t))) return 0;
    *out = *(const volatile uint64_t*)addr;
    return 1;
}

static int SafeReadU32(uintptr_t addr, uint32_t *out) {
    if (!IsReadablePtr(addr, sizeof(uint32_t))) return 0;
    *out = *(const volatile uint32_t*)addr;
    return 1;
}

static int SafeReadI32(uintptr_t addr, int32_t *out) {
    uint32_t tmp = 0;
    if (!SafeReadU32(addr, &tmp)) return 0;
    *out = (int32_t)tmp;
    return 1;
}

static int SafeReadFloat(uintptr_t addr, float *out) {
    uint32_t tmp = 0;
    if (!SafeReadU32(addr, &tmp)) return 0;
    memcpy(out, &tmp, sizeof(float));
    return 1;
}

static int SafeReadI64(uintptr_t addr, int64_t *out) {
    if (!IsReadablePtr(addr, sizeof(int64_t))) return 0;
    *out = *(const volatile int64_t*)addr;
    return 1;
}

static int SafeReadU16(uintptr_t addr, uint16_t *out) {
    if (!IsReadablePtr(addr, sizeof(uint16_t))) return 0;
    *out = *(const volatile uint16_t*)addr;
    return 1;
}

static int SafeReadU8(uintptr_t addr, uint8_t *out) {
    if (!IsReadablePtr(addr, sizeof(uint8_t))) return 0;
    *out = *(const volatile uint8_t*)addr;
    return 1;
}

static int SafeWriteU32(uintptr_t addr, uint32_t val) {
    if (!IsWritablePtr(addr, sizeof(uint32_t))) return 0;
    *(volatile uint32_t*)addr = val;
    return 1;
}

static int SafeWriteFloat(uintptr_t addr, float val) {
    uint32_t bits = 0;
    memcpy(&bits, &val, sizeof(bits));
    return SafeWriteU32(addr, bits);
}

static int SafeWriteI64(uintptr_t addr, int64_t val) {
    if (!IsWritablePtr(addr, sizeof(int64_t))) return 0;
    *(volatile int64_t*)addr = val;
    return 1;
}

static int SafeWriteU16(uintptr_t addr, uint16_t val) {
    if (!IsWritablePtr(addr, sizeof(uint16_t))) return 0;
    *(volatile uint16_t*)addr = val;
    return 1;
}

static int SafeWriteU8(uintptr_t addr, uint8_t val) {
    if (!IsWritablePtr(addr, sizeof(uint8_t))) return 0;
    *(volatile uint8_t*)addr = val;
    return 1;
}

static void ServiceMainThreadProgressionTasks(int mode);

static void CacheSelfImageBounds(HMODULE mod) {
    uintptr_t base = (uintptr_t)mod;
    if (!base || !IsReadablePtr(base, sizeof(IMAGE_DOS_HEADER))) return;
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER*)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) return;
    uintptr_t nt_addr = base + (uintptr_t)dos->e_lfanew;
    if (!IsReadablePtr(nt_addr, sizeof(IMAGE_NT_HEADERS64))) return;
    const IMAGE_NT_HEADERS64 *nt = (const IMAGE_NT_HEADERS64*)nt_addr;
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    g_self_base = base;
    g_self_end = base + (uintptr_t)nt->OptionalHeader.SizeOfImage;
}

static void FormatCrashAddrTag(uintptr_t addr, char *dst, size_t dst_sz) {
    if (addr >= EXPECTED_IMAGE_BASE && addr < EXPECTED_IMAGE_BASE + 0x06dba000ULL) {
        snprintf(dst, dst_sz, "NBA2K22.exe+0x%llx", (unsigned long long)(addr - EXPECTED_IMAGE_BASE));
    } else if (g_self_base != 0 && addr >= g_self_base && addr < g_self_end) {
        snprintf(dst, dst_sz, "dinput8.dll+0x%llx", (unsigned long long)(addr - g_self_base));
    } else {
        snprintf(dst, dst_sz, "external");
    }
}

static LONG CALLBACK BridgeCrashDiagVEH(PEXCEPTION_POINTERS ep) {
    if (!ep || !ep->ExceptionRecord || !ep->ContextRecord) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    const EXCEPTION_RECORD *er = ep->ExceptionRecord;
    DWORD code = er->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION &&
        code != EXCEPTION_INT_DIVIDE_BY_ZERO &&
        code != EXCEPTION_ILLEGAL_INSTRUCTION &&
        code != EXCEPTION_STACK_OVERFLOW &&
        code != EXCEPTION_PRIV_INSTRUCTION) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    if (InterlockedCompareExchange(&g_crash_logged, 1, 0) != 0) {
        return EXCEPTION_CONTINUE_SEARCH;
    }

    const CONTEXT *ctx = ep->ContextRecord;
    uintptr_t rip = (uintptr_t)ctx->Rip;
    char rva_tag[64];
    FormatCrashAddrTag(rip, rva_tag, sizeof(rva_tag));

    unsigned long long p0 = (er->NumberParameters >= 1) ? (unsigned long long)er->ExceptionInformation[0] : 0ULL;
    unsigned long long p1 = (er->NumberParameters >= 2) ? (unsigned long long)er->ExceptionInformation[1] : 0ULL;
    BridgeLog("CRASH_DIAG exc=0x%08lX rip=0x%llx (%s) tid=%lu nparams=%lu p0=0x%llx p1=0x%llx",
              (unsigned long)code, (unsigned long long)rip, rva_tag,
              (unsigned long)GetCurrentThreadId(), (unsigned long)er->NumberParameters, p0, p1);
    BridgeLog("CRASH_DIAG_REGS rax=0x%llx rbx=0x%llx rcx=0x%llx rdx=0x%llx rsi=0x%llx rdi=0x%llx rbp=0x%llx rsp=0x%llx",
              (unsigned long long)ctx->Rax, (unsigned long long)ctx->Rbx,
              (unsigned long long)ctx->Rcx, (unsigned long long)ctx->Rdx,
              (unsigned long long)ctx->Rsi, (unsigned long long)ctx->Rdi,
              (unsigned long long)ctx->Rbp, (unsigned long long)ctx->Rsp);
    BridgeLog("CRASH_DIAG_REGS2 r8=0x%llx r9=0x%llx r10=0x%llx r11=0x%llx r12=0x%llx r13=0x%llx r14=0x%llx r15=0x%llx",
              (unsigned long long)ctx->R8, (unsigned long long)ctx->R9,
              (unsigned long long)ctx->R10, (unsigned long long)ctx->R11,
              (unsigned long long)ctx->R12, (unsigned long long)ctx->R13,
              (unsigned long long)ctx->R14, (unsigned long long)ctx->R15);

    char stack_line[512] = {0};
    size_t used = 0;
    int hits = 0;
    uintptr_t rsp = (uintptr_t)ctx->Rsp;
    for (size_t off = 0; off <= 0x400U && hits < 12; off += sizeof(uint64_t)) {
        uintptr_t sp_slot = rsp + off;
        if (!IsReadablePtr(sp_slot, sizeof(uint64_t))) break;
        uintptr_t val = (uintptr_t)*(const volatile uint64_t*)sp_slot;
        int in_exe_text = (val >= 0x140001000ULL && val < 0x1421f3800ULL);
        int in_self = (g_self_base != 0 && val >= g_self_base && val < g_self_end);
        if (!in_exe_text && !in_self) continue;
        char tag[64];
        FormatCrashAddrTag(val, tag, sizeof(tag));
        int n = snprintf(stack_line + used, sizeof(stack_line) - used,
                         "%s[+0x%zx]=%s", hits ? " " : "", off, tag);
        if (n <= 0 || (size_t)n >= sizeof(stack_line) - used) break;
        used += (size_t)n;
        hits++;
    }
    BridgeLog("CRASH_DIAG_STACK %s", stack_line[0] ? stack_line : "(none)");
    return EXCEPTION_CONTINUE_SEARCH;
}

/* Hook_GameMode_GetMode:
 * Intercepts 0x140ede630. Reads real mode from [0x14632b470]+4.
 * If real mode == CAREEROFFLINE (4) and cutscene_bridge is enabled,
 * returns MYCAREER (3) strictly when called from the verified cutscene subsystems.
 */
__attribute__((noinline))
static int Hook_GameMode_GetMode(void) {
    uint64_t mgr = *(const volatile uint64_t*)ADDR_PTR_GAMEMODE_MGR;
    int mode = mgr ? *(const volatile int*)(uintptr_t)(mgr + OFF_GAMEMODE_CURRENT) : 0;

    if ((g_prog_sigs_ok || g_badge_sigs_ok || g_hook_badge_commit_ok ||
         g_sig_mark_ud_dirty_ok || g_acc_sigs_ok ||
         g_wardrobe_sigs_ok || g_cfg.offline_neighborhood_guard) &&
        (mode == GAMEMODE_MYCAREER || mode == GAMEMODE_CAREEROFFLINE)) {
        ServiceMainThreadProgressionTasks(mode);
    }

    if (mode == GAMEMODE_CAREEROFFLINE && g_cfg.cutscene_bridge) {
        uintptr_t ra = (uintptr_t)__builtin_return_address(0);
        int subsys = IsCutsceneCaller(ra);
        if (subsys != CS_SUBSYS_NONE) {
            g_last_cutscene_ra = ra;
            switch (subsys) {
                case CS_SUBSYS_DIR_STORY: InterlockedIncrement64(&g_hits_dir_story); break;
                case CS_SUBSYS_STORY_ENV: InterlockedIncrement64(&g_hits_story_env); break;
                case CS_SUBSYS_DIRECTOR2: InterlockedIncrement64(&g_hits_director2); break;
                case CS_SUBSYS_TIMELINE:  InterlockedIncrement64(&g_hits_timeline);  break;
                default: break;
            }
            return GAMEMODE_MYCAREER;
        }
    }
    return mode;
}

static int InstallGameModeHook(void) {
    if (!IsReadablePtr(ADDR_GAMEMODE_GETMODE, 16)) {
        BridgeLog("ERROR: ADDR_GAMEMODE_GETMODE not readable");
        return 0;
    }
    if (memcmp((const void*)ADDR_GAMEMODE_GETMODE, SIG_GAMEMODE_GETMODE, SIG_GAMEMODE_GETMODE_LEN) != 0) {
        BridgeLog("ERROR: GameMode_GetMode signature mismatch — refusing hook");
        return 0;
    }

    uint8_t patch[14];
    /* FF 25 00 00 00 00 <64-bit target> */
    patch[0] = 0xFF;
    patch[1] = 0x25;
    patch[2] = 0x00;
    patch[3] = 0x00;
    patch[4] = 0x00;
    patch[5] = 0x00;
    uint64_t target = (uint64_t)(uintptr_t)&Hook_GameMode_GetMode;
    memcpy(&patch[6], &target, sizeof(uint64_t));

    DWORD old_prot = 0;
    if (!VirtualProtect((LPVOID)ADDR_GAMEMODE_GETMODE, 16, PAGE_EXECUTE_READWRITE, &old_prot)) {
        BridgeLog("ERROR: VirtualProtect failed for GameMode_GetMode (%lu)", GetLastError());
        return 0;
    }
    memcpy((void*)ADDR_GAMEMODE_GETMODE, patch, sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(), (LPCVOID)ADDR_GAMEMODE_GETMODE, sizeof(patch));
    VirtualProtect((LPVOID)ADDR_GAMEMODE_GETMODE, 16, old_prot, &old_prot);

    BridgeLog("OK: Hooked GameMode_GetMode (0x%llx) -> %p",
              (unsigned long long)ADDR_GAMEMODE_GETMODE, (void*)&Hook_GameMode_GetMode);
    return 1;
}

static int VerifyValidateClothes(void) {
    if (!IsReadablePtr(ADDR_VALIDATE_CLOTHES, SIG_VALIDATE_CLOTHES_LEN)) {
        BridgeLog("ERROR: ValidateClothes not readable");
        return 0;
    }
    const uint8_t *p = (const uint8_t*)ADDR_VALIDATE_CLOTHES;
    /* Allow either intact byte 0 (0x48) or already patched ret (0xC3) + matching tail */
    if ((p[0] == SIG_VALIDATE_CLOTHES[0] || p[0] == 0xC3) &&
        memcmp(p + 1, SIG_VALIDATE_CLOTHES + 1, SIG_VALIDATE_CLOTHES_LEN - 1) == 0) {
        BridgeLog("OK: Verified ValidateClothes signature at 0x%llx",
                  (unsigned long long)ADDR_VALIDATE_CLOTHES);
        return 1;
    }
    BridgeLog("ERROR: ValidateClothes signature mismatch");
    return 0;
}

static void ApplyValidateClothesBypass(int enable) {
    if (!g_sig_validate_clothes_ok) return;
    uint8_t desired = enable ? 0xC3 : SIG_VALIDATE_CLOTHES[0];
    uint8_t cur = *(const volatile uint8_t*)ADDR_VALIDATE_CLOTHES;
    if (cur == desired) {
        g_validate_clothes_bypassed = enable ? 1 : 0;
        return;
    }
    DWORD old_prot = 0;
    if (!VirtualProtect((LPVOID)ADDR_VALIDATE_CLOTHES, 1, PAGE_EXECUTE_READWRITE, &old_prot)) {
        BridgeLog("ERROR: VirtualProtect failed for ValidateClothes (%lu)", GetLastError());
        return;
    }
    *(volatile uint8_t*)ADDR_VALIDATE_CLOTHES = desired;
    FlushInstructionCache(GetCurrentProcess(), (LPCVOID)ADDR_VALIDATE_CLOTHES, 1);
    VirtualProtect((LPVOID)ADDR_VALIDATE_CLOTHES, 1, old_prot, &old_prot);
    g_validate_clothes_bypassed = enable ? 1 : 0;
    BridgeLog("ValidateClothes bypass -> %s", g_validate_clothes_bypassed ? "ENABLED" : "DISABLED");
}

/* Offline Store Cart purchase structs & helpers (exact layout verified in 0x1413de260 & 0x1413d7360) */
typedef struct PurchasedItemEntry {
    uint32_t kind;
    uint32_t crc;
    uint64_t instance_id;
    uint64_t meta;
    uint32_t extra;
    uint32_t pad;
} PurchasedItemEntry;

typedef struct PurchasedItemsResult {
    PurchasedItemEntry entries[CART_MAX_ITEMS];
    int32_t count;
    int32_t pad;
} PurchasedItemsResult;

typedef struct PurchasedAttrEntry {
    uint32_t attr_crc;
    uint32_t pad0;
    uint64_t from_level;
    uint64_t to_level;
    uint32_t has_update;
    uint32_t pad1;
} PurchasedAttrEntry;

_Static_assert(sizeof(PurchasedItemEntry) == 0x20, "PurchasedItemEntry size mismatch");
_Static_assert(sizeof(PurchasedItemsResult) == 0xc88, "PurchasedItemsResult size mismatch");
_Static_assert(sizeof(PurchasedAttrEntry) == 0x20, "PurchasedAttrEntry size mismatch");

typedef void (*FnCartUpdateState)(void *cart_ui);
typedef void (*FnOnCartPurchaseComplete)(int status, const PurchasedItemsResult *items_res, const PurchasedAttrEntry *attr_res);
typedef int  (*FnCartGetTotalVC)(void *cart_ui);
typedef void (*FnSetCurrencyAndNotify)(int64_t amount, int index);
typedef int  (*FnGetAttrLevel)(int attr_idx);
typedef void* (*FnFindOnlineStoreItemByCrc)(uint32_t crc);
typedef void* (*FnVecAppendSlot)(void *vec, int cur_count, int add_count, int elem_size, int align, int zero_flag, uint32_t tag_crc, uint32_t line);
typedef void  (*FnClearAllAnimOwned)(void);
typedef int   (*FnGrantAnim)(uint32_t crc);
typedef void  (*FnSetAnimOwnedFlag)(void *ctx, uint32_t crc);
typedef void  (*FnResetUserInventory)(void);

static FnCartUpdateState g_orig_cart_update = NULL;
static void *g_cart_trampoline = NULL;
static FnClearAllAnimOwned g_orig_clear_all_anim_owned = NULL;
static void *g_anim_sync_trampoline = NULL;
static FnResetUserInventory g_orig_reset_user_inv = NULL;
static void *g_inv_reset_trampoline = NULL;

static void LoadSavedCrcFile(const char *path, const char *filename, const char *kind,
                             uint32_t *dst, int *count, int max_count) {
    if (!path || !path[0]) return;
    FILE *f = fopen(path, "r");
    if (!f) return;

    if (g_inv_cs_init) EnterCriticalSection(&g_inv_cs);
    *count = 0;
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == '\r' || *p == '\n' || *p == '#') continue;
        errno = 0;
        char *endp = NULL;
        unsigned long val = strtoul(p, &endp, 0);
        if (errno != 0 || endp == p || val == 0UL) continue;
        uint32_t crc = (uint32_t)val;
        int exists = 0;
        for (int i = 0; i < *count; i++) {
            if (dst[i] == crc) {
                exists = 1;
                break;
            }
        }
        if (!exists && *count < max_count) {
            dst[(*count)++] = crc;
        }
    }
    int loaded = *count;
    if (g_inv_cs_init) LeaveCriticalSection(&g_inv_cs);
    fclose(f);
    if (loaded > 0) {
        BridgeLog("Loaded %d offline %s CRC(s) from %s", loaded, kind, filename);
    }
}

static void RecordSavedCrc(const char *path, uint32_t *arr, int *count, int max_count, uint32_t crc) {
    if (crc == 0 || !path || !path[0]) return;
    if (g_inv_cs_init) EnterCriticalSection(&g_inv_cs);

    int exists = 0;
    for (int i = 0; i < *count; i++) {
        if (arr[i] == crc) {
            exists = 1;
            break;
        }
    }
    if (!exists && *count < max_count) {
        arr[(*count)++] = crc;
        char tmp[MAX_PATH * 2 + 16];
        snprintf(tmp, sizeof(tmp), "%s.tmp", path);
        FILE *f = fopen(tmp, "wb");
        if (f) {
            for (int i = 0; i < *count; i++) {
                fprintf(f, "0x%08X\n", (unsigned)arr[i]);
            }
            fclose(f);
            MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING);
        }
    }

    if (g_inv_cs_init) LeaveCriticalSection(&g_inv_cs);
}

static void LoadOfflineInventory(void) {
    LoadSavedCrcFile(g_inv_path, "offline_inventory.txt", "store",
                     g_saved_store_crcs, &g_saved_store_crc_count, MAX_SAVED_STORE_CRCS);
}

static void RecordOfflineStoreCrc(uint32_t crc) {
    RecordSavedCrc(g_inv_path, g_saved_store_crcs, &g_saved_store_crc_count, MAX_SAVED_STORE_CRCS, crc);
}

static void LoadOfflineAnimations(void) {
    LoadSavedCrcFile(g_anim_inv_path, "offline_animations.txt", "animation",
                     g_saved_anim_crcs, &g_saved_anim_crc_count, MAX_SAVED_ANIM_CRCS);
}

static void RecordOfflineAnimCrc(uint32_t crc) {
    RecordSavedCrc(g_anim_inv_path, g_saved_anim_crcs, &g_saved_anim_crc_count, MAX_SAVED_ANIM_CRCS, crc);
}

static int GrantOnlineStoreItemMainThread(uint32_t crc, int qty) {
    if (crc == 0) return 0;

    uint32_t db_count = 0;
    uint64_t db_table = 0;
    if (!SafeReadU32(ADDR_STORE_DB_COUNT, &db_count) || (int32_t)db_count <= 0) return 0;
    if (!SafeReadU64(ADDR_STORE_DB_TABLE, &db_table) || db_table == 0) return 0;

    void *item = ((FnFindOnlineStoreItemByCrc)ADDR_FIND_STORE_ITEM_BY_CRC)(crc);
    if (!item || !IsWritablePtr((uintptr_t)item + OFF_STORE_ITEM_OWNED_FLAGS, sizeof(uint32_t))) {
        return 0;
    }

    uint32_t flags = *(const volatile uint32_t*)((const uint8_t*)item + OFF_STORE_ITEM_OWNED_FLAGS);
    uint32_t cur_owned = (flags >> 25) & 0x7FU;
    uint32_t new_owned = cur_owned;
    if (qty > 0) {
        new_owned = cur_owned + (uint32_t)qty;
        if (new_owned == 0U) new_owned = 1U;
    } else if (cur_owned == 0U) {
        new_owned = 1U;
    }
    if (new_owned > 127U) new_owned = 127U;
    *(volatile uint32_t*)((uint8_t*)item + OFF_STORE_ITEM_OWNED_FLAGS) =
        (flags & 0x01FFFFFFU) | (new_owned << 25);

    uint64_t vec_ptr = 0;
    if (SafeReadU64(ADDR_PTR_USER_INVENTORY, &vec_ptr) && vec_ptr != 0 &&
        IsWritablePtr((uintptr_t)vec_ptr, 0x18)) {
        int32_t vcount = *(const volatile int32_t*)(uintptr_t)vec_ptr;
        uint64_t vdata = *(const volatile uint64_t*)((uintptr_t)vec_ptr + 8);
        int already = 0;
        if (vcount > 0 && vdata != 0 &&
            IsReadablePtr((uintptr_t)vdata, (size_t)vcount * sizeof(void*))) {
            void * const *arr = (void * const *)(uintptr_t)vdata;
            for (int32_t i = 0; i < vcount; i++) {
                if (arr[i] == item) {
                    already = 1;
                    break;
                }
            }
        }
        if (!already && vcount >= 0) {
            void *slot = ((FnVecAppendSlot)ADDR_VEC_APPEND_SLOT)(
                (void*)(uintptr_t)vec_ptr, vcount, 1, 8, 8, 0, 0xadb568dfU, 0x5cU);
            if (slot && IsWritablePtr((uintptr_t)slot, sizeof(void*))) {
                *(void * volatile *)slot = item;
            }
        }
    }
    return 1;
}

static void ApplySavedInventoryOwnedBitsSafe(void) {
    if (InterlockedCompareExchange(&g_saved_inv_bits_applied, 0, 0) != 0) return;

    uint32_t item_count_u32 = 0;
    uint64_t item_array = 0;
    if (!SafeReadU32(ADDR_STORE_ITEM_COUNT, &item_count_u32)) return;
    int32_t item_count = (int32_t)item_count_u32;
    if (item_count <= 0 || item_count > 200000) return;
    if (!SafeReadU64(ADDR_STORE_ITEM_ARRAY, &item_array) || item_array == 0) return;

    size_t total_bytes = (size_t)item_count * STORE_ITEM_STRIDE;
    if (!IsReadablePtr((uintptr_t)item_array, total_bytes)) return;

    uint32_t local_crcs[MAX_SAVED_STORE_CRCS];
    int local_count = 0;
    if (g_inv_cs_init) EnterCriticalSection(&g_inv_cs);
    local_count = g_saved_store_crc_count;
    if (local_count > MAX_SAVED_STORE_CRCS) local_count = MAX_SAVED_STORE_CRCS;
    if (local_count > 0) {
        memcpy(local_crcs, g_saved_store_crcs, (size_t)local_count * sizeof(uint32_t));
    }
    if (g_inv_cs_init) LeaveCriticalSection(&g_inv_cs);

    if (local_count <= 0) {
        InterlockedExchange(&g_saved_inv_bits_applied, 1);
        return;
    }

    int applied = 0;
    for (int32_t idx = 0; idx < item_count; idx++) {
        uintptr_t item_addr = (uintptr_t)item_array + (size_t)idx * STORE_ITEM_STRIDE;
        uint32_t crc = *(const volatile uint32_t*)(item_addr + OFF_STORE_ITEM_CRC);
        if (crc == 0) continue;
        int matched = 0;
        for (int j = 0; j < local_count; j++) {
            if (local_crcs[j] == crc) {
                matched = 1;
                break;
            }
        }
        if (matched && IsWritablePtr(item_addr + OFF_STORE_ITEM_OWNED_FLAGS, sizeof(uint32_t))) {
            uint32_t flags = *(const volatile uint32_t*)(item_addr + OFF_STORE_ITEM_OWNED_FLAGS);
            if (((flags >> 25) & 0x7FU) == 0U) {
                *(volatile uint32_t*)(item_addr + OFF_STORE_ITEM_OWNED_FLAGS) =
                    (flags & 0x01FFFFFFU) | (1U << 25);
            }
            applied++;
        }
    }

    InterlockedExchange(&g_saved_inv_bits_applied, 1);
    BridgeLog("Applied saved offline ownership bits for %d store item(s)", applied);
}

static void RehydrateUserInventoryVectorMainThread(void) {
    if (InterlockedCompareExchange(&g_saved_inv_vec_applied, 0, 0) != 0) return;

    uint32_t db_count = 0;
    uint64_t db_table = 0;
    uint64_t vec_ptr = 0;
    if (!SafeReadU32(ADDR_STORE_DB_COUNT, &db_count) || (int32_t)db_count <= 0) return;
    if (!SafeReadU64(ADDR_STORE_DB_TABLE, &db_table) || db_table == 0) return;
    if (!SafeReadU64(ADDR_PTR_USER_INVENTORY, &vec_ptr) || vec_ptr == 0) return;

    uint32_t local_crcs[MAX_SAVED_STORE_CRCS];
    int local_count = 0;
    if (g_inv_cs_init) EnterCriticalSection(&g_inv_cs);
    local_count = g_saved_store_crc_count;
    if (local_count > MAX_SAVED_STORE_CRCS) local_count = MAX_SAVED_STORE_CRCS;
    if (local_count > 0) {
        memcpy(local_crcs, g_saved_store_crcs, (size_t)local_count * sizeof(uint32_t));
    }
    if (g_inv_cs_init) LeaveCriticalSection(&g_inv_cs);

    if (local_count <= 0) {
        InterlockedExchange(&g_saved_inv_vec_applied, 1);
        return;
    }

    int synced = 0;
    for (int i = 0; i < local_count; i++) {
        if (GrantOnlineStoreItemMainThread(local_crcs[i], 0)) {
            synced++;
        }
    }
    InterlockedExchange(&g_saved_inv_vec_applied, 1);
    BridgeLog("Rehydrated %d saved store item(s) into UserInventory vector", synced);
}

static void ReapplySavedAnimationsMainThread(void) {
    uint64_t cd = 0;
    if (!SafeReadU64(ADDR_PTR_CAREER_DATA, &cd) || cd == 0) return;

    uint32_t local_crcs[MAX_SAVED_ANIM_CRCS];
    int local_count = 0;
    if (g_inv_cs_init) EnterCriticalSection(&g_inv_cs);
    local_count = g_saved_anim_crc_count;
    if (local_count > MAX_SAVED_ANIM_CRCS) local_count = MAX_SAVED_ANIM_CRCS;
    if (local_count > 0) {
        memcpy(local_crcs, g_saved_anim_crcs, (size_t)local_count * sizeof(uint32_t));
    }
    if (g_inv_cs_init) LeaveCriticalSection(&g_inv_cs);

    if (local_count <= 0) return;

    int applied = 0;
    for (int i = 0; i < local_count; i++) {
        if (((FnGrantAnim)ADDR_GRANT_ANIM)(local_crcs[i]) != 0) {
            applied++;
        }
        ((FnSetAnimOwnedFlag)ADDR_SET_ANIM_OWNED_FLAG)((void*)ADDR_ANIM_OWNED_CTX, local_crcs[i]);
    }
    BridgeLog("Reapplied %d/%d saved offline animation(s) into CAREERMODE_DATA", applied, local_count);
}

__attribute__((noinline))
static void Hook_ClearAllAnimOwned(void) {
    g_orig_clear_all_anim_owned();
    if (g_cfg.offline_store_purchase && g_saved_anim_crc_count > 0) {
        ReapplySavedAnimationsMainThread();
    }
}

__attribute__((noinline))
static void Hook_ResetUserInventoryVector(void) {
    g_orig_reset_user_inv();
    if (g_cfg.offline_store_purchase && g_saved_store_crc_count > 0) {
        InterlockedExchange(&g_saved_inv_vec_applied, 0);
        RehydrateUserInventoryVectorMainThread();
    }
}

__attribute__((noinline))
static void Hook_CartUpdateState(void *cart_ui) {
    if (g_cfg.offline_store_purchase &&
        g_saved_store_crc_count > 0 &&
        InterlockedCompareExchange(&g_saved_inv_vec_applied, 0, 0) == 0) {
        RehydrateUserInventoryVectorMainThread();
    }

    int state = *(const volatile int*)((const uint8_t*)cart_ui + OFF_CART_UI_STATE);
    if (!g_cfg.offline_store_purchase || state != 2) {
        g_orig_cart_update(cart_ui);
        return;
    }

    *(volatile int*)((uint8_t*)cart_ui + OFF_CART_UI_STATE) = 9;
    *(volatile int*)ADDR_CART_STATUS = 1;

    int32_t count = *(const volatile int32_t*)ADDR_CART_COUNT;
    if (count <= 0) {
        PurchasedItemsResult empty_items;
        PurchasedAttrEntry attr_res[ATTR_MAX_COUNT];
        memset(&empty_items, 0, sizeof(empty_items));
        memset(attr_res, 0, sizeof(attr_res));
        *(volatile uint64_t*)ADDR_CART_PENDING_PTR = 0;
        ((FnOnCartPurchaseComplete)ADDR_ON_CART_PURCHASE_COMPLETE)(0, &empty_items, attr_res);
        return;
    }

    int total_cost = ((FnCartGetTotalVC)ADDR_CART_GET_TOTAL_VC)(cart_ui);
    if (total_cost < 0) total_cost = 0;

    int64_t cur_vc = *(const volatile int64_t*)ADDR_GLOBAL_VC_ARRAY;
    if (cur_vc < (int64_t)total_cost) {
        *(volatile uint64_t*)ADDR_CART_PENDING_PTR = 0;
        ((FnOnCartPurchaseComplete)ADDR_ON_CART_PURCHASE_COMPLETE)(4, NULL, NULL);
        BridgeLog("INFO: Offline Cart blocked (insufficient VC: have=%lld need=%d)",
                  (long long)cur_vc, total_cost);
        return;
    }

    PurchasedItemsResult items_res;
    PurchasedAttrEntry attr_res[ATTR_MAX_COUNT];
    memset(&items_res, 0, sizeof(items_res));
    memset(attr_res, 0, sizeof(attr_res));

    int safe_count = (count > CART_MAX_ITEMS) ? CART_MAX_ITEMS : count;
    const uint32_t *attr_crcs = (const uint32_t*)ADDR_ATTR_CRC_TABLE;
    int n_store = 0, n_attr = 0, n_boost = 0, n_anim = 0, n_other = 0;

    for (int i = 0; i < safe_count; i++) {
        const uint8_t *item = (const uint8_t*)ADDR_CART_ITEMS + (size_t)i * CART_ITEM_STRIDE;
        uint32_t crc = *(const volatile uint32_t*)(item + OFF_CART_ITEM_CRC);
        int32_t qty = *(const volatile int32_t*)(item + OFF_CART_ITEM_QTY);
        int32_t item_type = *(const volatile int32_t*)(item + OFF_CART_ITEM_TYPE);
        if (qty <= 0) qty = 1;

        if (i < 10) {
            BridgeLog("Cart item[%d]: type=%d crc=0x%08X qty=%d", i, item_type, (unsigned)crc, qty);
        }

        if (item_type == 1) {
            n_attr++;
            int32_t attr_idx = *(const volatile int32_t*)(item + OFF_CART_ITEM_ATTR_IDX);
            int32_t to_level = *(const volatile int32_t*)(item + OFF_CART_ITEM_ATTR_TO);
            if (attr_idx >= 0 && attr_idx < ATTR_MAX_COUNT) {
                int local_lvl = ((FnGetAttrLevel)ADDR_GET_ATTR_LEVEL)(attr_idx);
                if (to_level >= local_lvl) {
                    attr_res[attr_idx].attr_crc = attr_crcs[attr_idx];
                    attr_res[attr_idx].from_level = (uint64_t)local_lvl;
                    attr_res[attr_idx].to_level = (uint64_t)to_level;
                    attr_res[attr_idx].has_update = 1;
                }
            }
        } else if (item_type == 0) {
            n_store++;
            if (crc != 0) {
                GrantOnlineStoreItemMainThread(crc, qty);
                RecordOfflineStoreCrc(crc);
                if (items_res.count < CART_MAX_ITEMS) {
                    PurchasedItemEntry *e = &items_res.entries[items_res.count++];
                    e->kind = 0;
                    e->crc = crc;
                    e->instance_id = 0;
                    e->meta = 0;
                    e->extra = 0;
                    e->pad = 0;
                }
            }
        } else if (item_type == 3) {
            n_anim++;
            if (crc != 0) {
                RecordOfflineAnimCrc(crc);
            }
        } else if (item_type == 2) {
            n_boost++;
        } else {
            n_other++;
        }
        /* item_type == 2 (Boosts) and 3 (Animations) are applied natively by OnCartPurchaseComplete;
         * Hook_ClearAllAnimOwned re-applies saved item_type == 3 CRCs on My Animations entry. */
    }

    int64_t new_vc = g_cfg.freeze_vc
        ? g_cfg.freeze_vc_val
        : ((cur_vc > (int64_t)total_cost) ? (cur_vc - (int64_t)total_cost) : 0LL);
    ((FnSetCurrencyAndNotify)ADDR_SET_CURRENCY_NOTIFY)(new_vc, 0);

    *(volatile uint64_t*)ADDR_CART_PENDING_PTR = 0;
    ((FnOnCartPurchaseComplete)ADDR_ON_CART_PURCHASE_COMPLETE)(0, &items_res, attr_res);

    InterlockedIncrement64(&g_offline_purchases_ok);
    InterlockedAdd64(&g_offline_items_granted, (LONG64)safe_count);
    InterlockedExchange64(&g_last_purchase_vc, (LONG64)total_cost);
    BridgeLog("OK: Offline Cart purchase completed (%d item(s) [store=%d attr=%d boost=%d anim=%d other=%d], cost=%d VC, new_vc=%lld, saved_store=%d, saved_anim=%d)",
              safe_count, n_store, n_attr, n_boost, n_anim, n_other, total_cost, (long long)new_vc,
              g_saved_store_crc_count, g_saved_anim_crc_count);
}

static int VerifySignature(const char *name, uintptr_t addr, const uint8_t *sig, size_t len) {
    if (!IsReadablePtr(addr, len)) {
        BridgeLog("ERROR: %s (0x%llx) not readable", name, (unsigned long long)addr);
        return 0;
    }
    if (memcmp((const void*)addr, sig, len) != 0) {
        BridgeLog("ERROR: %s (0x%llx) signature mismatch — refusing hook",
                  name, (unsigned long long)addr);
        return 0;
    }
    return 1;
}

static int WriteAbsoluteJumpPatch(const char *name, uintptr_t addr, size_t patch_len, const void *hook_fn) {
    if (patch_len < 14 || patch_len > 32) return 0;
    uint8_t patch[32];
    patch[0] = 0xFF;
    patch[1] = 0x25;
    patch[2] = 0x00;
    patch[3] = 0x00;
    patch[4] = 0x00;
    patch[5] = 0x00;
    uint64_t target = (uint64_t)(uintptr_t)hook_fn;
    memcpy(&patch[6], &target, sizeof(uint64_t));
    for (size_t i = 14; i < patch_len; i++) {
        patch[i] = 0x90;
    }

    DWORD old_prot = 0;
    if (!VirtualProtect((LPVOID)addr, patch_len, PAGE_EXECUTE_READWRITE, &old_prot)) {
        BridgeLog("ERROR: VirtualProtect failed for %s (%lu)", name, GetLastError());
        return 0;
    }
    memcpy((void*)addr, patch, patch_len);
    FlushInstructionCache(GetCurrentProcess(), (LPCVOID)addr, patch_len);
    VirtualProtect((LPVOID)addr, patch_len, old_prot, &old_prot);
    return 1;
}

static int InstallRawTrampolineHook(const char *name, uintptr_t addr, const uint8_t *sig, size_t sig_len,
                                    const void *hook_fn, void **out_trampoline) {
    uint8_t *tramp = (uint8_t*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) {
        BridgeLog("ERROR: VirtualAlloc failed for %s trampoline (%lu)", name, GetLastError());
        return 0;
    }
    memcpy(tramp, (const void*)addr, sig_len);
    (void)sig;
    tramp[sig_len + 0] = 0xFF;
    tramp[sig_len + 1] = 0x25;
    tramp[sig_len + 2] = 0x00;
    tramp[sig_len + 3] = 0x00;
    tramp[sig_len + 4] = 0x00;
    tramp[sig_len + 5] = 0x00;
    uint64_t ret_addr = (uint64_t)(addr + sig_len);
    memcpy(&tramp[sig_len + 6], &ret_addr, sizeof(uint64_t));
    FlushInstructionCache(GetCurrentProcess(), tramp, 64);

    if (!WriteAbsoluteJumpPatch(name, addr, sig_len, hook_fn)) {
        VirtualFree(tramp, 0, MEM_RELEASE);
        return 0;
    }
    *out_trampoline = tramp;
    BridgeLog("OK: Hooked %s (0x%llx) -> %p (tramp=%p)",
              name, (unsigned long long)addr, hook_fn, tramp);
    return 1;
}

static int InstallCartPurchaseHook(void) {
    if (!VerifySignature("CartUpdateState", ADDR_CART_UPDATE_STATE, SIG_CART_UPDATE_STATE, SIG_CART_UPDATE_STATE_LEN)) return 0;
    if (!VerifySignature("OnCartPurchaseComplete", ADDR_ON_CART_PURCHASE_COMPLETE, SIG_ON_CART_PURCHASE_COMPLETE, SIG_ON_CART_PURCHASE_COMPLETE_LEN)) return 0;
    if (!VerifySignature("CartGetTotalVC", ADDR_CART_GET_TOTAL_VC, SIG_CART_GET_TOTAL_VC, SIG_CART_GET_TOTAL_VC_LEN)) return 0;
    if (!VerifySignature("SetCurrencyAndNotify", ADDR_SET_CURRENCY_NOTIFY, SIG_SET_CURRENCY_NOTIFY, SIG_SET_CURRENCY_NOTIFY_LEN)) return 0;
    if (!VerifySignature("GetAttrLevel", ADDR_GET_ATTR_LEVEL, SIG_GET_ATTR_LEVEL, SIG_GET_ATTR_LEVEL_LEN)) return 0;
    if (!VerifySignature("FindOnlineStoreItemByCrc", ADDR_FIND_STORE_ITEM_BY_CRC, SIG_FIND_STORE_ITEM_BY_CRC, SIG_FIND_STORE_ITEM_BY_CRC_LEN)) return 0;
    if (!VerifySignature("VecAppendSlot", ADDR_VEC_APPEND_SLOT, SIG_VEC_APPEND_SLOT, SIG_VEC_APPEND_SLOT_LEN)) return 0;

    if (!InstallRawTrampolineHook("CartUpdateState", ADDR_CART_UPDATE_STATE,
                                  SIG_CART_UPDATE_STATE, SIG_CART_UPDATE_STATE_LEN,
                                  (const void*)&Hook_CartUpdateState, &g_cart_trampoline)) {
        return 0;
    }
    g_orig_cart_update = (FnCartUpdateState)g_cart_trampoline;
    return 1;
}

static int InstallAnimSyncHook(void) {
    if (!VerifySignature("ClearAllAnimOwned", ADDR_CLEAR_ALL_ANIM_OWNED, SIG_CLEAR_ALL_ANIM_OWNED, SIG_CLEAR_ALL_ANIM_OWNED_LEN)) return 0;
    if (!VerifySignature("GrantAnim", ADDR_GRANT_ANIM, SIG_GRANT_ANIM, SIG_GRANT_ANIM_LEN)) return 0;
    if (!VerifySignature("SetAnimOwnedFlag", ADDR_SET_ANIM_OWNED_FLAG, SIG_SET_ANIM_OWNED_FLAG, SIG_SET_ANIM_OWNED_FLAG_LEN)) return 0;

    if (!InstallRawTrampolineHook("ClearAllAnimOwned", ADDR_CLEAR_ALL_ANIM_OWNED,
                                  SIG_CLEAR_ALL_ANIM_OWNED, SIG_CLEAR_ALL_ANIM_OWNED_LEN,
                                  (const void*)&Hook_ClearAllAnimOwned, &g_anim_sync_trampoline)) {
        return 0;
    }
    g_orig_clear_all_anim_owned = (FnClearAllAnimOwned)g_anim_sync_trampoline;
    return 1;
}

static int InstallInvResetHook(void) {
    if (!VerifySignature("ResetUserInventoryVector", ADDR_RESET_USER_INVENTORY, SIG_RESET_USER_INVENTORY, SIG_RESET_USER_INVENTORY_LEN)) return 0;
    if (!VerifySignature("FindOnlineStoreItemByCrc", ADDR_FIND_STORE_ITEM_BY_CRC, SIG_FIND_STORE_ITEM_BY_CRC, SIG_FIND_STORE_ITEM_BY_CRC_LEN)) return 0;
    if (!VerifySignature("VecAppendSlot", ADDR_VEC_APPEND_SLOT, SIG_VEC_APPEND_SLOT, SIG_VEC_APPEND_SLOT_LEN)) return 0;

    uint8_t *tramp = (uint8_t*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) {
        BridgeLog("ERROR: VirtualAlloc failed for ResetUserInventoryVector trampoline (%lu)", GetLastError());
        return 0;
    }
    /* Relocate RIP-relative mov rbx, [rip+0x4b721bb] (0x145112c58) in prologue:
     * 40 53                      push rbx
     * 48 83 EC 40                sub rsp, 0x40
     * 48 BB <ADDR_PTR_USER_INVENTORY>  movabs rbx, 0x145112c58
     * 48 8B 1B                   mov rbx, [rbx]
     * 48 85 DB                   test rbx, rbx
     * FF 25 00 00 00 00 <ret>    jmp 0x1405a0aa0
     */
    size_t pos = 0;
    tramp[pos++] = 0x40; tramp[pos++] = 0x53;
    tramp[pos++] = 0x48; tramp[pos++] = 0x83; tramp[pos++] = 0xEC; tramp[pos++] = 0x40;
    tramp[pos++] = 0x48; tramp[pos++] = 0xBB;
    uint64_t inv_ptr_va = (uint64_t)ADDR_PTR_USER_INVENTORY;
    memcpy(&tramp[pos], &inv_ptr_va, sizeof(uint64_t));
    pos += sizeof(uint64_t);
    tramp[pos++] = 0x48; tramp[pos++] = 0x8B; tramp[pos++] = 0x1B;
    tramp[pos++] = 0x48; tramp[pos++] = 0x85; tramp[pos++] = 0xDB;
    tramp[pos++] = 0xFF; tramp[pos++] = 0x25;
    tramp[pos++] = 0x00; tramp[pos++] = 0x00; tramp[pos++] = 0x00; tramp[pos++] = 0x00;
    uint64_t ret_addr = (uint64_t)(ADDR_RESET_USER_INVENTORY + SIG_RESET_USER_INVENTORY_LEN);
    memcpy(&tramp[pos], &ret_addr, sizeof(uint64_t));
    pos += sizeof(uint64_t);
    FlushInstructionCache(GetCurrentProcess(), tramp, 64);

    if (!WriteAbsoluteJumpPatch("ResetUserInventoryVector", ADDR_RESET_USER_INVENTORY,
                                SIG_RESET_USER_INVENTORY_LEN, (const void*)&Hook_ResetUserInventoryVector)) {
        VirtualFree(tramp, 0, MEM_RELEASE);
        return 0;
    }

    g_inv_reset_trampoline = tramp;
    g_orig_reset_user_inv = (FnResetUserInventory)(void*)tramp;
    BridgeLog("OK: Hooked ResetUserInventoryVector (0x%llx) -> %p (tramp=%p, len=%zu)",
              (unsigned long long)ADDR_RESET_USER_INVENTORY, (void*)&Hook_ResetUserInventoryVector, tramp, pos);
    return 1;
}

/* Live 3D Tattoo Hooks, Linked-List Mirror & Persistence */
static void SanitizeToken(const char *src, char *dst, size_t dst_sz) {
    if (!dst || dst_sz == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0;
    while (src[i] != '\0' && i + 1 < dst_sz) {
        unsigned char c = (unsigned char)src[i];
        if (isalnum(c) || c == '_' || c == '-') {
            dst[i] = (char)c;
            i++;
        } else {
            break;
        }
    }
    dst[i] = '\0';
}

static int IsMyPlayerUserDataReady(void) {
    uint32_t active_flag = 0;
    if (!SafeReadU32(ADDR_MYPLAYER_ACTIVE_FLAG, &active_flag)) return 0;
    if ((int32_t)active_flag == -1) return 0;
    if (!IsWritablePtr(ADDR_USERDATA_MYPLAYER + OFF_UD_SKINDATA_1 + OFF_SKINDATA_TATTOO_HEAD, sizeof(uint64_t))) return 0;
    if (!IsWritablePtr(ADDR_USERDATA_MYPLAYER + OFF_UD_SKINDATA_2 + OFF_SKINDATA_TATTOO_HEAD, sizeof(uint64_t))) return 0;
    if (!IsWritablePtr(ADDR_USERDATA_MYPLAYER + OFF_UD_TATTOO_SLOTS, TATTOO_MAX_SLOTS * TATTOO_SLOT_STRIDE)) return 0;
    return 1;
}

static int IsMyPlayerRenderInfo(const void *player_ri) {
    uintptr_t ri_addr = (uintptr_t)player_ri;
    if (!ri_addr || !IsReadablePtr(ri_addr + OFF_PLAYER_RI_SKINDATA, sizeof(uint64_t))) {
        return 0;
    }
    uint64_t skin = *(const volatile uint64_t*)(ri_addr + OFF_PLAYER_RI_SKINDATA);
    if (!skin || !IsReadablePtr((uintptr_t)skin + OFF_SKINDATA_TATTOO_HEAD, sizeof(uint64_t))) {
        return 0;
    }
    uint64_t head = *(const volatile uint64_t*)((uintptr_t)skin + OFF_SKINDATA_TATTOO_HEAD);
    return (head == (uint64_t)(uintptr_t)&g_live_tattoo_nodes[0]);
}

static int InspectTattooDb(int sample_id, char *out_name, size_t out_sz) {
    if (out_name && out_sz > 0) {
        snprintf(out_name, out_sz, "%s", "<null>");
    }
    if (!IsReadablePtr(ADDR_TATTOO_DB_TABLE, (TATTOO_MAX_ID + 1) * sizeof(uint64_t))) {
        return 0;
    }

    int loaded = 0;
    for (int i = 1; i <= TATTOO_MAX_ID; i++) {
        uint64_t entry = 0;
        if (SafeReadU64(ADDR_TATTOO_DB_TABLE + (size_t)i * sizeof(uint64_t), &entry) && entry != 0) {
            loaded++;
        }
    }

    if (out_name && out_sz > 1 && sample_id >= 1 && sample_id <= TATTOO_MAX_ID) {
        uint64_t entry = 0;
        uint64_t name_ptr = 0;
        if (SafeReadU64(ADDR_TATTOO_DB_TABLE + (size_t)sample_id * sizeof(uint64_t), &entry) &&
            entry != 0 &&
            SafeReadU64((uintptr_t)entry + 0x10U, &name_ptr) &&
            name_ptr != 0) {
            size_t limit = out_sz - 1U;
            if (limit > 48U) limit = 48U;
            size_t pos = 0;
            while (pos < limit) {
                uint8_t ch = 0;
                if (!SafeReadU8((uintptr_t)name_ptr + pos, &ch) || ch == 0U) {
                    break;
                }
                out_name[pos++] = (ch >= 32U && ch < 127U) ? (char)ch : '?';
            }
            out_name[pos] = '\0';
        }
    }
    return loaded;
}

static void EnsureTattooRTsOnRenderThread(void) {
    if (InterlockedCompareExchange(&g_tattoo_rts_ready, 0, 0) != 0) return;
    if (InterlockedCompareExchange(&g_tattoo_rts_attempted, 0, 0) != 0) return;
    if (!g_tat_cs_init) return;

    EnterCriticalSection(&g_tat_cs);
    if (g_tattoo_rts_ready == 0 && g_tattoo_rts_attempted == 0) {
        uint32_t parlor_active = 0;
        if (SafeReadU32(ADDR_PARLOR_ACTIVE_FLAG, &parlor_active) && parlor_active == 0U) {
            g_tattoo_rts_attempted = 1;
            uint64_t prev_provider = 0;
            SafeReadU64(ADDR_GLOBAL_TATTOO_PROVIDER, &prev_provider);

            ((FnCreateTattooRTs)ADDR_CREATE_TATTOO_RTS)(NULL);

            uint64_t rt0 = 0, rt1 = 0, rt2 = 0, rt3 = 0;
            SafeReadU64(ADDR_PARLOR_RT_HEADNECK, &rt0);
            SafeReadU64(ADDR_PARLOR_RT_ARMS,     &rt1);
            SafeReadU64(ADDR_PARLOR_RT_CHEST,    &rt2);
            SafeReadU64(ADDR_PARLOR_RT_LEGS,     &rt3);

            g_tattoo_rts[0] = (void*)(uintptr_t)rt0;
            g_tattoo_rts[1] = (void*)(uintptr_t)rt1;
            g_tattoo_rts[2] = (void*)(uintptr_t)rt2;
            g_tattoo_rts[3] = (void*)(uintptr_t)rt3;

            if (IsWritablePtr(ADDR_PARLOR_RT_HEADNECK, sizeof(uint64_t))) *(volatile uint64_t*)ADDR_PARLOR_RT_HEADNECK = 0;
            if (IsWritablePtr(ADDR_PARLOR_RT_ARMS, sizeof(uint64_t)))     *(volatile uint64_t*)ADDR_PARLOR_RT_ARMS = 0;
            if (IsWritablePtr(ADDR_PARLOR_RT_CHEST, sizeof(uint64_t)))    *(volatile uint64_t*)ADDR_PARLOR_RT_CHEST = 0;
            if (IsWritablePtr(ADDR_PARLOR_RT_LEGS, sizeof(uint64_t)))     *(volatile uint64_t*)ADDR_PARLOR_RT_LEGS = 0;
            SafeWriteU32(ADDR_PARLOR_ACTIVE_FLAG, 0U);
            if (IsWritablePtr(ADDR_PARLOR_USERDATA_OVERRIDE, sizeof(uint64_t))) {
                *(volatile uint64_t*)ADDR_PARLOR_USERDATA_OVERRIDE = 0;
            }
            if (prev_provider != 0 && IsWritablePtr(ADDR_GLOBAL_TATTOO_PROVIDER, sizeof(uint64_t))) {
                *(volatile uint64_t*)ADDR_GLOBAL_TATTOO_PROVIDER = prev_provider;
            }

            if (rt0 && rt1 && rt2 && rt3) {
                InterlockedExchange(&g_tattoo_rts_ready, 1);
                BridgeLog("OK: Allocated 4 native live tattoo GPU render targets (%p, %p, %p, %p) tid=%lu",
                          g_tattoo_rts[0], g_tattoo_rts[1], g_tattoo_rts[2], g_tattoo_rts[3],
                          (unsigned long)GetCurrentThreadId());
            } else {
                BridgeLog("WARN: CreateTattooRTs returned incomplete RTs (%p, %p, %p, %p) tid=%lu",
                          g_tattoo_rts[0], g_tattoo_rts[1], g_tattoo_rts[2], g_tattoo_rts[3],
                          (unsigned long)GetCurrentThreadId());
            }
        }
    }
    LeaveCriticalSection(&g_tat_cs);
}

__attribute__((noinline))
static void* Hook_Provider_GetRT(void *self, void *player_ri, int part_idx) {
    (void)self;
    if (part_idx < 0 || part_idx > 3) return NULL;
    if (InterlockedCompareExchange(&g_live_tattoo_count, 0, 0) <= 0) return NULL;
    if ((InterlockedCompareExchange(&g_live_tattoo_part_mask, 0, 0) & (1L << part_idx)) == 0) return NULL;
    if (!IsMyPlayerRenderInfo(player_ri)) return NULL;

    EnsureTattooRTsOnRenderThread();
    if (InterlockedCompareExchange(&g_tattoo_rts_ready, 0, 0) == 0) return NULL;

    LONG64 hits = InterlockedIncrement64(&g_tattoo_live_hits);
    LONG bit = 1L << part_idx;
    if ((InterlockedOr(&g_tattoo_getrt_logged_mask, bit) & bit) == 0 &&
        InterlockedIncrement(&g_tattoo_diag_log_count) <= 32) {
        BridgeLog("TATTOO_DIAG GetRT: part=%d ri=%p rt=%p tid=%lu hits=%lld",
                  part_idx, player_ri, g_tattoo_rts[part_idx],
                  (unsigned long)GetCurrentThreadId(), (long long)hits);
    }
    return g_tattoo_rts[part_idx];
}

__attribute__((noinline))
static void Hook_Provider_OnRTComposited(void *self, void *player_ri, int part_idx) {
    (void)self;
    LONG64 hits = InterlockedIncrement64(&g_tattoo_composited_hits);
    if (part_idx >= 0 && part_idx <= 3) {
        LONG bit = 1L << part_idx;
        if ((InterlockedOr(&g_tattoo_composited_logged_mask, bit) & bit) == 0 &&
            InterlockedIncrement(&g_tattoo_diag_log_count) <= 32) {
            BridgeLog("TATTOO_DIAG OnRTComposited: part=%d ri=%p myplayer=%d tid=%lu hits=%lld",
                      part_idx, player_ri, IsMyPlayerRenderInfo(player_ri),
                      (unsigned long)GetCurrentThreadId(), (long long)hits);
        }
    }
}

__attribute__((noinline))
static const void* Hook_Provider_GetNextTattoo(void *self, void *player_ri, const void *prev) {
    if (prev != NULL) {
        uintptr_t p = (uintptr_t)prev;
        uintptr_t base = (uintptr_t)&g_live_tattoo_nodes[0];
        uintptr_t end = base + (size_t)TATTOO_MAX_SLOTS * sizeof(TattooSlotRaw);
        if (p >= base && p < end) {
            return (const void*)(uintptr_t)((const TattooSlotRaw*)prev)->next;
        }
        return ((FnProviderGetNext)ADDR_DEFAULT_PROVIDER_VT80)(self, player_ri, prev);
    }

    if (IsMyPlayerRenderInfo(player_ri)) {
        if (InterlockedCompareExchange(&g_live_tattoo_count, 0, 0) > 0 &&
            (g_live_tattoo_nodes[0].id_flags & 0x7FFU) != 0U) {
            InterlockedIncrement64(&g_tattoo_get_next_hits);
            return &g_live_tattoo_nodes[0];
        }
        return NULL;
    }

    return ((FnProviderGetNext)ADDR_DEFAULT_PROVIDER_VT80)(self, player_ri, NULL);
}

static void TraceCompositorUseLiveSlots(const void *comp, int part_idx, int32_t slot_count, uintptr_t ra) {
    InterlockedIncrement64(&g_tattoo_use_live_hits);
    if (part_idx < 0 || part_idx > 3) return;

    int stage = 4;
    const char *stage_name = "OTHER";
    if (ra >= VA_USELIVE_ALLOC_LO && ra <= VA_USELIVE_ALLOC_HI) {
        stage = 0;
        stage_name = "ALLOC";
    } else if (ra >= VA_USELIVE_VT138_LO && ra <= VA_USELIVE_VT138_HI) {
        stage = 1;
        stage_name = "VT138";
    } else if (ra >= VA_USELIVE_POPULATE_LO && ra <= VA_USELIVE_POPULATE_HI) {
        stage = 2;
        stage_name = "POPULATE";
    } else if (ra >= VA_USELIVE_DRAW_LO && ra <= VA_USELIVE_DRAW_HI) {
        stage = 3;
        stage_name = "DRAW";
    }

    LONG sbit = 1L << (stage * 4 + part_idx);
    LONG prev_mask = InterlockedOr(&g_tattoo_usels_logged_mask, sbit);
    int first_for_pair = ((prev_mask & sbit) == 0);
    if (stage != 3 && !first_for_pair) {
        return;
    }

    uint64_t rt = 0, scene = 0, static_baked = 0, arc = 0;
    uintptr_t static_off = (part_idx == 0) ? OFF_COMP_HEADNECK_STATIC_BAKED : OFF_COMP_BODY_STATIC_BAKED;
    SafeReadU64((uintptr_t)comp + OFF_COMP_RT, &rt);
    SafeReadU64((uintptr_t)comp + OFF_COMP_SCENE, &scene);
    SafeReadU64((uintptr_t)comp + static_off, &static_baked);
    SafeReadU64(ADDR_TATTOO_ARCHIVE_PTR, &arc);

    int slot0_id = 0, slot0_zone = -1, slot0_style = 0;
    uintptr_t slots_off = (part_idx == 0) ? OFF_COMP_HEADNECK_SLOTS : OFF_COMP_BODY_SLOTS;
    if (slot_count > 0 && IsReadablePtr((uintptr_t)comp + slots_off, sizeof(TattooSlotRaw))) {
        TattooSlotRaw s0;
        memcpy(&s0, (const void*)((uintptr_t)comp + slots_off), sizeof(s0));
        uint32_t rz = s0.rot_zone;
        slot0_id = (int)(s0.id_flags & 0x7FFU);
        slot0_zone = (int)((int32_t)(rz << 4) >> 28);
        slot0_style = (int)((int32_t)rz >> 28);
    }

    int tex_nonnull = 0, tex_ready = 0, tex0_arc_ok = 0;
    int32_t tex0_status = -1, tex0_res_state = -1;
    uint32_t tex0_hash = 0;
    if (stage == 3) {
        uintptr_t tex_arr_off = (part_idx == 0) ? OFF_COMP_HEADNECK_TEX_ARR : OFF_COMP_BODY_TEX_ARR;
        int scan_n = slot_count;
        if (scan_n < 0) scan_n = 0;
        if (scan_n > TATTOO_MAX_SLOTS) scan_n = TATTOO_MAX_SLOTS;
        for (int i = 0; i < scan_n; i++) {
            uint64_t tex_ptr = 0;
            if (!SafeReadU64((uintptr_t)comp + tex_arr_off + (size_t)i * sizeof(uint64_t), &tex_ptr) || tex_ptr == 0) {
                continue;
            }
            tex_nonnull++;
            int32_t st = -1;
            if (SafeReadI32((uintptr_t)tex_ptr + OFF_BLTSRC_STATUS, &st) && st == 2) {
                tex_ready++;
            }
            if (tex_nonnull == 1) {
                tex0_status = st;
                SafeReadU32((uintptr_t)tex_ptr + OFF_BLTSRC_TEX_HASH, &tex0_hash);
                uint64_t pkg = 0;
                if (SafeReadU64((uintptr_t)tex_ptr + OFF_BLTSRC_PKG, &pkg) && pkg != 0) {
                    uint64_t res = 0;
                    if (SafeReadU64((uintptr_t)pkg + 0x28U, &res) && res != 0) {
                        SafeReadI32((uintptr_t)res + 0x30U, &tex0_res_state);
                        uint64_t rarc = 0;
                        if (SafeReadU64((uintptr_t)res + 0x38U, &rarc) && rarc != 0) {
                            tex0_arc_ok = 1;
                        }
                    }
                }
            }
        }
        InterlockedExchange(&g_tattoo_diag_part, (LONG)part_idx);
        InterlockedExchange(&g_tattoo_diag_slots, (LONG)slot_count);
        InterlockedExchange(&g_tattoo_diag_tex_nonnull, (LONG)tex_nonnull);
        InterlockedExchange(&g_tattoo_diag_tex_ready, (LONG)tex_ready);
        InterlockedExchange(&g_tattoo_diag_tex0_status, (LONG)tex0_status);
        InterlockedExchange(&g_tattoo_diag_tex0_res_state, (LONG)tex0_res_state);
        InterlockedExchange(&g_tattoo_diag_tex0_arc_ok, (LONG)tex0_arc_ok);
        InterlockedExchange(&g_tattoo_diag_scene_ok, scene ? 1L : 0L);
        InterlockedExchange(&g_tattoo_diag_static_baked_ok, static_baked ? 1L : 0L);
    }

    int db_entries = -1;
    char db_name[64] = "-";
    if (stage == 2 || stage == 3) {
        db_entries = InspectTattooDb(slot0_id > 0 ? slot0_id : 86, db_name, sizeof(db_name));
    }

    if (first_for_pair && InterlockedIncrement(&g_tattoo_diag_log_count) <= 32) {
        BridgeLog(
            "TATTOO_DIAG UseLiveSlots[%s]: part=%d slots=%d rt=%p scene=%p static=%p arc=%p "
            "db=%d(%s) s0=(id=%d z=%d st=%d) tex=(nn=%d rdy=%d st=%d h=0x%08x rSt=%d rArc=%d) "
            "ra=0x%llx tid=%lu",
            stage_name, part_idx, (int)slot_count,
            (void*)(uintptr_t)rt, (void*)(uintptr_t)scene,
            (void*)(uintptr_t)static_baked, (void*)(uintptr_t)arc,
            db_entries, db_name,
            slot0_id, slot0_zone, slot0_style,
            tex_nonnull, tex_ready, (int)tex0_status, (unsigned)tex0_hash,
            (int)tex0_res_state, tex0_arc_ok,
            (unsigned long long)ra, (unsigned long)GetCurrentThreadId());
    }
}

__attribute__((noinline))
static int Hook_Compositor_UseLiveSlots(void *comp) {
    if (!comp || !IsReadablePtr((uintptr_t)comp, sizeof(uint64_t))) return 0;
    uintptr_t vt = *(const volatile uintptr_t*)comp;
    if (IsReadablePtr(vt + 0x170U, sizeof(uint64_t))) {
        FnCompGetFlags get_flags = *(const FnCompGetFlags*)(vt + 0x170U);
        if (get_flags && ((get_flags(comp) >> 14) & 1U)) {
            return 1;
        }
    }
    if (InterlockedCompareExchange(&g_live_tattoo_count, 0, 0) <= 0) {
        return 0;
    }

    int part_idx = -1;
    int32_t slot_count = 0;
    const void *ri = NULL;
    if (vt == (uintptr_t)VTABLE_COMP_HEADNECK) {
        part_idx = 0;
        if (IsReadablePtr((uintptr_t)comp + OFF_COMP_HEADNECK_SLOT_COUNT, sizeof(int32_t))) {
            slot_count = *(const volatile int32_t*)((uintptr_t)comp + OFF_COMP_HEADNECK_SLOT_COUNT);
        }
        if (IsReadablePtr((uintptr_t)comp + OFF_COMP_HEADNECK_RI, sizeof(uint64_t))) {
            ri = *(const void * const volatile *)((uintptr_t)comp + OFF_COMP_HEADNECK_RI);
        }
    } else if (vt == (uintptr_t)VTABLE_COMP_ARMS ||
               vt == (uintptr_t)VTABLE_COMP_CHEST ||
               vt == (uintptr_t)VTABLE_COMP_LEGS) {
        part_idx = (vt == (uintptr_t)VTABLE_COMP_ARMS) ? 1 : (vt == (uintptr_t)VTABLE_COMP_CHEST ? 2 : 3);
        if (IsReadablePtr((uintptr_t)comp + OFF_COMP_BODY_SLOT_COUNT, sizeof(int32_t))) {
            slot_count = *(const volatile int32_t*)((uintptr_t)comp + OFF_COMP_BODY_SLOT_COUNT);
        }
        if (IsReadablePtr((uintptr_t)comp + OFF_COMP_BODY_RI, sizeof(uint64_t))) {
            ri = *(const void * const volatile *)((uintptr_t)comp + OFF_COMP_BODY_RI);
        }
    } else {
        return 0;
    }

    int matched = 0;
    if (slot_count > 0) {
        matched = 1;
    } else {
        LONG mask = InterlockedCompareExchange(&g_live_tattoo_part_mask, 0, 0);
        if ((mask & (1L << part_idx)) != 0 && IsMyPlayerRenderInfo(ri)) {
            matched = 1;
        }
    }
    if (!matched) {
        return 0;
    }

    uintptr_t ra = (uintptr_t)__builtin_return_address(0);
    TraceCompositorUseLiveSlots(comp, part_idx, slot_count, ra);
    return 1;
}

static int InstallTattooHooks(void) {
    if (!VerifySignature("CompositorUseLiveSlots", ADDR_COMPOSITOR_USE_LIVE_SLOTS,
                         SIG_COMPOSITOR_USE_LIVE_SLOTS, SIG_COMPOSITOR_USE_LIVE_SLOTS_LEN)) return 0;
    if (!VerifySignature("DefaultProvider_vt80", ADDR_DEFAULT_PROVIDER_VT80,
                         SIG_DEFAULT_PROVIDER_VT80, SIG_DEFAULT_PROVIDER_VT80_LEN)) return 0;
    if (!VerifySignature("CreateTattooRTs", ADDR_CREATE_TATTOO_RTS,
                         SIG_CREATE_TATTOO_RTS, SIG_CREATE_TATTOO_RTS_LEN)) return 0;
    if (!VerifySignature("TattooClear", ADDR_TATTOO_CLEAR,
                         SIG_TATTOO_CLEAR, SIG_TATTOO_CLEAR_LEN)) return 0;
    if (!VerifySignature("TattooGetPos", ADDR_TATTOO_GET_POS,
                         SIG_TATTOO_GET_POS, SIG_TATTOO_GET_POS_LEN)) return 0;
    if (!VerifySignature("TattooGetRotDeg", ADDR_TATTOO_GET_ROT_DEG,
                         SIG_TATTOO_GET_ROT_DEG, SIG_TATTOO_GET_ROT_DEG_LEN)) return 0;
    if (!VerifySignature("TattooGetScale", ADDR_TATTOO_GET_SCALE,
                         SIG_TATTOO_GET_SCALE, SIG_TATTOO_GET_SCALE_LEN)) return 0;
    if (!VerifySignature("TattooSetPos", ADDR_TATTOO_SET_POS,
                         SIG_TATTOO_SET_POS, SIG_TATTOO_SET_POS_LEN)) return 0;
    if (!VerifySignature("TattooSetRotDeg", ADDR_TATTOO_SET_ROT_DEG,
                         SIG_TATTOO_SET_ROT_DEG, SIG_TATTOO_SET_ROT_DEG_LEN)) return 0;
    if (!VerifySignature("TattooSetScale", ADDR_TATTOO_SET_SCALE,
                         SIG_TATTOO_SET_SCALE, SIG_TATTOO_SET_SCALE_LEN)) return 0;
    if (!VerifySignature("MarkUserDataDirty", ADDR_MARK_USERDATA_DIRTY,
                         SIG_MARK_USERDATA_DIRTY, SIG_MARK_USERDATA_DIRTY_LEN)) return 0;

    uint64_t orig_vt = 0;
    if (!SafeReadU64(ADDR_DEFAULT_PROVIDER_OBJ, &orig_vt) ||
        orig_vt != ADDR_DEFAULT_PROVIDER_VTABLE ||
        !IsReadablePtr((uintptr_t)ADDR_DEFAULT_PROVIDER_VTABLE, 18 * sizeof(void*)) ||
        !IsWritablePtr(ADDR_DEFAULT_PROVIDER_OBJ, sizeof(uint64_t))) {
        BridgeLog("ERROR: DefaultProvider object/vtable check failed (got 0x%llx)",
                  (unsigned long long)orig_vt);
        return 0;
    }

    memcpy(g_custom_provider_vt, (const void*)ADDR_DEFAULT_PROVIDER_VTABLE, 18 * sizeof(void*));
    g_custom_provider_vt[14] = (void*)(uintptr_t)&Hook_Provider_GetRT;          /* +0x70 */
    g_custom_provider_vt[15] = (void*)(uintptr_t)&Hook_Provider_OnRTComposited; /* +0x78 */
    g_custom_provider_vt[16] = (void*)(uintptr_t)&Hook_Provider_GetNextTattoo;  /* +0x80 */
    *(volatile uint64_t*)ADDR_DEFAULT_PROVIDER_OBJ = (uint64_t)(uintptr_t)g_custom_provider_vt;
    g_hook_tattoo_provider_ok = 1;
    BridgeLog("OK: Swapped DefaultProvider vtable (0x%llx) -> %p",
              (unsigned long long)ADDR_DEFAULT_PROVIDER_OBJ, (void*)g_custom_provider_vt);

    if (!WriteAbsoluteJumpPatch("Compositor_UseLiveSlots", ADDR_COMPOSITOR_USE_LIVE_SLOTS,
                                SIG_COMPOSITOR_USE_LIVE_SLOTS_LEN,
                                (const void*)&Hook_Compositor_UseLiveSlots)) {
        return 0;
    }
    g_hook_tattoo_live_ok = 1;
    BridgeLog("OK: Hooked Compositor_UseLiveSlots (0x%llx) -> %p",
              (unsigned long long)ADDR_COMPOSITOR_USE_LIVE_SLOTS, (void*)&Hook_Compositor_UseLiveSlots);
    return 1;
}

static int ClampTattooStyle(int st) {
    return (st < 0 || st > 7) ? 0 : st;
}

static void EncodeTattooSlot(TattooSlotRaw *dst, const TattooSlotSpec *s) {
    memset(dst, 0, sizeof(*dst));
    ((FnTattooClear)ADDR_TATTOO_CLEAR)(dst);
    ((FnTattooSetPos)ADDR_TATTOO_SET_POS)(dst, s->x, s->y);
    ((FnTattooSetScale)ADDR_TATTOO_SET_SCALE)(dst, s->sx, s->sy);
    ((FnTattooSetRotDeg)ADDR_TATTOO_SET_ROT_DEG)(dst, s->rot);
    uint32_t zone_bits  = ((uint32_t)(s->zone & 0xF)) << 24;
    uint32_t style_bits = ((uint32_t)(ClampTattooStyle(s->style) & 0x7)) << 28;
    dst->rot_zone = (dst->rot_zone & 0x00FFFFFFU) | zone_bits | style_bits;
    dst->id_flags = (dst->id_flags & ~0x7FFU) | ((uint32_t)(s->id & 0x7FF));
}

static LONG ComputePartMask(const TattooSlotSpec *arr, int count) {
    LONG mask = 0;
    for (int i = 0; i < count; i++) {
        if (arr[i].id <= 0) continue;
        int z = arr[i].zone;
        if (z == 0 || z == 1) {
            mask |= (1L << 1);
        } else if (z == 2 || z == 3) {
            mask |= (1L << 0) | (1L << 1) | (1L << 2);
        } else if (z == 4 || z == 5) {
            mask |= (1L << 3);
        } else if (z == 6) {
            mask |= (1L << 0);
        }
    }
    return mask;
}

static int SyncTattoosToGameMemoryLocked(int *out_wrote_ud) {
    int count = g_saved_tattoo_count;
    if (count < 0) count = 0;
    if (count > TATTOO_MAX_SLOTS) count = TATTOO_MAX_SLOTS;

    TattooSlotRaw tmp_nodes[TATTOO_MAX_SLOTS];
    memset(tmp_nodes, 0, sizeof(tmp_nodes));
    for (int i = 0; i < count; i++) {
        EncodeTattooSlot(&tmp_nodes[i], &g_saved_tattoos[i]);
        tmp_nodes[i].next = (i + 1 < count)
            ? (uint64_t)(uintptr_t)&g_live_tattoo_nodes[i + 1]
            : 0ULL;
    }

    LONG mask = ComputePartMask(g_saved_tattoos, count);
    InterlockedExchange(&g_live_tattoo_count, 0);
    memcpy(g_live_tattoo_nodes, tmp_nodes, sizeof(tmp_nodes));
    InterlockedExchange(&g_live_tattoo_part_mask, mask);
    InterlockedExchange(&g_live_tattoo_count, (LONG)count);

    int wrote_ud = 0;
    if (IsMyPlayerUserDataReady()) {
        uintptr_t base_slots = ADDR_USERDATA_MYPLAYER + OFF_UD_TATTOO_SLOTS;
        for (int i = 0; i < TATTOO_MAX_SLOTS; i++) {
            TattooSlotRaw *dst = (TattooSlotRaw*)(base_slots + (size_t)i * TATTOO_SLOT_STRIDE);
            if (i < count) {
                TattooSlotRaw flat = tmp_nodes[i];
                flat.next = 0ULL;
                *dst = flat;
            } else {
                memset(dst, 0, sizeof(*dst));
                ((FnTattooClear)ADDR_TATTOO_CLEAR)(dst);
            }
        }
        uint64_t head = (count > 0) ? (uint64_t)(uintptr_t)&g_live_tattoo_nodes[0] : 0ULL;
        *(volatile uint64_t*)(ADDR_USERDATA_MYPLAYER + OFF_UD_SKINDATA_1 + OFF_SKINDATA_TATTOO_HEAD) = head;
        *(volatile uint64_t*)(ADDR_USERDATA_MYPLAYER + OFF_UD_SKINDATA_2 + OFF_SKINDATA_TATTOO_HEAD) = head;
        ((FnMarkUserDataDirty)ADDR_MARK_USERDATA_DIRTY)((void*)ADDR_USERDATA_MYPLAYER, 1);
        InterlockedExchange(&g_saved_tattoos_applied, 1);
        wrote_ud = 1;
    } else {
        InterlockedExchange(&g_saved_tattoos_applied, 0);
    }

    if (out_wrote_ud) *out_wrote_ud = wrote_ud;
    return count;
}

static void MaintainMyPlayerTattooLinks(void) {
    if (!g_tat_cs_init) return;
    if (!IsMyPlayerUserDataReady()) {
        InterlockedExchange(&g_saved_tattoos_applied, 0);
        return;
    }
    if (g_saved_tattoo_count > 0 && InterlockedCompareExchange(&g_saved_tattoos_applied, 0, 0) == 0) {
        EnterCriticalSection(&g_tat_cs);
        int wrote = 0;
        int n = SyncTattoosToGameMemoryLocked(&wrote);
        LeaveCriticalSection(&g_tat_cs);
        if (wrote) {
            BridgeLog("Reapplied %d saved offline tattoo(s) into USERDATA_MYPLAYER", n);
        }
        return;
    }
    LONG live = InterlockedCompareExchange(&g_live_tattoo_count, 0, 0);
    uint64_t expected_head = (live > 0) ? (uint64_t)(uintptr_t)&g_live_tattoo_nodes[0] : 0ULL;
    volatile uint64_t *p1 = (volatile uint64_t*)(ADDR_USERDATA_MYPLAYER + OFF_UD_SKINDATA_1 + OFF_SKINDATA_TATTOO_HEAD);
    volatile uint64_t *p2 = (volatile uint64_t*)(ADDR_USERDATA_MYPLAYER + OFF_UD_SKINDATA_2 + OFF_SKINDATA_TATTOO_HEAD);
    if (expected_head != 0ULL) {
        if (*p1 != expected_head) *p1 = expected_head;
        if (*p2 != expected_head) *p2 = expected_head;
    }
}

static int SaveOfflineTattoosLocked(void) {
    if (!g_tattoo_persist_path[0]) return 0;
    char tmp[MAX_PATH * 2 + 16];
    int n = snprintf(tmp, sizeof(tmp), "%s.tmp", g_tattoo_persist_path);
    if (n <= 0 || (size_t)n >= sizeof(tmp)) return 0;
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;

    fprintf(f, "# preset=%s\n", g_active_preset);
    fprintf(f, "# scope=%s\n", g_active_scope);
    for (int i = 0; i < g_saved_tattoo_count; i++) {
        const TattooSlotSpec *s = &g_saved_tattoos[i];
        fprintf(f, "%d %d %.6f %.6f %.6f %.6f %.3f %d\n",
                s->zone, s->id, (double)s->x, (double)s->y, (double)s->sx, (double)s->sy,
                (double)s->rot, ClampTattooStyle(s->style));
    }
    fclose(f);
    MoveFileExA(tmp, g_tattoo_persist_path, MOVEFILE_REPLACE_EXISTING);
    return 1;
}

static void WriteTattooSlotsJsonLocked(void) {
    if (!g_tattoo_slots_path[0] || !g_tattoo_slots_tmp_path[0]) return;
    FILE *f = fopen(g_tattoo_slots_tmp_path, "wb");
    if (!f) return;

    int count = g_saved_tattoo_count;
    if (count < 0) count = 0;
    if (count > TATTOO_MAX_SLOTS) count = TATTOO_MAX_SLOTS;

    fprintf(f,
        "{\n"
        "  \"ok\": true,\n"
        "  \"count\": %d,\n"
        "  \"max_slots\": %d,\n"
        "  \"active_preset\": \"%s\",\n"
        "  \"active_scope\": \"%s\",\n"
        "  \"rts_ready\": %s,\n"
        "  \"slots\": [\n",
        count,
        TATTOO_MAX_SLOTS,
        g_active_preset,
        g_active_scope,
        g_tattoo_rts_ready ? "true" : "false"
    );

    for (int i = 0; i < count; i++) {
        float qx = g_saved_tattoos[i].x;
        float qy = g_saved_tattoos[i].y;
        float qsx = g_saved_tattoos[i].sx;
        float qsy = g_saved_tattoos[i].sy;
        float qrot = g_saved_tattoos[i].rot;
        if (g_hook_tattoo_provider_ok && (g_live_tattoo_nodes[i].id_flags & 0x7FFU) != 0U) {
            ((FnTattooGetPos)ADDR_TATTOO_GET_POS)(&g_live_tattoo_nodes[i], &qx, &qy);
            ((FnTattooGetScale)ADDR_TATTOO_GET_SCALE)(&g_live_tattoo_nodes[i], &qsx, &qsy);
            ((FnTattooGetRotDeg)ADDR_TATTOO_GET_ROT_DEG)(&g_live_tattoo_nodes[i], &qrot);
        }
        fprintf(f,
            "    {\"slot\": %d, \"zone\": %d, \"id\": %d, \"style\": %d, \"x\": %.4f, \"y\": %.4f, \"sx\": %.4f, \"sy\": %.4f, \"rot\": %.2f}%s\n",
            i, g_saved_tattoos[i].zone, g_saved_tattoos[i].id,
            ClampTattooStyle(g_saved_tattoos[i].style),
            (double)qx, (double)qy, (double)qsx, (double)qsy, (double)qrot,
            (i + 1 < count) ? "," : ""
        );
    }
    fprintf(f, "  ]\n}\n");
    fclose(f);
    MoveFileExA(g_tattoo_slots_tmp_path, g_tattoo_slots_path, MOVEFILE_REPLACE_EXISTING);
}

static float ClampFloat(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static float NormalizeRotDeg(float deg) {
    while (deg < 0.0f) deg += 360.0f;
    while (deg >= 360.0f) deg -= 360.0f;
    return deg;
}

static int ParseTattooLinesFile(const char *path,
                                TattooSlotSpec *out_slots,
                                int max_slots,
                                char *out_preset,
                                size_t preset_sz,
                                char *out_scope,
                                size_t scope_sz,
                                int *out_replace) {
    if (!path || !path[0]) return -1;
    FILE *f = fopen(path, "r");
    if (!f) return -1;

    if (out_preset && preset_sz > 0) out_preset[0] = '\0';
    if (out_scope && scope_sz > 0) out_scope[0] = '\0';
    if (out_replace) *out_replace = 1;

    int count = 0;
    int default_style = 0;
    int explicit_default_style = 0;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == '\r' || *p == '\n') continue;
        if (*p == '#') {
            p++;
            while (*p == ' ' || *p == '\t') p++;
            if (strncmp(p, "preset=", 7) == 0) {
                char preset_tok[64] = {0};
                SanitizeToken(p + 7, preset_tok, sizeof(preset_tok));
                if (out_preset && preset_sz > 0) {
                    snprintf(out_preset, preset_sz, "%s", preset_tok);
                }
                if (!explicit_default_style &&
                    (strstr(preset_tok, "greyscale") != NULL ||
                     strstr(preset_tok, "grayscale") != NULL ||
                     strstr(preset_tok, "blackwork") != NULL)) {
                    default_style = 2;
                }
            } else if (strncmp(p, "scope=", 6) == 0 && out_scope) {
                SanitizeToken(p + 6, out_scope, scope_sz);
            } else if (strncmp(p, "replace=", 8) == 0 && out_replace) {
                *out_replace = (atoi(p + 8) != 0) ? 1 : 0;
            } else if (strncmp(p, "color_style=", 12) == 0) {
                default_style = ClampTattooStyle(atoi(p + 12));
                explicit_default_style = 1;
            }
            continue;
        }
        if (count >= max_slots) break;

        int zone = -1, id = 0, style = default_style;
        double x = 0.0, y = 0.0, sx = 0.25, sy = 0.25, rot = 0.0;
        int fields = sscanf(p, "%d %d %lf %lf %lf %lf %lf %d",
                            &zone, &id, &x, &y, &sx, &sy, &rot, &style);
        if (fields < 6) {
            continue;
        }
        if (zone < 0 || zone > 6 || id < 1 || id > TATTOO_MAX_ID) continue;

        memset(&out_slots[count], 0, sizeof(out_slots[count]));
        out_slots[count].zone = zone;
        out_slots[count].id = id;
        out_slots[count].x = ClampFloat((float)x, -1.0f, 1.0f);
        out_slots[count].y = ClampFloat((float)y, -1.0f, 1.0f);
        out_slots[count].sx = ClampFloat((float)sx, 0.1f, 5.0f);
        out_slots[count].sy = ClampFloat((float)sy, 0.1f, 5.0f);
        out_slots[count].rot = NormalizeRotDeg((float)rot);
        out_slots[count].style = (fields >= 8) ? ClampTattooStyle(style) : default_style;
        count++;
    }
    fclose(f);
    return count;
}

static void LoadOfflineTattoos(void) {
    if (!g_tat_cs_init) return;
    TattooSlotSpec tmp[TATTOO_MAX_SLOTS];
    char preset[64] = {0};
    char scope[32] = {0};
    int dummy_replace = 1;
    int parsed = ParseTattooLinesFile(g_tattoo_persist_path, tmp, TATTOO_MAX_SLOTS,
                                      preset, sizeof(preset), scope, sizeof(scope), &dummy_replace);
    if (parsed < 0) return;

    EnterCriticalSection(&g_tat_cs);
    g_saved_tattoo_count = parsed;
    if (parsed > 0) {
        memcpy(g_saved_tattoos, tmp, (size_t)parsed * sizeof(TattooSlotSpec));
    }
    snprintf(g_active_preset, sizeof(g_active_preset), "%s", preset);
    snprintf(g_active_scope, sizeof(g_active_scope), "%s", scope);
    if (g_hook_tattoo_provider_ok) {
        int wrote = 0;
        SyncTattoosToGameMemoryLocked(&wrote);
    }
    WriteTattooSlotsJsonLocked();
    LeaveCriticalSection(&g_tat_cs);

    if (parsed > 0) {
        BridgeLog("Loaded %d offline tattoo slot(s) from offline_tattoos.txt (preset=%s scope=%s)",
                  parsed, preset[0] ? preset : "custom", scope[0] ? scope : "custom");
    }
}

static int ApplyTattooPackCommand(char *msg, size_t msg_sz) {
    TattooSlotSpec incoming[TATTOO_MAX_SLOTS];
    char preset[64] = {0};
    char scope[32] = {0};
    int replace = 1;
    int count = ParseTattooLinesFile(g_tattoo_pack_cmd_path, incoming, TATTOO_MAX_SLOTS,
                                     preset, sizeof(preset), scope, sizeof(scope), &replace);
    if (count <= 0) {
        snprintf(msg, msg_sz, "tattoo_pack_cmd.txt missing or empty");
        return 0;
    }

    EnterCriticalSection(&g_tat_cs);
    if (replace) {
        g_saved_tattoo_count = count;
        memcpy(g_saved_tattoos, incoming, (size_t)count * sizeof(TattooSlotSpec));
        snprintf(g_active_preset, sizeof(g_active_preset), "%s", preset);
        snprintf(g_active_scope, sizeof(g_active_scope), "%s", scope);
    } else {
        int space = TATTOO_MAX_SLOTS - g_saved_tattoo_count;
        if (count > space) {
            LeaveCriticalSection(&g_tat_cs);
            snprintf(msg, msg_sz, "Not enough free tattoo slots (have %d, need %d)", space, count);
            return 0;
        }
        memcpy(&g_saved_tattoos[g_saved_tattoo_count], incoming, (size_t)count * sizeof(TattooSlotSpec));
        g_saved_tattoo_count += count;
        if (preset[0]) snprintf(g_active_preset, sizeof(g_active_preset), "%s", preset);
        if (scope[0]) snprintf(g_active_scope, sizeof(g_active_scope), "%s", scope);
    }

    SaveOfflineTattoosLocked();
    int wrote_ud = 0;
    int total = SyncTattoosToGameMemoryLocked(&wrote_ud);
    WriteTattooSlotsJsonLocked();
    LeaveCriticalSection(&g_tat_cs);

    snprintf(msg, msg_sz, "Applied tattoo pack %s (%s): %d slot(s), total=%d/100 (userdata=%d)",
             preset[0] ? preset : "custom", scope[0] ? scope : "custom", count, total, wrote_ud);
    return 1;
}

static int ClearTattoosCommand(char *msg, size_t msg_sz) {
    EnterCriticalSection(&g_tat_cs);
    int prev = g_saved_tattoo_count;
    g_saved_tattoo_count = 0;
    g_active_preset[0] = '\0';
    g_active_scope[0] = '\0';
    SaveOfflineTattoosLocked();
    int wrote_ud = 0;
    SyncTattoosToGameMemoryLocked(&wrote_ud);
    WriteTattooSlotsJsonLocked();
    LeaveCriticalSection(&g_tat_cs);

    snprintf(msg, msg_sz, "Cleared %d tattoo slot(s) (userdata=%d)", prev, wrote_ud);
    return 1;
}

static int InjectTattooCommand(const TattooSlotSpec *spec, int slot_idx, char *msg, size_t msg_sz) {
    if (!spec || spec->zone < 0 || spec->zone > 6 || spec->id < 1 || spec->id > TATTOO_MAX_ID) {
        snprintf(msg, msg_sz, "Invalid tattoo zone or ID (1..%d)", TATTOO_MAX_ID);
        return 0;
    }

    TattooSlotSpec clean = *spec;
    clean.x = ClampFloat(clean.x, -1.0f, 1.0f);
    clean.y = ClampFloat(clean.y, -1.0f, 1.0f);
    clean.sx = ClampFloat(clean.sx, 0.1f, 5.0f);
    clean.sy = ClampFloat(clean.sy, 0.1f, 5.0f);
    clean.rot = NormalizeRotDeg(clean.rot);
    clean.style = ClampTattooStyle(clean.style);

    EnterCriticalSection(&g_tat_cs);
    int target_slot = slot_idx;
    if (target_slot < 0 || target_slot >= g_saved_tattoo_count) {
        if (g_saved_tattoo_count >= TATTOO_MAX_SLOTS) {
            LeaveCriticalSection(&g_tat_cs);
            snprintf(msg, msg_sz, "All %d tattoo slots are full", TATTOO_MAX_SLOTS);
            return 0;
        }
        target_slot = g_saved_tattoo_count++;
    }
    g_saved_tattoos[target_slot] = clean;
    SaveOfflineTattoosLocked();
    int wrote_ud = 0;
    int total = SyncTattoosToGameMemoryLocked(&wrote_ud);
    WriteTattooSlotsJsonLocked();
    LeaveCriticalSection(&g_tat_cs);

    snprintf(msg, msg_sz, "Injected tattoo id=%d zone=%d style=%d at slot %d (total=%d/100)",
             clean.id, clean.zone, clean.style, target_slot, total);
    return 1;
}

static int RemoveTattooCommand(int slot_idx, char *msg, size_t msg_sz) {
    EnterCriticalSection(&g_tat_cs);
    if (slot_idx < 0 || slot_idx >= g_saved_tattoo_count) {
        LeaveCriticalSection(&g_tat_cs);
        snprintf(msg, msg_sz, "Invalid slot %d (active count=%d)", slot_idx, g_saved_tattoo_count);
        return 0;
    }
    int removed_id = g_saved_tattoos[slot_idx].id;
    for (int i = slot_idx; i + 1 < g_saved_tattoo_count; i++) {
        g_saved_tattoos[i] = g_saved_tattoos[i + 1];
    }
    g_saved_tattoo_count--;
    SaveOfflineTattoosLocked();
    int wrote_ud = 0;
    SyncTattoosToGameMemoryLocked(&wrote_ud);
    WriteTattooSlotsJsonLocked();
    LeaveCriticalSection(&g_tat_cs);

    snprintf(msg, msg_sz, "Removed tattoo slot %d (id=%d, remaining=%d/100)",
             slot_idx, removed_id, g_saved_tattoo_count);
    return 1;
}

/* Game state & mutation helpers */
static int GetRealGameMode(void) {
    uint64_t mgr = 0;
    uint32_t mode = 0;
    if (!SafeReadU64(ADDR_PTR_GAMEMODE_MGR, &mgr) || mgr == 0) return 0;
    if (!SafeReadU32((uintptr_t)(mgr + OFF_GAMEMODE_CURRENT), &mode)) return 0;
    return (int)mode;
}

static uintptr_t GetCareerDataPtr(void) {
    uint64_t cd = 0;
    if (!SafeReadU64(ADDR_PTR_CAREER_DATA, &cd) || cd == 0) return 0;
    return (uintptr_t)cd;
}

static uintptr_t GetCareerCurrencyObjPtr(void) {
    uint64_t obj = 0;
    if (!SafeReadU64(ADDR_PTR_CAREER_CURRENCY, &obj) || obj == 0) return 0;
    return (uintptr_t)obj;
}

/* Offline Practice & TK_WORLD hooks + diagnostics */
typedef uint32_t* (*FnGetArenaNetMode)(void *self, uint32_t *out, int arena_id);
typedef void      (*FnTkWorldActivateMenu)(void);
typedef void      (*FnTkWorldDeactivateMenu)(void *menu_ctx);
typedef void      (*FnDeferredClearStackSwitchTo)(uint32_t menu_hash, uint32_t file_crc, uint32_t line);
typedef uint64_t  (*FnPreludeGoToPractice)(void);
typedef uint64_t  (*FnStoryGoToPractice)(void *a1, void *a2, void *a3, void *a4);
typedef int       (*FnWsIsLoadFinished)(void *ws);
typedef int       (*FnSub60GetState)(void *sub60);
typedef int       (*FnPcIsLoading)(void *pc);
typedef int       (*FnPlayerIsReady)(void *lp);
typedef int       (*FnSub38IsLoaded)(void *sub38, int only_258);
typedef uint32_t* (*FnCiGetStateCrc)(void *ci, uint32_t *out, int flag);
typedef const char* (*FnLoadItemGetName)(void *item);
typedef uint32_t* (*FnLoadItemGetFileCrc)(void *item, uint32_t *out_crc);
typedef int       (*FnGetContentSeason)(void);
typedef int       (*FnLoaderIsDone)(void *loader);
typedef int       (*FnActivityIsLoaded)(void *act);

static FnGetArenaNetMode     g_orig_get_arena_net_mode = NULL;
static void                 *g_netmode_trampoline = NULL;
static FnTkWorldActivateMenu g_orig_tkworld_activate_menu = NULL;
static void                 *g_tkworld_activate_trampoline = NULL;
static FnTkWorldDeactivateMenu g_orig_tkworld_deactivate = NULL;
static void                 *g_tkworld_deactivate_trampoline = NULL;
static FnPreludeGoToPractice g_orig_prelude_go_to_practice = NULL;
static void                 *g_prelude_practice_trampoline = NULL;
static FnStoryGoToPractice   g_orig_story_go_to_practice = NULL;
static FnWsIsLoadFinished    g_orig_ws_is_load_finished = NULL;
static void                 *g_ws_load_trampoline = NULL;
static FnGetContentSeason    g_orig_get_content_season = NULL;
static void                 *g_season_trampoline = NULL;

typedef struct WsM7Diag {
    int      valid;
    int      last_ret;
    int      sub60_ret;
    int32_t  sub60_state;
    int32_t  sub60_done;
    int32_t  sub60_total;
    int32_t  sub60_failed;
    int32_t  sub60_cur_status;
    uint32_t sub60_cur_file_crc;
    char     sub60_cur_name[64];
    int32_t  myplayer_active;
    int      pm_ok;
    int      lp_ok;
    int      pc_ok;
    int      ci_ok;
    int      ci_loading;
    uint32_t ci_state_crc;
    int      lp_dirty;
    int      lp_ready_fn;
    int      sub38_ret;
    int32_t  s258_started;
    int32_t  s258_status;
    int32_t  s258_done;
    int32_t  s258_total;
    int32_t  s258_failed;
    int32_t  s1c0_started;
    int32_t  s1c0_status;
    int32_t  s1c0_done;
    int32_t  s1c0_total;
    int32_t  s1c0_failed;
    int      stuck_child_count;
    uint32_t first_stuck_child_crc;
    char     first_stuck_child_name[64];
} WsM7Diag;

static WsM7Diag g_ws_m7_diag;

typedef struct TkWorldDiag {
    int32_t  tk_state;
    int32_t  activated;
    int32_t  online_err;
    int32_t  desired_loc;
    int32_t  has_desired;
    int32_t  arena_id;
    int      load_pct;
    int32_t  online_profile_state;
    int32_t  world_m_state;
    int32_t  world_arena_id;
    int32_t  mgr_sync_418;
    int32_t  sub38_ready_1e0;
    int32_t  sub38_load_1e8;
    uint32_t sub38_start_crc;
    int32_t  child_count;
    int      tpf_found;
    int32_t  tpf_state_298;
    int32_t  tpf_enter_310;
    int32_t  tpf_type_488;
    int      gate3_ptr_nonzero;
    int32_t  gate3_state;
    int32_t  gate4_val;
    int      practice_avail;
    uint32_t practice_type;
    uint32_t career_event;
    int      in_college;
    int      in_gleague;
    int      drafted;
    int      prelude_over;
    uint32_t story_next_state;
    int      college_practice_flag;
} TkWorldDiag;

static int ReadOnlineProfileState(void) {
    uint64_t prof = 0;
    int32_t st = -1;
    if (!SafeReadU64(ADDR_PTR_ONLINE_PROFILE, &prof) || prof == 0) return -1;
    if (!SafeReadI32((uintptr_t)prof + OFF_PROFILE_SIGNIN_STATE, &st)) return -1;
    return (int)st;
}

__attribute__((noinline))
static uint32_t* Hook_GetArenaNetMode(void *self, uint32_t *out, int arena_id) {
    uint32_t *res = g_orig_get_arena_net_mode(self, out, arena_id);
    if (g_cfg.offline_practice_fix && res != NULL &&
        IsWritablePtr((uintptr_t)res, sizeof(uint32_t))) {
        uint32_t orig_mode = *res;
        if (orig_mode != 0U) {
            *res = 0U;
            InterlockedIncrement64(&g_tkworld_netmode_forced_offline);
            if (arena_id >= 0 && arena_id < 32) {
                LONG bit = (LONG)(1UL << (unsigned)arena_id);
                for (;;) {
                    LONG old_mask = InterlockedCompareExchange(&g_netmode_logged_mask, 0, 0);
                    if ((old_mask & bit) != 0) break;
                    if (InterlockedCompareExchange(&g_netmode_logged_mask,
                                                   old_mask | bit, old_mask) == old_mask) {
                        BridgeLog("INFO: GetArenaNetMode(arena=%d) forced offline (%u -> 0)",
                                  arena_id, (unsigned)orig_mode);
                        break;
                    }
                }
            } else if (InterlockedCompareExchange(&g_netmode_logged_other, 1, 0) == 0) {
                BridgeLog("INFO: GetArenaNetMode(arena=%d) forced offline (%u -> 0)",
                          arena_id, (unsigned)orig_mode);
            }
        }
    }
    return res;
}

__attribute__((noinline))
static void Hook_TkWorld_ActivateMenu(void) {
    int32_t desired_loc = 0, has_desired = 0, arena_id = 0;
    int32_t activated = 0, online_err = 0, force_loc1 = 0;
    SafeReadI32(ADDR_TKWORLD_DESIRED_LOC, &desired_loc);
    SafeReadI32(ADDR_TKWORLD_HAS_DESIRED_LOC, &has_desired);
    SafeReadI32(ADDR_TKWORLD_ARENA_ID, &arena_id);
    SafeReadI32(ADDR_TKWORLD_ACTIVATED, &activated);
    SafeReadI32(ADDR_TKWORLD_ONLINE_ERR, &online_err);
    SafeReadI32(ADDR_TKWORLD_FORCE_LOC1_FLAG, &force_loc1);
    int prof_state = ReadOnlineProfileState();

    uintptr_t cd = GetCareerDataPtr();
    int story_valid = 0;
    uint8_t practice_avail = 0, prelude_over = 0, college_practice = 0;
    uint32_t story_next = 0, story_ev = 0;
    if (cd != 0) {
        SafeReadU8(cd + OFF_CD_PRACTICE_AVAIL, &practice_avail);
        SafeReadU32(cd + OFF_CD_STORY_EVENT, &story_ev);
        uintptr_t sd = cd + OFF_CD_STORY_DATA;
        if (SafeReadU8(sd + OFF_SD_PRELUDE_OVER, &prelude_over) &&
            SafeReadU8(sd + OFF_SD_COLLEGE_PRACTICE, &college_practice) &&
            SafeReadU32(sd + OFF_SD_NEXT_STATE, &story_next)) {
            story_valid = 1;
        }
    }

    int req_pending = 0;
    if (InterlockedCompareExchange(&g_practice_req_pending, 0, 0) != 0) {
        ULONGLONG age = GetTickCount64() - (ULONGLONG)InterlockedCompareExchange64(&g_practice_req_tick, 0, 0);
        if (age < 30000ULL) {
            req_pending = 1;
        }
    }

    int is_practice_route = req_pending ||
        (has_desired != 0 && desired_loc == ARENA_ID_TEAM_PRACTICE) ||
        (has_desired == 0 && arena_id == ARENA_ID_TEAM_PRACTICE) ||
        (story_valid && (story_next == 0x2fU ||
                         (prelude_over == 0U && college_practice == 1U && story_next != 0x0fU)));

    int is_neighborhood_route = (!is_practice_route &&
        (desired_loc == ARENA_ID_NEIGHBORHOOD ||
         desired_loc == ARENA_ID_NEIGHBORHOOD_INTRO ||
         arena_id == ARENA_ID_NEIGHBORHOOD ||
         arena_id == ARENA_ID_NEIGHBORHOOD_INTRO ||
         story_ev == STORY_EVENT_NEIGHBORHOOD));

    BridgeLog("TKWORLD ActivateMenu PRE: desired=%d has=%d arena=%d act=%d err=%d force1=%d prof=%d req=%d route_practice=%d route_nbh=%d ev=0x%x next=0x%x col_prac=%u prel=%u avail=%u",
              (int)desired_loc, (int)has_desired, (int)arena_id, (int)activated, (int)online_err,
              (int)force_loc1, prof_state, req_pending, is_practice_route, is_neighborhood_route,
              (unsigned)story_ev, (unsigned)story_next, (unsigned)college_practice, (unsigned)prelude_over, (unsigned)practice_avail);

    int cur_mode = GetRealGameMode();
    if (g_cfg.offline_neighborhood_guard &&
        (cur_mode == GAMEMODE_MYCAREER || cur_mode == GAMEMODE_CAREEROFFLINE || cur_mode == 0) &&
        is_neighborhood_route) {
        if (cd != 0 && story_ev == STORY_EVENT_NEIGHBORHOOD) {
            SafeWriteU32(cd + OFF_CD_STORY_EVENT, STORY_EVENT_OFFLINE_HUB);
            InterlockedIncrement64(&g_story_event_heals);
        }
        SafeWriteU32(ADDR_TKWORLD_HAS_DESIRED_LOC, 0U);
        SafeWriteU32(ADDR_TKWORLD_ONLINE_ERR, 0U);
        SafeWriteU32(ADDR_TKWORLD_ACTIVATED, 0U);
        SafeWriteU32(ADDR_TKWORLD_STATE, 0U);
        InterlockedIncrement64(&g_neighborhood_blocks);
        BridgeLog("GUARD: Blocked online-only Neighborhood (desired=%d arena=%d ev=0x%x) in Offline MyCAREER -> returning to Hub 0x%08x",
                  (int)desired_loc, (int)arena_id, (unsigned)story_ev, (unsigned)MENU_HASH_MYCAREER_HUB);
        if (g_sig_deferred_switch_ok) {
            ((FnDeferredClearStackSwitchTo)ADDR_DEFERRED_CLEAR_STACK_SWITCH)(
                MENU_HASH_MYCAREER_HUB, 0x7f8d8ff9U, 0x18cU);
        }
        snprintf(g_last_status, sizeof(g_last_status),
                 "Neighborhood is online-only; returned safely to Offline MyCAREER Hub (Practice Facility still works)");
        return;
    }

    if (g_cfg.offline_practice_fix && is_practice_route) {
        SafeWriteU32(ADDR_TKWORLD_HAS_DESIRED_LOC, 1U);
        SafeWriteU32(ADDR_TKWORLD_DESIRED_LOC, (uint32_t)ARENA_ID_TEAM_PRACTICE);
        SafeWriteU32(ADDR_TKWORLD_ARENA_ID, (uint32_t)ARENA_ID_TEAM_PRACTICE);
        SafeWriteU32(ADDR_TKWORLD_ACTIVATED, 0U);
        if (cd != 0 && practice_avail == 0U) {
            SafeWriteU8(cd + OFF_CD_PRACTICE_AVAIL, 1U);
        }
        InterlockedExchange(&g_practice_req_pending, 0);
        InterlockedIncrement64(&g_practice_routes_fixed);
    }

    g_orig_tkworld_activate_menu();

    SafeReadI32(ADDR_TKWORLD_DESIRED_LOC, &desired_loc);
    SafeReadI32(ADDR_TKWORLD_ARENA_ID, &arena_id);
    SafeReadI32(ADDR_TKWORLD_ACTIVATED, &activated);
    SafeReadI32(ADDR_TKWORLD_ONLINE_ERR, &online_err);

    if (g_cfg.offline_practice_fix && is_practice_route) {
        if (arena_id != ARENA_ID_TEAM_PRACTICE) {
            int prev_arena = (int)arena_id;
            SafeWriteU32(ADDR_TKWORLD_DESIRED_LOC, (uint32_t)ARENA_ID_TEAM_PRACTICE);
            SafeWriteU32(ADDR_TKWORLD_ARENA_ID, (uint32_t)ARENA_ID_TEAM_PRACTICE);
            desired_loc = ARENA_ID_TEAM_PRACTICE;
            arena_id = ARENA_ID_TEAM_PRACTICE;
            BridgeLog("INFO: TkWorld_ActivateMenu post-corrected arena %d -> %d",
                      prev_arena, ARENA_ID_TEAM_PRACTICE);
        }
        if (online_err == 1 && activated == 0) {
            SafeWriteU32(ADDR_TKWORLD_ONLINE_ERR, 0U);
            SafeWriteU32(ADDR_TKWORLD_ACTIVATED, 1U);
            online_err = 0;
            activated = 1;
            BridgeLog("INFO: TkWorld_ActivateMenu cleared offline online_err and set activated=1 for Practice");
        }
    }

    BridgeLog("TKWORLD ActivateMenu POST: desired=%d arena=%d act=%d err=%d",
              (int)desired_loc, (int)arena_id, (int)activated, (int)online_err);
}

__attribute__((noinline))
static void Hook_TkWorld_DeactivateMenu(void *menu_ctx) {
    uintptr_t ra = (uintptr_t)__builtin_return_address(0);
    int32_t tk_state = 0, arena_id = 0, ws_m = -1;
    uint32_t ev = 0;
    SafeReadI32(ADDR_TKWORLD_STATE, &tk_state);
    SafeReadI32(ADDR_TKWORLD_ARENA_ID, &arena_id);
    uint64_t ws = 0;
    if (SafeReadU64(ADDR_PTR_TKWORLD, &ws) && ws != 0) {
        SafeReadI32((uintptr_t)ws + OFF_WS_MSTATE, &ws_m);
    }
    uintptr_t cd = GetCareerDataPtr();
    if (cd != 0) {
        SafeReadU32(cd + OFF_CD_STORY_EVENT, &ev);
    }
    int real_mode = GetRealGameMode();
    BridgeLog("TKWORLD DeactivateMenu: ra=0x%llx st=%d arena=%d ws=%d ev=0x%x mode=%d",
              (unsigned long long)ra, (int)tk_state, (int)arena_id, (int)ws_m, (unsigned)ev, real_mode);
    g_orig_tkworld_deactivate(menu_ctx);
}

static int InstallTkWorldDeactivateHook(void) {
    if (!VerifySignature("TkWorld_DeactivateMenu", ADDR_TKWORLD_DEACTIVATE,
                         SIG_TKWORLD_DEACTIVATE, SIG_TKWORLD_DEACTIVATE_LEN)) {
        return 0;
    }
    if (!InstallRawTrampolineHook("TkWorld_DeactivateMenu", ADDR_TKWORLD_DEACTIVATE,
                                  SIG_TKWORLD_DEACTIVATE, SIG_TKWORLD_DEACTIVATE_LEN,
                                  (const void*)&Hook_TkWorld_DeactivateMenu, &g_tkworld_deactivate_trampoline)) {
        return 0;
    }
    g_orig_tkworld_deactivate = (FnTkWorldDeactivateMenu)g_tkworld_deactivate_trampoline;
    return 1;
}

__attribute__((noinline))
static uint64_t Hook_PreludeLanding_GoToPractice(void) {
    InterlockedExchange(&g_practice_req_pending, 1);
    InterlockedExchange64(&g_practice_req_tick, (LONG64)GetTickCount64());

    uintptr_t cd = GetCareerDataPtr();
    uint8_t in_col = 0, in_gl = 0, drafted = 0, prel = 0, col_prac = 0, avail = 0;
    uint32_t next_st = 0, ev = 0, ptype = 0;
    if (cd != 0) {
        SafeReadU8(cd + OFF_CD_PRACTICE_AVAIL, &avail);
        SafeReadU32(cd + OFF_CD_PRACTICE_TYPE, &ptype);
        SafeReadU32(cd + OFF_CD_STORY_EVENT, &ev);
        uintptr_t sd = cd + OFF_CD_STORY_DATA;
        SafeReadU8(sd + OFF_SD_IN_COLLEGE, &in_col);
        SafeReadU8(sd + OFF_SD_IN_GLEAGUE, &in_gl);
        SafeReadU8(sd + OFF_SD_DRAFTED, &drafted);
        SafeReadU8(sd + OFF_SD_PRELUDE_OVER, &prel);
        SafeReadU8(sd + OFF_SD_COLLEGE_PRACTICE, &col_prac);
        SafeReadU32(sd + OFF_SD_NEXT_STATE, &next_st);
        if (g_cfg.offline_practice_fix && avail == 0U) {
            SafeWriteU8(cd + OFF_CD_PRACTICE_AVAIL, 1U);
        }
    }
    BridgeLog("TKWORLD Prelude_GoToPractice PRE: col=%u gl=%u draft=%u prel=%u colP=%u next=0x%x ev=0x%x avail=%u type=%u",
              (unsigned)in_col, (unsigned)in_gl, (unsigned)drafted, (unsigned)prel,
              (unsigned)col_prac, (unsigned)next_st, (unsigned)ev, (unsigned)avail, (unsigned)ptype);

    uint64_t ret = g_orig_prelude_go_to_practice();

    int32_t desired_loc = 0, has_desired = 0;
    SafeReadI32(ADDR_TKWORLD_DESIRED_LOC, &desired_loc);
    SafeReadI32(ADDR_TKWORLD_HAS_DESIRED_LOC, &has_desired);
    if (cd != 0) {
        uintptr_t sd = cd + OFF_CD_STORY_DATA;
        SafeReadU8(sd + OFF_SD_COLLEGE_PRACTICE, &col_prac);
        SafeReadU32(sd + OFF_SD_NEXT_STATE, &next_st);
    }
    BridgeLog("TKWORLD Prelude_GoToPractice POST: ret=0x%llx colP=%u next=0x%x des=%d has=%d",
              (unsigned long long)ret, (unsigned)col_prac, (unsigned)next_st,
              (int)desired_loc, (int)has_desired);
    return ret;
}

__attribute__((noinline))
static uint64_t Hook_Story_GoToPractice(void *a1, void *a2, void *a3, void *a4) {
    InterlockedExchange(&g_practice_req_pending, 1);
    InterlockedExchange64(&g_practice_req_tick, (LONG64)GetTickCount64());

    uintptr_t cd = GetCareerDataPtr();
    uint8_t avail = 0;
    if (cd != 0) {
        SafeReadU8(cd + OFF_CD_PRACTICE_AVAIL, &avail);
    }
    int32_t desired_loc = 0, has_desired = 0, arena_id = 0;
    SafeReadI32(ADDR_TKWORLD_DESIRED_LOC, &desired_loc);
    SafeReadI32(ADDR_TKWORLD_HAS_DESIRED_LOC, &has_desired);
    SafeReadI32(ADDR_TKWORLD_ARENA_ID, &arena_id);

    BridgeLog("TKWORLD Story_GoToPractice PRE: des=%d has=%d arena=%d avail=%u",
              (int)desired_loc, (int)has_desired, (int)arena_id, (unsigned)avail);

    if (g_cfg.offline_practice_fix) {
        SafeWriteU32(ADDR_TKWORLD_HAS_DESIRED_LOC, 1U);
        SafeWriteU32(ADDR_TKWORLD_DESIRED_LOC, (uint32_t)ARENA_ID_TEAM_PRACTICE);
        if (cd != 0 && avail == 0U) {
            SafeWriteU8(cd + OFF_CD_PRACTICE_AVAIL, 1U);
        }
    }

    uint64_t ret = g_orig_story_go_to_practice(a1, a2, a3, a4);

    SafeReadI32(ADDR_TKWORLD_DESIRED_LOC, &desired_loc);
    SafeReadI32(ADDR_TKWORLD_HAS_DESIRED_LOC, &has_desired);
    SafeReadI32(ADDR_TKWORLD_ARENA_ID, &arena_id);
    BridgeLog("TKWORLD Story_GoToPractice POST: ret=0x%llx des=%d has=%d arena=%d",
              (unsigned long long)ret, (int)desired_loc, (int)has_desired, (int)arena_id);
    return ret;
}

static int InstallGetArenaNetModeHook(void) {
    if (!VerifySignature("GetArenaNetMode", ADDR_GET_ARENA_NET_MODE,
                         SIG_GET_ARENA_NET_MODE, SIG_GET_ARENA_NET_MODE_LEN)) {
        return 0;
    }
    if (!InstallRawTrampolineHook("GetArenaNetMode", ADDR_GET_ARENA_NET_MODE,
                                  SIG_GET_ARENA_NET_MODE, SIG_GET_ARENA_NET_MODE_LEN,
                                  (const void*)&Hook_GetArenaNetMode, &g_netmode_trampoline)) {
        return 0;
    }
    g_orig_get_arena_net_mode = (FnGetArenaNetMode)g_netmode_trampoline;
    return 1;
}

static int InstallTkWorldActivateHook(void) {
    if (!VerifySignature("TkWorld_ActivateMenu", ADDR_TKWORLD_ACTIVATE_MENU,
                         SIG_TKWORLD_ACTIVATE_MENU, SIG_TKWORLD_ACTIVATE_MENU_LEN)) {
        return 0;
    }
    uint8_t *tramp = (uint8_t*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) {
        BridgeLog("ERROR: VirtualAlloc failed for TkWorld_ActivateMenu trampoline (%lu)", GetLastError());
        return 0;
    }
    /* Relocate mov dword [0x143f7a984], edi in 18-byte prologue using rax (overwritten at 0x141702102 call):
     * 48 89 5C 24 08             mov [rsp+8], rbx
     * 57                         push rdi
     * 48 83 EC 60                sub rsp, 0x60
     * 33 FF                      xor edi, edi
     * 48 B8 <ADDR_TKWORLD_FLAG_984>  movabs rax, 0x143f7a984
     * 89 38                      mov dword [rax], edi
     * FF 25 00 00 00 00 <ret>    jmp 0x141702102
     */
    size_t pos = 0;
    tramp[pos++] = 0x48; tramp[pos++] = 0x89; tramp[pos++] = 0x5C; tramp[pos++] = 0x24; tramp[pos++] = 0x08;
    tramp[pos++] = 0x57;
    tramp[pos++] = 0x48; tramp[pos++] = 0x83; tramp[pos++] = 0xEC; tramp[pos++] = 0x60;
    tramp[pos++] = 0x33; tramp[pos++] = 0xFF;
    tramp[pos++] = 0x48; tramp[pos++] = 0xB8;
    uint64_t flag_va = (uint64_t)ADDR_TKWORLD_FLAG_984;
    memcpy(&tramp[pos], &flag_va, sizeof(uint64_t));
    pos += sizeof(uint64_t);
    tramp[pos++] = 0x89; tramp[pos++] = 0x38;
    tramp[pos++] = 0xFF; tramp[pos++] = 0x25;
    tramp[pos++] = 0x00; tramp[pos++] = 0x00; tramp[pos++] = 0x00; tramp[pos++] = 0x00;
    uint64_t ret_addr = (uint64_t)(ADDR_TKWORLD_ACTIVATE_MENU + SIG_TKWORLD_ACTIVATE_MENU_LEN);
    memcpy(&tramp[pos], &ret_addr, sizeof(uint64_t));
    pos += sizeof(uint64_t);
    FlushInstructionCache(GetCurrentProcess(), tramp, 64);

    if (!WriteAbsoluteJumpPatch("TkWorld_ActivateMenu", ADDR_TKWORLD_ACTIVATE_MENU,
                                SIG_TKWORLD_ACTIVATE_MENU_LEN,
                                (const void*)&Hook_TkWorld_ActivateMenu)) {
        VirtualFree(tramp, 0, MEM_RELEASE);
        return 0;
    }
    g_tkworld_activate_trampoline = tramp;
    g_orig_tkworld_activate_menu = (FnTkWorldActivateMenu)(void*)tramp;
    BridgeLog("OK: Hooked TkWorld_ActivateMenu (0x%llx) -> %p (tramp=%p, len=%zu)",
              (unsigned long long)ADDR_TKWORLD_ACTIVATE_MENU,
              (void*)&Hook_TkWorld_ActivateMenu, tramp, pos);
    return 1;
}

static int InstallPreludePracticeHook(void) {
    if (!VerifySignature("PreludeLanding_GoToPractice", ADDR_PRELUDE_GO_TO_PRACTICE,
                         SIG_PRELUDE_GO_TO_PRACTICE, SIG_PRELUDE_GO_TO_PRACTICE_LEN)) {
        return 0;
    }
    uint8_t *tramp = (uint8_t*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) {
        BridgeLog("ERROR: VirtualAlloc failed for PreludeLanding_GoToPractice trampoline (%lu)", GetLastError());
        return 0;
    }
    /* Relocate the two RIP-relative calls in 17-byte prologue:
     * 48 83 EC 48                  sub rsp, 0x48
     * 48 B8 <ADDR_GET_STORY_DATA>  movabs rax, 0x1411c2de0
     * FF D0                        call rax
     * 48 8B C8                     mov rcx, rax
     * 48 B8 <ADDR_GET_STORY_PHASE> movabs rax, 0x1411d8880
     * FF D0                        call rax
     * FF 25 00 00 00 00 <ret>      jmp 0x1405c17d1
     */
    size_t pos = 0;
    tramp[pos++] = 0x48; tramp[pos++] = 0x83; tramp[pos++] = 0xEC; tramp[pos++] = 0x48;
    tramp[pos++] = 0x48; tramp[pos++] = 0xB8;
    uint64_t get_sd_va = (uint64_t)ADDR_GET_STORY_DATA;
    memcpy(&tramp[pos], &get_sd_va, sizeof(uint64_t));
    pos += sizeof(uint64_t);
    tramp[pos++] = 0xFF; tramp[pos++] = 0xD0;
    tramp[pos++] = 0x48; tramp[pos++] = 0x8B; tramp[pos++] = 0xC8;
    tramp[pos++] = 0x48; tramp[pos++] = 0xB8;
    uint64_t get_phase_va = (uint64_t)ADDR_GET_STORY_PHASE;
    memcpy(&tramp[pos], &get_phase_va, sizeof(uint64_t));
    pos += sizeof(uint64_t);
    tramp[pos++] = 0xFF; tramp[pos++] = 0xD0;
    tramp[pos++] = 0xFF; tramp[pos++] = 0x25;
    tramp[pos++] = 0x00; tramp[pos++] = 0x00; tramp[pos++] = 0x00; tramp[pos++] = 0x00;
    uint64_t ret_addr = (uint64_t)(ADDR_PRELUDE_GO_TO_PRACTICE + SIG_PRELUDE_GO_TO_PRACTICE_LEN);
    memcpy(&tramp[pos], &ret_addr, sizeof(uint64_t));
    pos += sizeof(uint64_t);
    FlushInstructionCache(GetCurrentProcess(), tramp, 64);

    if (!WriteAbsoluteJumpPatch("PreludeLanding_GoToPractice", ADDR_PRELUDE_GO_TO_PRACTICE,
                                SIG_PRELUDE_GO_TO_PRACTICE_LEN,
                                (const void*)&Hook_PreludeLanding_GoToPractice)) {
        VirtualFree(tramp, 0, MEM_RELEASE);
        return 0;
    }
    g_prelude_practice_trampoline = tramp;
    g_orig_prelude_go_to_practice = (FnPreludeGoToPractice)(void*)tramp;
    BridgeLog("OK: Hooked PreludeLanding_GoToPractice (0x%llx) -> %p (tramp=%p, len=%zu)",
              (unsigned long long)ADDR_PRELUDE_GO_TO_PRACTICE,
              (void*)&Hook_PreludeLanding_GoToPractice, tramp, pos);
    return 1;
}

static int InstallStoryPracticeVtableHook(void) {
    uint64_t slot_val = 0;
    if (!SafeReadU64(ADDR_STORY_GOTO_PRACTICE_VSLOT, &slot_val) ||
        slot_val != ADDR_STORY_GOTO_PRACTICE) {
        BridgeLog("ERROR: Story_GoToPractice vslot mismatch (got 0x%llx, expected 0x%llx)",
                  (unsigned long long)slot_val, (unsigned long long)ADDR_STORY_GOTO_PRACTICE);
        return 0;
    }
    if (!VerifySignature("Story_GoToPractice", ADDR_STORY_GOTO_PRACTICE,
                         SIG_STORY_GOTO_PRACTICE, SIG_STORY_GOTO_PRACTICE_LEN)) {
        return 0;
    }
    DWORD old_prot = 0;
    if (!VirtualProtect((LPVOID)ADDR_STORY_GOTO_PRACTICE_VSLOT, sizeof(uint64_t),
                        PAGE_READWRITE, &old_prot)) {
        BridgeLog("ERROR: VirtualProtect failed for Story_GoToPractice vslot (%lu)", GetLastError());
        return 0;
    }
    g_orig_story_go_to_practice = (FnStoryGoToPractice)ADDR_STORY_GOTO_PRACTICE;
    *(volatile uint64_t*)ADDR_STORY_GOTO_PRACTICE_VSLOT = (uint64_t)(uintptr_t)&Hook_Story_GoToPractice;
    VirtualProtect((LPVOID)ADDR_STORY_GOTO_PRACTICE_VSLOT, sizeof(uint64_t), old_prot, &old_prot);
    BridgeLog("OK: Hooked Story_GoToPractice vslot (0x%llx -> 0x%llx) -> %p",
              (unsigned long long)ADDR_STORY_GOTO_PRACTICE_VSLOT,
              (unsigned long long)ADDR_STORY_GOTO_PRACTICE,
              (void*)&Hook_Story_GoToPractice);
    return 1;
}

/* Force offline/post-live content season into [1..7] so stages with missing _s08.._s10 assets fall back to Season 1. */
__attribute__((noinline))
static int Hook_GetContentSeasonNumber(void) {
    int orig = g_orig_get_content_season();
    InterlockedExchange(&g_season_last_orig, (LONG)orig);
    if (g_cfg.offline_practice_fix && (orig < 1 || orig > OFFLINE_MAX_SAFE_SEASON)) {
        InterlockedIncrement64(&g_season_clamped_count);
        if (InterlockedCompareExchange(&g_season_clamp_logged, 1, 0) == 0) {
            int64_t s0_ts = 0, s7_ts = 0, s9_ts = 0;
            int32_t s0_fl = 0, s7_fl = 0, s9_fl = 0;
            SafeReadU64(ADDR_SEASON_TABLE + 0U * 0x18U, (uint64_t*)&s0_ts);
            SafeReadI32(ADDR_SEASON_TABLE + 0U * 0x18U + 8U, &s0_fl);
            SafeReadU64(ADDR_SEASON_TABLE + 7U * 0x18U, (uint64_t*)&s7_ts);
            SafeReadI32(ADDR_SEASON_TABLE + 7U * 0x18U + 8U, &s7_fl);
            SafeReadU64(ADDR_SEASON_TABLE + 9U * 0x18U, (uint64_t*)&s9_ts);
            SafeReadI32(ADDR_SEASON_TABLE + 9U * 0x18U + 8U, &s9_fl);
            BridgeLog("INFO: GetContentSeasonNumber clamped offline season (%d -> %d) [tbl s1=(%lld,%d) s8=(%lld,%d) s10=(%lld,%d)]",
                      orig, OFFLINE_SAFE_SEASON,
                      (long long)s0_ts, (int)s0_fl,
                      (long long)s7_ts, (int)s7_fl,
                      (long long)s9_ts, (int)s9_fl);
        }
        return OFFLINE_SAFE_SEASON;
    }
    return orig;
}

static int InstallGetContentSeasonHook(void) {
    if (!VerifySignature("GetContentSeasonNumber", ADDR_GET_CONTENT_SEASON,
                         SIG_GET_CONTENT_SEASON, SIG_GET_CONTENT_SEASON_LEN)) {
        return 0;
    }
    uint8_t *tramp = (uint8_t*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) {
        BridgeLog("ERROR: VirtualAlloc failed for GetContentSeasonNumber trampoline (%lu)", GetLastError());
        return 0;
    }
    /* Relocate sub rsp, 0x28 + call 0x141e50a50 + mov rcx, rax + lea rdx, [rsp+0x30] (17B):
     * 48 83 EC 28                     sub rsp, 0x28
     * 48 B8 <ADDR_GET_TIME_SINGLETON> movabs rax, 0x141e50a50
     * FF D0                           call rax
     * 48 8B C8                        mov rcx, rax
     * 48 8D 54 24 30                  lea rdx, [rsp+0x30]
     * FF 25 00 00 00 00 <ret>         jmp 0x14041f631
     */
    size_t pos = 0;
    tramp[pos++] = 0x48; tramp[pos++] = 0x83; tramp[pos++] = 0xEC; tramp[pos++] = 0x28;
    tramp[pos++] = 0x48; tramp[pos++] = 0xB8;
    uint64_t time_fn_va = (uint64_t)ADDR_GET_TIME_SINGLETON;
    memcpy(&tramp[pos], &time_fn_va, sizeof(uint64_t));
    pos += sizeof(uint64_t);
    tramp[pos++] = 0xFF; tramp[pos++] = 0xD0;
    tramp[pos++] = 0x48; tramp[pos++] = 0x8B; tramp[pos++] = 0xC8;
    tramp[pos++] = 0x48; tramp[pos++] = 0x8D; tramp[pos++] = 0x54; tramp[pos++] = 0x24; tramp[pos++] = 0x30;
    tramp[pos++] = 0xFF; tramp[pos++] = 0x25;
    tramp[pos++] = 0x00; tramp[pos++] = 0x00; tramp[pos++] = 0x00; tramp[pos++] = 0x00;
    uint64_t ret_addr = (uint64_t)(ADDR_GET_CONTENT_SEASON + SIG_GET_CONTENT_SEASON_LEN);
    memcpy(&tramp[pos], &ret_addr, sizeof(uint64_t));
    pos += sizeof(uint64_t);
    FlushInstructionCache(GetCurrentProcess(), tramp, 64);

    if (!WriteAbsoluteJumpPatch("GetContentSeasonNumber", ADDR_GET_CONTENT_SEASON,
                                SIG_GET_CONTENT_SEASON_LEN,
                                (const void*)&Hook_GetContentSeasonNumber)) {
        VirtualFree(tramp, 0, MEM_RELEASE);
        return 0;
    }
    g_season_trampoline = tramp;
    g_orig_get_content_season = (FnGetContentSeason)(void*)tramp;
    BridgeLog("OK: Hooked GetContentSeasonNumber (0x%llx) -> %p (tramp=%p, len=%zu)",
              (unsigned long long)ADDR_GET_CONTENT_SEASON,
              (void*)&Hook_GetContentSeasonNumber, tramp, pos);
    return 1;
}

static void SafeCopyAscii(uintptr_t ptr, char *dst, size_t dst_sz) {
    if (!dst || dst_sz == 0) return;
    dst[0] = '\0';
    if (ptr < 0x10000ULL) return;
    size_t i = 0;
    while (i + 1 < dst_sz) {
        if (!IsReadablePtr(ptr + i, 1)) break;
        unsigned char c = *(const volatile unsigned char*)(ptr + i);
        if (c == '\0') break;
        if (c < 0x20U || c >= 0x7FU || c == '"' || c == '\\') {
            dst[i] = '_';
        } else {
            dst[i] = (char)c;
        }
        i++;
    }
    dst[i] = '\0';
}

static void ReadLoaderItemInfo(uint64_t item_ptr, int32_t *out_status, uint32_t *out_file_crc,
                               char *out_name, size_t name_sz) {
    if (out_status) *out_status = -1;
    if (out_file_crc) *out_file_crc = 0;
    if (out_name && name_sz > 0) out_name[0] = '\0';
    if (item_ptr < 0x10000ULL || !IsReadablePtr((uintptr_t)item_ptr, 0x20U)) return;

    if (out_status) {
        SafeReadI32((uintptr_t)item_ptr + OFF_LOADITEM_STATUS, out_status);
    }
    uint64_t vt = 0;
    if (!SafeReadU64((uintptr_t)item_ptr, &vt) || vt < 0x10000ULL ||
        !IsReadablePtr((uintptr_t)vt, 0x88U)) {
        return;
    }
    if (out_name && name_sz > 0) {
        uint64_t fn_name_addr = *(const volatile uint64_t*)(uintptr_t)(vt + 0x80U);
        if (fn_name_addr >= 0x10000ULL && IsReadablePtr((uintptr_t)fn_name_addr, 4)) {
            const char *name = ((FnLoadItemGetName)(uintptr_t)fn_name_addr)((void*)(uintptr_t)item_ptr);
            SafeCopyAscii((uintptr_t)name, out_name, name_sz);
        }
    }
    if (out_file_crc) {
        uint64_t fn_crc_addr = *(const volatile uint64_t*)(uintptr_t)(vt + 0x78U);
        if (fn_crc_addr >= 0x10000ULL && IsReadablePtr((uintptr_t)fn_crc_addr, 4)) {
            uint32_t tmp_crc = 0;
            uint32_t *res_crc = ((FnLoadItemGetFileCrc)(uintptr_t)fn_crc_addr)(
                (void*)(uintptr_t)item_ptr, &tmp_crc);
            *out_file_crc = (res_crc && IsReadablePtr((uintptr_t)res_crc, sizeof(uint32_t)))
                ? *res_crc : tmp_crc;
        }
    }
}

static void ProbeLoaderSummary(uint64_t loader, int has_started98, int32_t *out_started,
                               int32_t *out_state, int32_t *out_status64,
                               int32_t *out_done, int32_t *out_total, int32_t *out_failed,
                               int32_t *out_cur_status, uint32_t *out_cur_crc,
                               char *out_cur_name, size_t cur_name_sz) {
    if (out_started) *out_started = -1;
    if (out_state) *out_state = -1;
    if (out_status64) *out_status64 = -1;
    if (out_done) *out_done = -1;
    if (out_total) *out_total = -1;
    if (out_failed) *out_failed = -1;
    if (out_cur_status) *out_cur_status = -1;
    if (out_cur_crc) *out_cur_crc = 0;
    if (out_cur_name && cur_name_sz > 0) out_cur_name[0] = '\0';
    if (loader < 0x10000ULL || !IsReadablePtr((uintptr_t)loader, has_started98 ? 0xa0U : 0x38U)) {
        return;
    }

    int32_t total = 0, done = 0;
    if (out_state) SafeReadI32((uintptr_t)loader + OFF_LOADER_STATE, out_state);
    if (SafeReadI32((uintptr_t)loader + OFF_LOADER_TOTAL, &total) && out_total) *out_total = total;
    if (SafeReadI32((uintptr_t)loader + OFF_LOADER_DONE, &done) && out_done) *out_done = done;
    if (out_failed) SafeReadI32((uintptr_t)loader + OFF_LOADER_FAILED, out_failed);
    if (has_started98) {
        if (out_started) SafeReadI32((uintptr_t)loader + OFF_LOADER_STARTED_98, out_started);
        if (out_status64) SafeReadI32((uintptr_t)loader + OFF_LOADER_STATUS_64, out_status64);
    }

    uint64_t item = 0;
    SafeReadU64((uintptr_t)loader + OFF_LOADER_CUR_ITEM, &item);
    if (item == 0 && !has_started98) {
        SafeReadU64((uintptr_t)loader + 0x30U, &item);
    }
    if (item == 0 && total > 0 && done >= 0 && done < total) {
        uint64_t items_arr = 0;
        if (SafeReadU64((uintptr_t)loader + 0x10U, &items_arr) && items_arr >= 0x10000ULL &&
            IsReadablePtr((uintptr_t)items_arr + (size_t)done * sizeof(uint64_t), sizeof(uint64_t))) {
            SafeReadU64((uintptr_t)items_arr + (size_t)done * sizeof(uint64_t), &item);
        }
    }
    ReadLoaderItemInfo(item, out_cur_status, out_cur_crc, out_cur_name, cur_name_sz);
}

__attribute__((noinline))
static int Hook_WS_IsLoadFinished(void *ws) {
    int ret = g_orig_ws_is_load_finished(ws);

    static ULONGLONG s_m7_start = 0;
    static int s_m7_log_stage = 0;
    static int s_logged_ok = 0;

    if (ret != 0) {
        if (!s_logged_ok) {
            s_logged_ok = 1;
            int32_t m_state = -1;
            if (ws) SafeReadI32((uintptr_t)ws + OFF_WS_MSTATE, &m_state);
            BridgeLog("OK: WS::IsLoadFinished returned %d (ws_m=%d)", ret, (int)m_state);
        }
        s_m7_start = 0;
        s_m7_log_stage = 0;
        g_ws_m7_diag.last_ret = ret;
        return ret;
    }

    s_logged_ok = 0;
    int32_t m_state = -1;
    if (ws) SafeReadI32((uintptr_t)ws + OFF_WS_MSTATE, &m_state);
    if (m_state != 7) {
        s_m7_start = 0;
        s_m7_log_stage = 0;
        return ret;
    }

    ULONGLONG now = GetTickCount64();
    if (s_m7_start == 0) {
        s_m7_start = now;
    }
    ULONGLONG elapsed = now - s_m7_start;
    int should_probe = 0;
    if (s_m7_log_stage == 0 && elapsed >= 5000ULL) {
        s_m7_log_stage = 1;
        should_probe = 1;
    } else if (s_m7_log_stage == 1 && elapsed >= 12000ULL) {
        s_m7_log_stage = 2;
        should_probe = 1;
    }
    if (!should_probe) {
        return ret;
    }

    WsM7Diag m;
    memset(&m, 0, sizeof(m));
    m.valid = 1;
    m.last_ret = 0;
    m.sub60_ret = -1;
    m.sub60_state = -1;
    m.sub60_done = -1;
    m.sub60_total = -1;
    m.sub60_failed = -1;
    m.sub60_cur_status = -1;
    m.myplayer_active = -1;
    m.ci_loading = -1;
    m.lp_dirty = -1;
    m.lp_ready_fn = -1;
    m.sub38_ret = -1;
    m.s258_started = -1;
    m.s258_status = -1;
    m.s258_done = -1;
    m.s258_total = -1;
    m.s258_failed = -1;
    m.s1c0_started = -1;
    m.s1c0_status = -1;
    m.s1c0_done = -1;
    m.s1c0_total = -1;
    m.s1c0_failed = -1;

    /* Probe A: sub60 loader */
    uint64_t sub60 = 0;
    if (ws && SafeReadU64((uintptr_t)ws + OFF_WS_SUB60, &sub60) && sub60 >= 0x10000ULL) {
        uint64_t vt = 0;
        if (SafeReadU64((uintptr_t)sub60, &vt) && vt >= 0x10000ULL &&
            IsReadablePtr((uintptr_t)vt, 0x90U)) {
            uint64_t fn_addr = *(const volatile uint64_t*)(uintptr_t)(vt + 0x88U);
            if (fn_addr >= 0x10000ULL && IsReadablePtr((uintptr_t)fn_addr, 4)) {
                m.sub60_ret = ((FnSub60GetState)(uintptr_t)fn_addr)((void*)(uintptr_t)sub60);
            }
        }
        ProbeLoaderSummary(sub60, 0, NULL, &m.sub60_state, NULL,
                           &m.sub60_done, &m.sub60_total, &m.sub60_failed,
                           &m.sub60_cur_status, &m.sub60_cur_file_crc,
                           m.sub60_cur_name, sizeof(m.sub60_cur_name));
    }

    /* Probe B: local_player / PlayerContainer / CharacterInstance */
    SafeReadI32(ADDR_MYPLAYER_ACTIVE_FLAG, &m.myplayer_active);
    uint64_t pm = 0, lp = 0, pc = 0, ci = 0;
    if (ws && SafeReadU64((uintptr_t)ws + OFF_WS_PLAYER_MGR, &pm) && pm >= 0x10000ULL) {
        m.pm_ok = 1;
        if (SafeReadU64((uintptr_t)pm + OFF_PM_LOCAL_PLAYER, &lp) && lp >= 0x10000ULL) {
            m.lp_ok = 1;
            uint8_t dirty = 0;
            if (SafeReadU8((uintptr_t)lp + OFF_LP_APPEARANCE_DIRTY, &dirty)) {
                m.lp_dirty = (int)dirty;
            }
            m.lp_ready_fn = ((FnPlayerIsReady)ADDR_PLAYER_IS_READY)((void*)(uintptr_t)lp);
            if (SafeReadU64((uintptr_t)lp + OFF_LP_PLAYER_CONTAINER, &pc) && pc >= 0x10000ULL) {
                m.pc_ok = 1;
                m.ci_loading = ((FnPcIsLoading)ADDR_PC_IS_LOADING)((void*)(uintptr_t)pc);
                if (SafeReadU64((uintptr_t)pc + OFF_PC_CHAR_INSTANCE, &ci) && ci >= 0x10000ULL) {
                    m.ci_ok = 1;
                    uint64_t civt = 0;
                    if (SafeReadU64((uintptr_t)ci, &civt) && civt >= 0x10000ULL &&
                        IsReadablePtr((uintptr_t)civt, 0xc0U)) {
                        uint64_t fn_crc = *(const volatile uint64_t*)(uintptr_t)(civt + 0xb8U);
                        if (fn_crc >= 0x10000ULL && IsReadablePtr((uintptr_t)fn_crc, 4)) {
                            uint32_t out_crc = 0;
                            uint32_t *res_crc = ((FnCiGetStateCrc)(uintptr_t)fn_crc)(
                                (void*)(uintptr_t)ci, &out_crc, 0);
                            m.ci_state_crc = res_crc ? *res_crc : out_crc;
                        }
                    }
                }
            }
        }
    }

    /* Probe C: sub38 activity loaders and children */
    char s258_cur_name[64] = {0};
    char s1c0_cur_name[64] = {0};
    uint32_t s258_cur_crc = 0, s1c0_cur_crc = 0;
    int32_t s258_cur_st = -1, s1c0_cur_st = -1;
    int s258_ret = -1, s1c0_ret = -1;
    uint64_t sub38 = 0;
    if (ws && SafeReadU64((uintptr_t)ws + OFF_WS_SUB38, &sub38) && sub38 >= 0x10000ULL) {
        m.sub38_ret = ((FnSub38IsLoaded)ADDR_SUB38_IS_LOADED)((void*)(uintptr_t)sub38, 0);
        uint64_t s258 = 0, s1c0 = 0;
        if (SafeReadU64((uintptr_t)sub38 + OFF_SUB38_LOADER_258, &s258)) {
            uint64_t lvt = 0;
            if (s258 >= 0x10000ULL && SafeReadU64((uintptr_t)s258, &lvt) &&
                lvt >= 0x10000ULL && IsReadablePtr((uintptr_t)lvt, 0xc8U)) {
                uint64_t fn_c0 = *(const volatile uint64_t*)(uintptr_t)(lvt + 0xc0U);
                if (fn_c0 >= 0x10000ULL && IsReadablePtr((uintptr_t)fn_c0, 4)) {
                    s258_ret = ((FnLoaderIsDone)(uintptr_t)fn_c0)((void*)(uintptr_t)s258);
                }
            }
            ProbeLoaderSummary(s258, 1, &m.s258_started, NULL, &m.s258_status,
                               &m.s258_done, &m.s258_total, &m.s258_failed,
                               &s258_cur_st, &s258_cur_crc,
                               s258_cur_name, sizeof(s258_cur_name));
        }
        if (SafeReadU64((uintptr_t)sub38 + OFF_SUB38_LOADER_1C0, &s1c0)) {
            uint64_t lvt = 0;
            if (s1c0 >= 0x10000ULL && SafeReadU64((uintptr_t)s1c0, &lvt) &&
                lvt >= 0x10000ULL && IsReadablePtr((uintptr_t)lvt, 0xc8U)) {
                uint64_t fn_c0 = *(const volatile uint64_t*)(uintptr_t)(lvt + 0xc0U);
                if (fn_c0 >= 0x10000ULL && IsReadablePtr((uintptr_t)fn_c0, 4)) {
                    s1c0_ret = ((FnLoaderIsDone)(uintptr_t)fn_c0)((void*)(uintptr_t)s1c0);
                }
            }
            ProbeLoaderSummary(s1c0, 1, &m.s1c0_started, NULL, &m.s1c0_status,
                               &m.s1c0_done, &m.s1c0_total, &m.s1c0_failed,
                               &s1c0_cur_st, &s1c0_cur_crc,
                               s1c0_cur_name, sizeof(s1c0_cur_name));
        }
        int32_t cnt = 0;
        uint64_t arr = 0;
        if (SafeReadI32((uintptr_t)sub38 + OFF_SUB38_CHILD_COUNT, &cnt) && cnt > 0 &&
            SafeReadU64((uintptr_t)sub38 + OFF_SUB38_CHILD_ARR, &arr) && arr >= 0x10000ULL) {
            int scan = (cnt > 64) ? 64 : cnt;
            if (IsReadablePtr((uintptr_t)arr, (size_t)scan * sizeof(uint64_t))) {
                const uint64_t *ptrs = (const uint64_t*)(uintptr_t)arr;
                int logged_children = 0;
                for (int i = 0; i < scan; i++) {
                    uint64_t child = ptrs[i];
                    int32_t f208 = 0;
                    if (child < 0x10000ULL ||
                        !SafeReadI32((uintptr_t)child + OFF_ACT_PRELOAD_FLAG, &f208) ||
                        f208 == 0) {
                        continue;
                    }
                    int c_v160 = -1;
                    uint64_t child_vt = 0;
                    if (SafeReadU64((uintptr_t)child, &child_vt) && child_vt >= 0x10000ULL &&
                        IsReadablePtr((uintptr_t)child_vt, 0x168U)) {
                        uint64_t fn160 = *(const volatile uint64_t*)(uintptr_t)(child_vt + 0x160U);
                        if (fn160 >= 0x10000ULL && IsReadablePtr((uintptr_t)fn160, 4)) {
                            c_v160 = ((FnActivityIsLoaded)(uintptr_t)fn160)((void*)(uintptr_t)child);
                        }
                    }
                    uint64_t cl = 0;
                    SafeReadU64((uintptr_t)child + OFF_SUB38_LOADER_1C0, &cl);
                    int32_t c_run = -1, c_st = -1, c_done = -1, c_tot = -1, c_fail = -1, c_cur_st = -1;
                    uint32_t c_cur_crc = 0;
                    char c_cur_name[64] = {0};
                    ProbeLoaderSummary(cl, 1, &c_run, NULL, &c_st, &c_done, &c_tot, &c_fail,
                                       &c_cur_st, &c_cur_crc, c_cur_name, sizeof(c_cur_name));
                    if (c_v160 == 0 || cl < 0x10000ULL || c_run == 0 || c_st == 2) {
                        uint32_t child_crc = 0;
                        char child_name[64] = {0};
                        SafeReadU32((uintptr_t)child + OFF_ACT_CRC, &child_crc);
                        SafeCopyAscii((uintptr_t)child + OFF_ACT_NAME, child_name, sizeof(child_name));
                        if (m.stuck_child_count == 0) {
                            m.first_stuck_child_crc = child_crc;
                            snprintf(m.first_stuck_child_name, sizeof(m.first_stuck_child_name),
                                     "%s", child_name);
                        }
                        m.stuck_child_count++;
                        if (logged_children < 8) {
                            logged_children++;
                            if (child_vt == VTABLE_ACTIVITY2_ARENA) {
                                char stage_name[64] = {0};
                                int32_t st3c0 = -1, rdy5910 = -1;
                                SafeCopyAscii((uintptr_t)child + OFF_ARENA_STAGE_NAME, stage_name, sizeof(stage_name));
                                SafeReadI32((uintptr_t)child + OFF_ARENA_STAGE_STATE, &st3c0);
                                SafeReadI32((uintptr_t)child + OFF_ARENA_STAGE_READY, &rdy5910);
                                BridgeLog("WARN: WS_M7 STUCK CHILD[%d]: crc=0x%08X name=\"%s\" vt=0x%llx v160=%d f208=%d arena=(stage=\"%s\" st3c0=%d rdy5910=%d) load=(run=%d st=%d %d/%d fail=%d cur=\"%s\" file=0x%08X)",
                                          i, (unsigned)child_crc, child_name,
                                          (unsigned long long)child_vt, c_v160, (int)f208,
                                          stage_name, (int)st3c0, (int)rdy5910,
                                          (int)c_run, (int)c_st, (int)c_done, (int)c_tot, (int)c_fail,
                                          c_cur_name, (unsigned)c_cur_crc);
                            } else if (child_vt == VTABLE_ACTIVITY2_TPF) {
                                int32_t cnt388 = -1, cnt408 = -1;
                                SafeReadI32((uintptr_t)child + OFF_TPF_NPC_COUNT_388, &cnt388);
                                SafeReadI32((uintptr_t)child + OFF_TPF_NPC_COUNT_408, &cnt408);
                                BridgeLog("WARN: WS_M7 STUCK CHILD[%d]: crc=0x%08X name=\"%s\" vt=0x%llx v160=%d f208=%d tpf=(cnt388=%d cnt408=%d) load=(run=%d st=%d %d/%d fail=%d cur=\"%s\" file=0x%08X)",
                                          i, (unsigned)child_crc, child_name,
                                          (unsigned long long)child_vt, c_v160, (int)f208,
                                          (int)cnt388, (int)cnt408,
                                          (int)c_run, (int)c_st, (int)c_done, (int)c_tot, (int)c_fail,
                                          c_cur_name, (unsigned)c_cur_crc);
                            } else {
                                BridgeLog("WARN: WS_M7 STUCK CHILD[%d]: crc=0x%08X name=\"%s\" vt=0x%llx v160=%d f208=%d load=(run=%d st=%d %d/%d fail=%d cur=\"%s\" file=0x%08X)",
                                          i, (unsigned)child_crc, child_name,
                                          (unsigned long long)child_vt, c_v160, (int)f208,
                                          (int)c_run, (int)c_st, (int)c_done, (int)c_tot, (int)c_fail,
                                          c_cur_name, (unsigned)c_cur_crc);
                            }
                        }
                    }
                }
            }
        }
    }

    m.sub60_cur_name[sizeof(m.sub60_cur_name) - 1] = '\0';
    m.first_stuck_child_name[sizeof(m.first_stuck_child_name) - 1] = '\0';
    g_ws_m7_diag = m;

    BridgeLog("WARN: WS_M7 IsLoadFinished=0 (t=%llums): A_sub60=(ret=%d st=%d %d/%d fail=%d curSt=%d cur=\"%s\" file=0x%08X) B_lp=(act=%d pm=%d lp=%d pc=%d ci=%d ciLoad=%d ciCrc=0x%08X dirty=%d lpRdy=%d) C_sub38=(ret=%d s258Ret=%d s1c0Ret=%d s258=[run=%d st=%d %d/%d fail=%d cur=\"%s\"] s1c0=[run=%d st=%d %d/%d fail=%d cur=\"%s\"] stuckKids=%d)",
              (unsigned long long)elapsed,
              m.sub60_ret, (int)m.sub60_state, (int)m.sub60_done, (int)m.sub60_total,
              (int)m.sub60_failed, (int)m.sub60_cur_status, m.sub60_cur_name, (unsigned)m.sub60_cur_file_crc,
              (int)m.myplayer_active, m.pm_ok, m.lp_ok, m.pc_ok, m.ci_ok, m.ci_loading,
              (unsigned)m.ci_state_crc, m.lp_dirty, m.lp_ready_fn,
              m.sub38_ret, s258_ret, s1c0_ret,
              (int)m.s258_started, (int)m.s258_status, (int)m.s258_done, (int)m.s258_total, (int)m.s258_failed, s258_cur_name,
              (int)m.s1c0_started, (int)m.s1c0_status, (int)m.s1c0_done, (int)m.s1c0_total, (int)m.s1c0_failed, s1c0_cur_name,
              m.stuck_child_count);
    return ret;
}

static int InstallWsIsLoadFinishedHook(void) {
    if (!VerifySignature("WS_IsLoadFinished", ADDR_WS_IS_LOAD_FINISHED,
                         SIG_WS_IS_LOAD_FINISHED, SIG_WS_IS_LOAD_FINISHED_LEN)) {
        return 0;
    }
    if (!VerifySignature("PC_IsLoading", ADDR_PC_IS_LOADING,
                         SIG_PC_IS_LOADING, SIG_PC_IS_LOADING_LEN)) {
        return 0;
    }
    if (!VerifySignature("PlayerIsReady", ADDR_PLAYER_IS_READY,
                         SIG_PLAYER_IS_READY, SIG_PLAYER_IS_READY_LEN)) {
        return 0;
    }
    if (!VerifySignature("Sub38_IsLoaded", ADDR_SUB38_IS_LOADED,
                         SIG_SUB38_IS_LOADED, SIG_SUB38_IS_LOADED_LEN)) {
        return 0;
    }
    if (!InstallRawTrampolineHook("WS_IsLoadFinished", ADDR_WS_IS_LOAD_FINISHED,
                                  SIG_WS_IS_LOAD_FINISHED, SIG_WS_IS_LOAD_FINISHED_LEN,
                                  (const void*)&Hook_WS_IsLoadFinished, &g_ws_load_trampoline)) {
        return 0;
    }
    g_orig_ws_is_load_finished = (FnWsIsLoadFinished)g_ws_load_trampoline;
    return 1;
}

static void PollTkWorldDiagnostics(TkWorldDiag *d) {
    static int s_init = 0;
    static int32_t s_prev_tk = 0, s_prev_act = 0, s_prev_err = 0;
    static int32_t s_prev_arena = 0, s_prev_desired = 0, s_prev_ms = -1;
    static int32_t s_prev_l1e8 = -1, s_prev_tpf298 = -1, s_prev_tpf310 = -1;
    static ULONGLONG s_stall96_start = 0;
    static int s_stall96_logged = 0;

    memset(d, 0, sizeof(*d));
    d->online_profile_state = ReadOnlineProfileState();
    d->world_m_state = -1;
    d->world_arena_id = -1;
    d->mgr_sync_418 = -1;
    d->sub38_ready_1e0 = -1;
    d->sub38_load_1e8 = -1;
    d->child_count = -1;
    d->tpf_state_298 = -1;
    d->tpf_enter_310 = -1;
    d->tpf_type_488 = -1;
    d->gate3_state = -1;
    d->gate4_val = -1;
    d->practice_avail = -1;
    d->in_college = -1;
    d->in_gleague = -1;
    d->drafted = -1;
    d->prelude_over = -1;
    d->college_practice_flag = -1;

    SafeReadI32(ADDR_TKWORLD_STATE, &d->tk_state);
    SafeReadI32(ADDR_TKWORLD_ACTIVATED, &d->activated);
    SafeReadI32(ADDR_TKWORLD_ONLINE_ERR, &d->online_err);
    SafeReadI32(ADDR_TKWORLD_DESIRED_LOC, &d->desired_loc);
    SafeReadI32(ADDR_TKWORLD_HAS_DESIRED_LOC, &d->has_desired);
    SafeReadI32(ADDR_TKWORLD_ARENA_ID, &d->arena_id);

    float prog = 0.0f;
    if (SafeReadFloat(ADDR_TKWORLD_LOAD_PROGRESS, &prog)) {
        if (prog < 0.0f) prog = 0.0f;
        if (prog > 1.0f) prog = 1.0f;
        d->load_pct = (int)(prog * 100.0f + 0.5f);
    }

    uint64_t g3p = 0;
    if (SafeReadU64(ADDR_TKWORLD_GATE3_PTR, &g3p)) {
        d->gate3_ptr_nonzero = (g3p != 0ULL) ? 1 : 0;
    }
    SafeReadI32(ADDR_TKWORLD_GATE3_STATE, &d->gate3_state);
    SafeReadI32(ADDR_TKWORLD_GATE4_VAL, &d->gate4_val);

    uint64_t mgr = 0;
    if (SafeReadU64(ADDR_PTR_TKWORLD_MGR, &mgr) && mgr != 0) {
        SafeReadI32((uintptr_t)mgr + OFF_TKMGR_SYNC_418, &d->mgr_sync_418);
    }

    uint64_t ws = 0;
    if (SafeReadU64(ADDR_PTR_TKWORLD, &ws) && ws != 0) {
        SafeReadI32((uintptr_t)ws + OFF_WS_ARENA_ID, &d->world_arena_id);
        SafeReadI32((uintptr_t)ws + OFF_WS_MSTATE, &d->world_m_state);
        uint64_t sub38 = 0;
        if (SafeReadU64((uintptr_t)ws + OFF_WS_SUB38, &sub38) && sub38 != 0) {
            SafeReadI32((uintptr_t)sub38 + OFF_SUB38_READY_1E0, &d->sub38_ready_1e0);
            SafeReadI32((uintptr_t)sub38 + OFF_SUB38_LOAD_1E8, &d->sub38_load_1e8);
            SafeReadU32((uintptr_t)sub38 + OFF_SUB38_START_CRC, &d->sub38_start_crc);
            int32_t cnt = 0;
            uint64_t arr = 0;
            if (SafeReadI32((uintptr_t)sub38 + OFF_SUB38_CHILD_COUNT, &cnt) && cnt >= 0) {
                d->child_count = cnt;
                if (cnt > 0 && SafeReadU64((uintptr_t)sub38 + OFF_SUB38_CHILD_ARR, &arr) && arr != 0) {
                    int scan = (cnt > 64) ? 64 : cnt;
                    if (IsReadablePtr((uintptr_t)arr, (size_t)scan * sizeof(uint64_t))) {
                        const uint64_t *ptrs = (const uint64_t*)(uintptr_t)arr;
                        for (int i = 0; i < scan; i++) {
                            uint64_t child = ptrs[i];
                            uint32_t crc = 0;
                            if (child != 0 &&
                                SafeReadU32((uintptr_t)child + OFF_ACT_CRC, &crc) &&
                                crc == CRC_TEAM_PRACTICE_FACILITY) {
                                d->tpf_found = 1;
                                SafeReadI32((uintptr_t)child + OFF_TPF_STATE_298, &d->tpf_state_298);
                                SafeReadI32((uintptr_t)child + OFF_TPF_ENTER_310, &d->tpf_enter_310);
                                SafeReadI32((uintptr_t)child + OFF_TPF_TYPE_488, &d->tpf_type_488);
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    uintptr_t cd = GetCareerDataPtr();
    if (cd != 0) {
        uint8_t b = 0;
        if (SafeReadU8(cd + OFF_CD_PRACTICE_AVAIL, &b)) d->practice_avail = (int)b;
        SafeReadU32(cd + OFF_CD_PRACTICE_TYPE, &d->practice_type);
        SafeReadU32(cd + OFF_CD_STORY_EVENT, &d->career_event);
        uintptr_t sd = cd + OFF_CD_STORY_DATA;
        if (SafeReadU8(sd + OFF_SD_IN_COLLEGE, &b)) d->in_college = (int)b;
        if (SafeReadU8(sd + OFF_SD_IN_GLEAGUE, &b)) d->in_gleague = (int)b;
        if (SafeReadU8(sd + OFF_SD_DRAFTED, &b)) d->drafted = (int)b;
        if (SafeReadU8(sd + OFF_SD_PRELUDE_OVER, &b)) d->prelude_over = (int)b;
        SafeReadU32(sd + OFF_SD_NEXT_STATE, &d->story_next_state);
        if (SafeReadU8(sd + OFF_SD_COLLEGE_PRACTICE, &b)) d->college_practice_flag = (int)b;
    }

    int changed = (!s_init &&
                   (d->tk_state != 0 || d->activated != 0 || d->online_err != 0 ||
                    d->world_m_state != -1 || d->tpf_found != 0)) ||
                  (s_init &&
                   (d->tk_state != s_prev_tk ||
                    d->activated != s_prev_act ||
                    d->online_err != s_prev_err ||
                    d->arena_id != s_prev_arena ||
                    d->desired_loc != s_prev_desired ||
                    d->world_m_state != s_prev_ms ||
                    d->sub38_load_1e8 != s_prev_l1e8 ||
                    d->tpf_state_298 != s_prev_tpf298 ||
                    d->tpf_enter_310 != s_prev_tpf310));
    s_init = 1;
    s_prev_tk = d->tk_state;
    s_prev_act = d->activated;
    s_prev_err = d->online_err;
    s_prev_arena = d->arena_id;
    s_prev_desired = d->desired_loc;
    s_prev_ms = d->world_m_state;
    s_prev_l1e8 = d->sub38_load_1e8;
    s_prev_tpf298 = d->tpf_state_298;
    s_prev_tpf310 = d->tpf_enter_310;

    if (changed) {
        BridgeLog("TKWORLD: st=%d pct=%d%% arena=%d des=%d(has=%d) act=%d err=%d prof=%d ws=%d sub38=%d/%d tpf=(%d,%d,%d) next=0x%x colP=%d",
                  (int)d->tk_state, d->load_pct, (int)d->arena_id, (int)d->desired_loc, (int)d->has_desired,
                  (int)d->activated, (int)d->online_err, (int)d->online_profile_state,
                  (int)d->world_m_state, (int)d->sub38_ready_1e0, (int)d->sub38_load_1e8,
                  (int)d->tpf_state_298, (int)d->tpf_enter_310, (int)d->tpf_type_488,
                  (unsigned)d->story_next_state, d->college_practice_flag);
    }

    if (d->tk_state == 3 && d->load_pct >= 96) {
        ULONGLONG now = GetTickCount64();
        if (s_stall96_start == 0) {
            s_stall96_start = now;
        } else if (!s_stall96_logged && (now - s_stall96_start) >= 2500ULL) {
            s_stall96_logged = 1;
            BridgeLog("WARN: TK_WORLD stalled >=96%%: st=%d pct=%d arena=%d des=%d(has=%d) act=%d err=%d prof=%d ws_ar=%d ws_m=%d mgr418=%d sub38=(ready=%d load=%d crc=0x%08X cnt=%d) tpf=(found=%d 298=%d 310=%d 488=%d) g3=(ptr=%d st=%d) g4=%d cd=(ev=0x%X avail=%d type=%u col=%d gl=%d dr=%d prel=%d next=0x%x colP=%d)",
                      (int)d->tk_state, d->load_pct, (int)d->arena_id, (int)d->desired_loc, (int)d->has_desired,
                      (int)d->activated, (int)d->online_err, (int)d->online_profile_state,
                      (int)d->world_arena_id, (int)d->world_m_state, (int)d->mgr_sync_418,
                      (int)d->sub38_ready_1e0, (int)d->sub38_load_1e8, (unsigned)d->sub38_start_crc, (int)d->child_count,
                      d->tpf_found, (int)d->tpf_state_298, (int)d->tpf_enter_310, (int)d->tpf_type_488,
                      d->gate3_ptr_nonzero, (int)d->gate3_state, (int)d->gate4_val,
                      (unsigned)d->career_event, d->practice_avail, (unsigned)d->practice_type,
                      d->in_college, d->in_gleague, d->drafted, d->prelude_over,
                      (unsigned)d->story_next_state, d->college_practice_flag);
        }
    } else {
        s_stall96_start = 0;
        s_stall96_logged = 0;
    }
}

/* MyPLAYER Progression, Attributes & 99 OVR main-thread bridge */
typedef int   (*FnIsMainThread)(void);
typedef int   (*FnAttrHasLevels)(int attr_idx);
typedef int   (*FnAttrGetCapLevel)(int attr_idx);
typedef void  (*FnAttrSetLevel)(int attr_idx, int level);
typedef void  (*FnAttrSetLevelCapPct)(int attr_idx, float pct, int suppress_assert);
typedef float (*FnGetMaxEndGameProgress)(void);
typedef int   (*FnGetOverallDisplay)(const int *override_levels);
typedef void  (*FnSyncProgAttrsToPD)(void *playerdata);
typedef void  (*FnSyncPlayerDataRatings)(void *playerdata);
typedef void* (*FnGetModeMyPlayerPD)(void);
typedef int   (*FnGetMaxBadgeUpgradePts)(int cat, int exclude_extra);
typedef int   (*FnGetMaxBadgeLevel)(int pos, int arch, int badge_id);
typedef int   (*FnGetBadgeLevelCost)(int badge_id, int from_lvl, int to_lvl);

static volatile LONG g_attr_max_req_mode = 0; /* 0=idle, 1=build_cap_99, 2=unlock_all_caps_99 */
static volatile LONG g_attr_max_in_progress = 0;
static volatile LONG g_attr_max_done_seq = 0;
static volatile LONG g_attr_max_last_ok = 0;
static char g_attr_max_result_msg[192] = {0};

static volatile LONG g_live_ovr_valid = 0;
static volatile LONG g_live_ovr = 0;
static volatile LONG g_live_attrs_at_cap = 0;
static volatile LONG g_live_attrs_total = 0;
static volatile LONG g_live_upgrades_left = 0;
static volatile LONG g_live_endgame_x10 = 0;
static volatile LONG64 g_live_ovr_last_tick = 0;

static volatile LONG g_badge_auto_req_pending = 0;
static volatile LONG g_badge_auto_done_seq = 0;
static volatile LONG g_badge_auto_last_ok = 0;
static char g_badge_auto_result_msg[192] = {0};

static volatile LONG g_live_badge_meta_valid = 0;
static volatile LONG g_live_badge_base[4] = {0, 0, 0, 0};
static volatile LONG g_live_badge_pot[4] = {0, 0, 0, 0};
static volatile LONG g_live_badge_max_spend[4] = {0, 0, 0, 0};

static int VerifyBadgeSignatures(void) {
    if (!VerifySignature("IsMainThread", ADDR_IS_MAIN_THREAD, SIG_IS_MAIN_THREAD, SIG_IS_MAIN_THREAD_LEN)) return 0;
    if (!VerifySignature("GetMaxBadgeUpgradePts", ADDR_GET_MAX_BADGE_UPGRADE_PTS,
                         SIG_GET_MAX_BADGE_UPGRADE_PTS, SIG_GET_MAX_BADGE_UPGRADE_PTS_LEN)) return 0;
    if (!VerifySignature("GetMaxBadgeLevel", ADDR_GET_MAX_BADGE_LEVEL,
                         SIG_GET_MAX_BADGE_LEVEL, SIG_GET_MAX_BADGE_LEVEL_LEN)) return 0;
    if (!VerifySignature("GetBadgeLevelCost", ADDR_GET_BADGE_LEVEL_COST,
                         SIG_GET_BADGE_LEVEL_COST, SIG_GET_BADGE_LEVEL_COST_LEN)) return 0;
    if (!IsReadablePtr(ADDR_BADGE_CAT_TABLE, BADGE_TOTAL_COUNT * sizeof(int32_t))) {
        BridgeLog("ERROR: BadgeCatTable (0x%llx) not readable", (unsigned long long)ADDR_BADGE_CAT_TABLE);
        return 0;
    }
    BridgeLog("OK: Verified MyPLAYER badge calculation signatures");
    return 1;
}

static int VerifyProgressionSignatures(void) {
    if (!VerifySignature("IsMainThread", ADDR_IS_MAIN_THREAD, SIG_IS_MAIN_THREAD, SIG_IS_MAIN_THREAD_LEN)) return 0;
    if (!VerifySignature("GetAttrLevel", ADDR_GET_ATTR_LEVEL, SIG_GET_ATTR_LEVEL, SIG_GET_ATTR_LEVEL_LEN)) return 0;
    if (!VerifySignature("AttrHasLevels", ADDR_ATTR_HAS_LEVELS, SIG_ATTR_HAS_LEVELS, SIG_ATTR_HAS_LEVELS_LEN)) return 0;
    if (!VerifySignature("AttrGetCapLevel", ADDR_ATTR_GET_CAP_LEVEL, SIG_ATTR_GET_CAP_LEVEL, SIG_ATTR_GET_CAP_LEVEL_LEN)) return 0;
    if (!VerifySignature("AttrSetLevel", ADDR_ATTR_SET_LEVEL, SIG_ATTR_SET_LEVEL, SIG_ATTR_SET_LEVEL_LEN)) return 0;
    if (!VerifySignature("AttrSetLevelCapPct", ADDR_ATTR_SET_LEVEL_CAP_PCT, SIG_ATTR_SET_LEVEL_CAP_PCT, SIG_ATTR_SET_LEVEL_CAP_PCT_LEN)) return 0;
    if (!VerifySignature("GetMaxEndGameProgress", ADDR_GET_MAX_ENDGAME_PROGRESS, SIG_GET_MAX_ENDGAME_PROGRESS, SIG_GET_MAX_ENDGAME_PROGRESS_LEN)) return 0;
    if (!VerifySignature("GetOverallDisplay", ADDR_GET_OVERALL_DISPLAY, SIG_GET_OVERALL_DISPLAY, SIG_GET_OVERALL_DISPLAY_LEN)) return 0;
    if (!VerifySignature("SyncProgAttrsToPD", ADDR_SYNC_PROG_ATTRS_TO_PD, SIG_SYNC_PROG_ATTRS_TO_PD, SIG_SYNC_PROG_ATTRS_TO_PD_LEN)) return 0;
    if (!VerifySignature("SyncPlayerDataRatings", ADDR_SYNC_PLAYERDATA_RATINGS, SIG_SYNC_PLAYERDATA_RATINGS, SIG_SYNC_PLAYERDATA_RATINGS_LEN)) return 0;
    if (!VerifySignature("GetModeMyPlayerPD", ADDR_GET_MODE_MYPLAYER_PD, SIG_GET_MODE_MYPLAYER_PD, SIG_GET_MODE_MYPLAYER_PD_LEN)) return 0;
    BridgeLog("OK: Verified MyPLAYER progression/99-OVR signatures");
    return 1;
}

static int IsProgressionDataReady(uintptr_t *out_cd) {
    uintptr_t cd = GetCareerDataPtr();
    if (!cd || !IsWritablePtr(cd + OFF_CD_PROG_BASE, 0x1c0)) return 0;

    uint16_t height_tmm = 0;
    float weight = 0.0f;
    if (!SafeReadU16(cd + OFF_CD_PROG_HEIGHT_TENTHS_MM, &height_tmm) || height_tmm == 0) return 0;
    if (!SafeReadFloat(cd + OFF_CD_PROG_WEIGHT, &weight) || weight <= 0.0f) return 0;

    uint64_t mode_ctx = 0;
    uint64_t vt = 0;
    if (!SafeReadU64(ADDR_PTR_MODE_CTX, &mode_ctx) || mode_ctx == 0) return 0;
    if (!SafeReadU64((uintptr_t)mode_ctx, &vt) || !IsReadablePtr((uintptr_t)vt, 0x580)) return 0;

    if (out_cd) *out_cd = cd;
    return 1;
}

static void RefreshLiveOvrStatsMainThread(uintptr_t cd) {
    int ovr = ((FnGetOverallDisplay)ADDR_GET_OVERALL_DISPLAY)(NULL);
    int total = 0;
    int at_cap = 0;
    int left = 0;
    for (int i = 0; i < ATTR_MAX_COUNT; i++) {
        if (!((FnAttrHasLevels)ADDR_ATTR_HAS_LEVELS)(i)) continue;
        total++;
        int cur = ((FnGetAttrLevel)ADDR_GET_ATTR_LEVEL)(i);
        int cap = ((FnAttrGetCapLevel)ADDR_ATTR_GET_CAP_LEVEL)(i);
        if (cur >= cap) {
            at_cap++;
        } else {
            left += (cap - cur);
        }
    }
    float eg = 0.0f;
    SafeReadFloat(cd + OFF_CD_ENDGAME_PROGRESS, &eg);
    if (eg < 0.0f) eg = 0.0f;
    if (eg > 100000.0f) eg = 100000.0f;

    InterlockedExchange(&g_live_ovr, (LONG)ovr);
    InterlockedExchange(&g_live_attrs_at_cap, (LONG)at_cap);
    InterlockedExchange(&g_live_attrs_total, (LONG)total);
    InterlockedExchange(&g_live_upgrades_left, (LONG)left);
    InterlockedExchange(&g_live_endgame_x10, (LONG)(eg * 10.0f + 0.5f));
    InterlockedExchange(&g_live_ovr_valid, 1);
}

static int ComputeBadgeCategoryMetaMainThread(uintptr_t cd, int out_base[4], int out_pot[4], int out_max_spend[4]) {
    int32_t pos = -1, arch = -1;
    if (!SafeReadI32(cd + OFF_CD_PROG_POS, &pos) || pos < 0 || pos >= BADGE_POS_COUNT) return 0;
    if (!SafeReadI32(cd + OFF_CD_PROG_ARCHETYPE, &arch) || arch < 0 || arch >= BADGE_ARCH_COUNT) return 0;
    if (!IsReadablePtr(ADDR_BADGE_CAT_TABLE, BADGE_TOTAL_COUNT * sizeof(int32_t))) return 0;

    for (int i = 0; i < 4; i++) {
        int cat = BADGE_CAT_MIN + i;
        int b = ((FnGetMaxBadgeUpgradePts)ADDR_GET_MAX_BADGE_UPGRADE_PTS)(cat, 1);
        int p = ((FnGetMaxBadgeUpgradePts)ADDR_GET_MAX_BADGE_UPGRADE_PTS)(cat, 0);
        out_base[i] = (b > 0) ? b : 0;
        out_pot[i] = (p > 0) ? p : 0;
        out_max_spend[i] = 0;
    }

    const int32_t *cat_tbl = (const int32_t*)ADDR_BADGE_CAT_TABLE;
    for (int b = 0; b < BADGE_TOTAL_COUNT; b++) {
        int cat = cat_tbl[b];
        if (cat < BADGE_CAT_MIN || cat > BADGE_CAT_MAX) continue;
        int max_lvl = ((FnGetMaxBadgeLevel)ADDR_GET_MAX_BADGE_LEVEL)((int)pos, (int)arch, b);
        if (max_lvl < 0) max_lvl = 0;
        if (max_lvl > 4) max_lvl = 4;
        if (max_lvl > 0) {
            int cost = ((FnGetBadgeLevelCost)ADDR_GET_BADGE_LEVEL_COST)(b, 0, max_lvl);
            if (cost > 0) {
                out_max_spend[cat - BADGE_CAT_MIN] += cost;
            }
        }
    }

    for (int i = 0; i < 4; i++) {
        if (out_max_spend[i] <= 0) return 0;
    }
    return 1;
}

static void RefreshLiveBadgeMetaMainThread(uintptr_t cd) {
    if (!g_badge_sigs_ok) {
        InterlockedExchange(&g_live_badge_meta_valid, 0);
        return;
    }
    int base[4], pot[4], max_spend[4];
    if (!ComputeBadgeCategoryMetaMainThread(cd, base, pot, max_spend)) {
        InterlockedExchange(&g_live_badge_meta_valid, 0);
        return;
    }
    for (int i = 0; i < 4; i++) {
        InterlockedExchange(&g_live_badge_base[i], (LONG)base[i]);
        InterlockedExchange(&g_live_badge_pot[i], (LONG)pot[i]);
        InterlockedExchange(&g_live_badge_max_spend[i], (LONG)max_spend[i]);
    }
    InterlockedExchange(&g_live_badge_meta_valid, 1);
}

static void ApplyAutoMaxBadgesMainThread(int quiet_if_unchanged) {
    uintptr_t cd = 0;
    if (!IsProgressionDataReady(&cd) || !IsWritablePtr(cd + OFF_CD_BADGE_EARNED, 0x60)) {
        if (!quiet_if_unchanged) {
            snprintf(g_badge_auto_result_msg, sizeof(g_badge_auto_result_msg),
                     "CAREERMODE_DATA badge arrays not ready yet");
            InterlockedExchange(&g_badge_auto_last_ok, 0);
        }
        return;
    }
    uintptr_t pool_addr = ADDR_USERDATA_MYPLAYER + OFF_UD_EXTRA_BADGE_POOL;
    uint32_t pool_raw = 0;
    if (!SafeReadU32(pool_addr, &pool_raw) || !IsWritablePtr(pool_addr, sizeof(uint32_t))) {
        if (!quiet_if_unchanged) {
            snprintf(g_badge_auto_result_msg, sizeof(g_badge_auto_result_msg),
                     "USERDATA_MYPLAYER extra badge pool not ready");
            InterlockedExchange(&g_badge_auto_last_ok, 0);
        }
        return;
    }

    int base[4] = {0, 0, 0, 0};
    int cur_pot[4] = {0, 0, 0, 0};
    int max_spend[4] = {0, 0, 0, 0};
    if (!ComputeBadgeCategoryMetaMainThread(cd, base, cur_pot, max_spend)) {
        if (!quiet_if_unchanged) {
            snprintf(g_badge_auto_result_msg, sizeof(g_badge_auto_result_msg),
                     "Unable to compute build badge category caps");
            InterlockedExchange(&g_badge_auto_last_ok, 0);
        }
        return;
    }

    int needed_extra[4] = {0, 0, 0, 0};
    int sum_extra = 0;
    for (int i = 0; i < 4; i++) {
        int diff = max_spend[i] - base[i];
        needed_extra[i] = (diff > 0) ? diff : 0;
        sum_extra += needed_extra[i];
    }
    /* Keep sum(extra[1..4]) <= 255 to fit 8-bit USERDATA_MYPLAYER + 0x2822c pool */
    while (sum_extra > 255) {
        int best = -1;
        for (int i = 0; i < 4; i++) {
            if (needed_extra[i] > 0 && (best < 0 || needed_extra[i] > needed_extra[best])) {
                best = i;
            }
        }
        if (best < 0) break;
        needed_extra[best]--;
        sum_extra--;
    }

    int target_earned[4];
    for (int i = 0; i < 4; i++) {
        target_earned[i] = base[i] + needed_extra[i];
    }

    int changed = (((pool_raw & 0x1FEU) >> 1) != (uint32_t)sum_extra);
    if (!changed) {
        uint16_t cur_e = 0, cur_x = 0;
        if ((SafeReadU16(cd + OFF_CD_BADGE_EARNED, &cur_e) && cur_e != 0U) ||
            (SafeReadU16(cd + OFF_CD_BADGE_EXTRA, &cur_x) && cur_x != 0U)) {
            changed = 1;
        }
        for (int cat = BADGE_CAT_MAX + 1; cat < 9 && !changed; cat++) {
            if ((SafeReadU16(cd + OFF_CD_BADGE_EARNED + (size_t)cat * 2U, &cur_e) && cur_e != 0U) ||
                (SafeReadU16(cd + OFF_CD_BADGE_EXTRA + (size_t)cat * 2U, &cur_x) && cur_x != 0U)) {
                changed = 1;
            }
        }
        for (int i = 0; i < 4 && !changed; i++) {
            int cat = BADGE_CAT_MIN + i;
            SafeReadU16(cd + OFF_CD_BADGE_EARNED + (size_t)cat * 2U, &cur_e);
            SafeReadU16(cd + OFF_CD_BADGE_EXTRA + (size_t)cat * 2U, &cur_x);
            if ((int)cur_e != target_earned[i] || (int)cur_x != needed_extra[i]) {
                changed = 1;
            }
        }
    }
    if (quiet_if_unchanged && !changed) {
        return;
    }

    /* Clear index 0 (NONE) and 5..8 so all extra pool points serve 1..4 */
    SafeWriteU16(cd + OFF_CD_BADGE_EXTRA, 0U);
    SafeWriteU16(cd + OFF_CD_BADGE_EARNED, 0U);
    for (int cat = BADGE_CAT_MAX + 1; cat < 9; cat++) {
        SafeWriteU16(cd + OFF_CD_BADGE_EXTRA + (size_t)cat * 2U, 0U);
        SafeWriteU16(cd + OFF_CD_BADGE_EARNED + (size_t)cat * 2U, 0U);
    }

    uint32_t new_pool_raw = (pool_raw & ~0x1FEU) | (((uint32_t)sum_extra & 0xFFU) << 1);
    SafeWriteU32(pool_addr, new_pool_raw);

    for (int i = 0; i < 4; i++) {
        int cat = BADGE_CAT_MIN + i;
        SafeWriteU16(cd + OFF_CD_BADGE_EXTRA + (size_t)cat * 2U, (uint16_t)needed_extra[i]);
        SafeWriteU16(cd + OFF_CD_BADGE_EARNED + (size_t)cat * 2U, (uint16_t)target_earned[i]);
    }
    MarkMyPlayerUserDataDirtySafe();

    RefreshLiveBadgeMetaMainThread(cd);
    int pot_now[4];
    for (int i = 0; i < 4; i++) {
        pot_now[i] = (int)InterlockedCompareExchange(&g_live_badge_pot[i], 0, 0);
        if (pot_now[i] <= 0) pot_now[i] = target_earned[i];
    }

    snprintf(g_badge_auto_result_msg, sizeof(g_badge_auto_result_msg),
             "Auto-Max Badges [%d/%d, %d/%d, %d/%d, %d/%d] (extra=[%d,%d,%d,%d], pool=%d)",
             target_earned[0], pot_now[0],
             target_earned[1], pot_now[1],
             target_earned[2], pot_now[2],
             target_earned[3], pot_now[3],
             needed_extra[0], needed_extra[1], needed_extra[2], needed_extra[3],
             sum_extra);
    InterlockedExchange(&g_badge_auto_last_ok, 1);
    BridgeLog("OK: %s", g_badge_auto_result_msg);
}

static void ApplyMaxAttributes99MainThread(int req_mode) {
    uintptr_t cd = 0;
    if (!IsProgressionDataReady(&cd)) {
        snprintf(g_attr_max_result_msg, sizeof(g_attr_max_result_msg),
                 "MyCAREER progression data not ready yet");
        InterlockedExchange(&g_attr_max_last_ok, 0);
        return;
    }

    int old_ovr = ((FnGetOverallDisplay)ADDR_GET_OVERALL_DISPLAY)(NULL);
    int maxed_attrs = 0;
    for (int i = 0; i < ATTR_MAX_COUNT; i++) {
        if (!((FnAttrHasLevels)ADDR_ATTR_HAS_LEVELS)(i)) continue;
        if (req_mode == 2) {
            ((FnAttrSetLevelCapPct)ADDR_ATTR_SET_LEVEL_CAP_PCT)(i, 1.0f, 1);
        }
        int cap = ((FnAttrGetCapLevel)ADDR_ATTR_GET_CAP_LEVEL)(i);
        if (cap < 1) cap = 1;
        if (cap > 255) cap = 255;
        ((FnAttrSetLevel)ADDR_ATTR_SET_LEVEL)(i, cap);
        maxed_attrs++;
    }

    float max_eg = 0.0f;
    if (IsReadablePtr(ADDR_ENDGAME_PROGRESS_MAX_I32, sizeof(int32_t))) {
        max_eg = ((FnGetMaxEndGameProgress)ADDR_GET_MAX_ENDGAME_PROGRESS)();
    }
    if (max_eg <= 0.0f) {
        int32_t min4 = 0;
        SafeReadI32(ADDR_ENDGAME_OVR_TABLE + 4U * 0x28U + 4U, &min4);
        max_eg = (min4 > 0) ? (float)(min4 + 100) : 1000.0f;
    }
    SafeWriteFloat(cd + OFF_CD_ENDGAME_PROGRESS, max_eg);

    uintptr_t candidates[3] = {0, 0, 0};
    uint64_t p1 = 0;
    if (SafeReadU64(ADDR_PTR_ACTIVE_MYPLAYER_PD, &p1) && p1 != 0) {
        candidates[0] = (uintptr_t)p1;
    }
    if (candidates[0] == 0) {
        uintptr_t p2 = (uintptr_t)((FnGetModeMyPlayerPD)ADDR_GET_MODE_MYPLAYER_PD)();
        if (p2 != 0) {
            candidates[1] = p2;
        }
    }
    uint16_t ridx = 0xFFFFU;
    if (SafeReadU16(cd + OFF_CD_MYPLAYER_ROSTER_IDX, &ridx) && ridx != 0xFFFFU) {
        uint64_t roster = 0;
        if (SafeReadU64(ADDR_PTR_ROSTER_TABLE, &roster) && roster != 0 &&
            IsReadablePtr((uintptr_t)roster, 0x20)) {
            int32_t rcount = 0;
            uint64_t rbase = 0;
            if (SafeReadI32((uintptr_t)roster + 0x10U, &rcount) &&
                SafeReadU64((uintptr_t)roster + 0x18U, &rbase) &&
                rbase != 0 && (int32_t)ridx < rcount) {
                uint64_t p3 = 0;
                if (SafeReadU64((uintptr_t)rbase + (size_t)ridx * ROSTER_ENTRY_STRIDE + OFF_ROSTER_ENTRY_PD, &p3) && p3 != 0) {
                    candidates[2] = (uintptr_t)p3;
                }
            }
        }
    }

    BridgeLog("Applying 99 OVR (mode=%d, old_ovr=%d, maxed=%d, max_eg=%.1f, cand=[0x%llx,0x%llx,0x%llx])",
              req_mode, old_ovr, maxed_attrs, (double)max_eg,
              (unsigned long long)candidates[0],
              (unsigned long long)candidates[1],
              (unsigned long long)candidates[2]);

    uint32_t cd_arch = 0;
    SafeReadU32(cd + OFF_CD_PROG_ARCHETYPE, &cd_arch);

    int synced_pd = 0;
    for (int idx = 0; idx < 3; idx++) {
        uintptr_t pd = candidates[idx];
        if (!pd) continue;
        int dup = 0;
        for (int j = 0; j < idx; j++) {
            if (candidates[j] == pd) {
                dup = 1;
                break;
            }
        }
        if (dup) continue;
        if (!IsReadablePtr(pd, 0x370)) continue;
        uint32_t pd_arch_bits = 0;
        if (!SafeReadU32(pd + OFF_PD_ARCHETYPE_BITS, &pd_arch_bits)) continue;
        if (((pd_arch_bits >> 7) & 0x1fU) != (cd_arch & 0x1fU)) continue;
        uint64_t mpd = 0;
        if (!SafeReadU64(pd + OFF_PD_MYPLAYER_DATA, &mpd) || mpd == 0) continue;
        if (!IsWritablePtr((uintptr_t)mpd, 0xc0)) continue;
        ((FnSyncProgAttrsToPD)ADDR_SYNC_PROG_ATTRS_TO_PD)((void*)pd);
        SafeWriteFloat((uintptr_t)mpd + OFF_MPD_ENDGAME_PROGRESS, max_eg);
        ((FnSyncPlayerDataRatings)ADDR_SYNC_PLAYERDATA_RATINGS)((void*)pd);
        synced_pd++;
    }

    RefreshLiveOvrStatsMainThread(cd);
    RefreshLiveBadgeMetaMainThread(cd);
    int new_ovr = (int)InterlockedCompareExchange(&g_live_ovr, 0, 0);
    snprintf(g_attr_max_result_msg, sizeof(g_attr_max_result_msg),
             "99 OVR applied (%d -> %d OVR, %d attrs%s, EndGame=%.1f, synced %d PlayerData)",
             old_ovr, new_ovr, maxed_attrs,
             (req_mode == 2) ? " + caps unlocked" : " at build cap",
             (double)max_eg, synced_pd);
    InterlockedExchange(&g_attr_max_last_ok, 1);
    BridgeLog("OK: %s", g_attr_max_result_msg);
}

/* MyPLAYER On-Court Accessories, Socks & Shoes bitfield bridge */
typedef struct AccFieldDesc {
    const char *name;
    uint16_t offset;
    uint8_t  startbit;
    uint8_t  size;
    uint16_t max_val;
    uint8_t  clearable;
} AccFieldDesc;

#define ACC_FIELD_COUNT 79
static const AccFieldDesc kAccFields[ACC_FIELD_COUNT] = {
    {"HEADBAND", 0x2F3U, 4U, 4U, 4U, 1U},
    {"HEADBAND_LOGO_POSITION", 0x344U, 0U, 3U, 6U, 0U},
    {"HEADBAND_FREQUENCY", 0x34CU, 0U, 3U, 4U, 0U},
    {"UNDERSHIRT", 0x31BU, 2U, 2U, 2U, 1U},
    {"UNDERSHIRT_COLOR_HOME", 0x1A0U, 4U, 3U, 6U, 0U},
    {"UNDERSHIRT_COLOR_AWAY", 0x31DU, 3U, 3U, 6U, 0U},
    {"SHIRTS_ITEM_FREQUENCY", 0x34CU, 3U, 3U, 4U, 0U},
    {"PREGAME_OUTFIT", 0x369U, 4U, 2U, 3U, 0U},
    {"LEFT_ARM", 0x155U, 2U, 5U, 22U, 1U},
    {"LEFT_ARM_HOME_COLOR", 0x155U, 7U, 3U, 6U, 0U},
    {"LEFT_ARM_AWAY_COLOR", 0x156U, 2U, 3U, 6U, 0U},
    {"LEFT_ARM_FREQUENCY", 0x34EU, 5U, 3U, 4U, 0U},
    {"LEFT_ELBOW", 0x158U, 0U, 4U, 6U, 1U},
    {"LEFT_ELBOW_HOME_COLOR", 0x158U, 4U, 3U, 6U, 0U},
    {"LEFT_ELBOW_AWAY_COLOR", 0x158U, 7U, 3U, 6U, 0U},
    {"LEFT_ELBOW_FREQUENCY", 0x34DU, 7U, 3U, 4U, 0U},
    {"LEFT_WRIST", 0x15AU, 4U, 4U, 10U, 1U},
    {"LEFT_WRIST_HOME_COLOR", 0x15BU, 0U, 4U, 15U, 0U},
    {"LEFT_WRIST_AWAY_COLOR", 0x15BU, 4U, 4U, 15U, 0U},
    {"LEFT_WRIST_FREQUENCY", 0x34DU, 1U, 3U, 4U, 0U},
    {"LEFT_FINGERS", 0x355U, 1U, 4U, 9U, 1U},
    {"LEFT_FINGERS_HOME_COLOR", 0x160U, 0U, 3U, 6U, 0U},
    {"LEFT_FINGERS_AWAY_COLOR", 0x160U, 3U, 3U, 6U, 0U},
    {"LEFT_FINGERS_FREQUENCY", 0x352U, 4U, 3U, 4U, 0U},
    {"RIGHT_ARM", 0x156U, 5U, 5U, 22U, 1U},
    {"RIGHT_ARM_HOME_COLOR", 0x157U, 2U, 3U, 6U, 0U},
    {"RIGHT_ARM_AWAY_COLOR", 0x157U, 5U, 3U, 6U, 0U},
    {"RIGHT_ARM_FREQUENCY", 0x34FU, 1U, 3U, 4U, 0U},
    {"RIGHT_ELBOW", 0x159U, 2U, 4U, 6U, 1U},
    {"RIGHT_ELBOW_HOME_COLOR", 0x159U, 6U, 3U, 6U, 0U},
    {"RIGHT_ELBOW_AWAY_COLOR", 0x15AU, 1U, 3U, 6U, 0U},
    {"RIGHT_ELBOW_FREQUENCY", 0x34EU, 2U, 3U, 4U, 0U},
    {"RIGHT_WRIST", 0x235U, 7U, 4U, 10U, 1U},
    {"RIGHT_WRIST_HOME_COLOR", 0x15CU, 0U, 4U, 15U, 0U},
    {"RIGHT_WRIST_AWAY_COLOR", 0x15CU, 4U, 4U, 15U, 0U},
    {"RIGHT_WRIST_FREQUENCY", 0x34DU, 4U, 3U, 4U, 0U},
    {"RIGHT_FINGERS", 0x355U, 5U, 4U, 9U, 1U},
    {"RIGHT_FINGERS_HOME_COLOR", 0x160U, 6U, 3U, 6U, 0U},
    {"RIGHT_FINGERS_AWAY_COLOR", 0x161U, 1U, 3U, 6U, 0U},
    {"RIGHT_FINGERS_FREQUENCY", 0x352U, 7U, 3U, 4U, 0U},
    {"SHORTS", 0x167U, 6U, 2U, 2U, 1U},
    {"SHORTS_HOME_COLOR", 0x154U, 4U, 3U, 6U, 0U},
    {"SHORTS_AWAY_COLOR", 0x154U, 7U, 3U, 6U, 0U},
    {"SHORTS_FREQUENCY", 0x34CU, 6U, 3U, 4U, 0U},
    {"SHORTS_PREFERRED_LENGTH", 0x1BBU, 7U, 1U, 1U, 0U},
    {"SHORTS_LENGTH", 0x369U, 6U, 4U, 10U, 0U},
    {"LEFT_LEG", 0x161U, 4U, 4U, 9U, 1U},
    {"LEFT_LEG_HOME_COLOR", 0x162U, 0U, 3U, 6U, 0U},
    {"LEFT_LEG_AWAY_COLOR", 0x162U, 3U, 3U, 6U, 0U},
    {"LEFT_LEG_FREQUENCY", 0x34FU, 4U, 3U, 4U, 0U},
    {"RIGHT_LEG", 0x162U, 6U, 4U, 9U, 1U},
    {"RIGHT_LEG_HOME_COLOR", 0x163U, 2U, 3U, 6U, 0U},
    {"RIGHT_LEG_AWAY_COLOR", 0x163U, 5U, 3U, 6U, 0U},
    {"RIGHT_LEG_FREQUENCY", 0x351U, 0U, 3U, 4U, 0U},
    {"LEG_FREQUENCY_PAIRED", 0x34FU, 7U, 1U, 1U, 0U},
    {"LEFT_KNEE", 0x31CU, 7U, 4U, 9U, 1U},
    {"LEFT_KNEE_HOME_COLOR", 0x164U, 0U, 3U, 6U, 0U},
    {"LEFT_KNEE_AWAY_COLOR", 0x164U, 3U, 3U, 6U, 0U},
    {"LEFT_KNEE_FREQUENCY", 0x132U, 7U, 3U, 4U, 0U},
    {"RIGHT_KNEE", 0x1A0U, 0U, 4U, 9U, 1U},
    {"RIGHT_KNEE_HOME_COLOR", 0x164U, 6U, 3U, 6U, 0U},
    {"RIGHT_KNEE_AWAY_COLOR", 0x165U, 1U, 3U, 6U, 0U},
    {"RIGHT_KNEE_FREQUENCY", 0x351U, 3U, 3U, 4U, 0U},
    {"KNEE_FREQUENCY_PAIRED", 0x1B7U, 7U, 1U, 1U, 0U},
    {"LEFT_ANKLE", 0x165U, 4U, 3U, 3U, 1U},
    {"LEFT_ANKLE_HOME_COLOR", 0x165U, 7U, 3U, 6U, 0U},
    {"LEFT_ANKLE_AWAY_COLOR", 0x166U, 2U, 3U, 6U, 0U},
    {"LEFT_ANKLE_FREQUENCY", 0x351U, 6U, 3U, 4U, 0U},
    {"RIGHT_ANKLE", 0x166U, 5U, 3U, 3U, 1U},
    {"RIGHT_ANKLE_HOME_COLOR", 0x167U, 0U, 3U, 6U, 0U},
    {"RIGHT_ANKLE_AWAY_COLOR", 0x167U, 3U, 3U, 6U, 0U},
    {"RIGHT_ANKLE_FREQUENCY", 0x352U, 1U, 3U, 4U, 0U},
    {"SOCK_LENGTH_HOME", 0x131U, 3U, 3U, 7U, 0U},
    {"SOCK_LENGTH_AWAY", 0x131U, 6U, 3U, 7U, 0U},
    {"SOCK_COLOR_HOME", 0x132U, 1U, 3U, 4U, 0U},
    {"SOCK_COLOR_AWAY", 0x132U, 4U, 3U, 4U, 0U},
    {"SHOE_LOCKED_VENDOR", 0x147U, 2U, 6U, 19U, 0U},
    {"SHOE_HOME", 0x144U, 0U, 13U, 8191U, 0U},
    {"SHOE_AWAY", 0x145U, 5U, 13U, 8191U, 0U},
};

static CRITICAL_SECTION g_acc_cs;
static int g_acc_cs_init = 0;

static uint8_t  g_saved_acc_has[ACC_FIELD_COUNT] = {0};
static uint32_t g_saved_acc_vals[ACC_FIELD_COUNT] = {0};
static int      g_saved_acc_count = 0;
static int      g_saved_acc_auto_apply = 1;
static char     g_saved_acc_preset[64] = "";
static volatile LONG g_saved_acc_applied_once = 0;

static volatile LONG g_live_acc_valid = 0;
static volatile LONG g_live_acc_pd_count = 0;
static uint32_t      g_live_acc_vals[ACC_FIELD_COUNT] = {0};
static volatile LONG g_acc_state_dirty = 0;

static volatile LONG g_acc_req_mode = 0; /* 0=idle, 1=apply_saved, 2=refresh, 3=clear */
static volatile LONG g_acc_done_seq = 0;
static volatile LONG g_acc_last_ok = 0;
static char g_acc_result_msg[192] = {0};

static int VerifyAccessoriesSignatures(void) {
    if (!VerifySignature("IsMainThread", ADDR_IS_MAIN_THREAD, SIG_IS_MAIN_THREAD, SIG_IS_MAIN_THREAD_LEN)) return 0;
    BridgeLog("OK: Verified MyPLAYER accessories bitfield support (%d fields)", ACC_FIELD_COUNT);
    return 1;
}

static int FindAccFieldIndex(const char *key) {
    if (!key || !key[0]) return -1;
    for (int i = 0; i < ACC_FIELD_COUNT; i++) {
        if (strcmp(kAccFields[i].name, key) == 0) {
            return i;
        }
    }
    return -1;
}

static int ReadBitfieldLE(uintptr_t base, uint32_t off, uint8_t sb, uint8_t sz, uint32_t *out) {
    if (!base || sz == 0 || sz > 24 || sb > 7) return 0;
    size_t nbytes = (size_t)(((unsigned)sb + (unsigned)sz + 7U) / 8U);
    if (nbytes == 0 || nbytes > 4) return 0;
    uint32_t raw = 0;
    for (size_t i = 0; i < nbytes; i++) {
        uint8_t b = 0;
        if (!SafeReadU8(base + off + i, &b)) return 0;
        raw |= ((uint32_t)b) << (i * 8U);
    }
    uint32_t mask = (1U << sz) - 1U;
    *out = (raw >> sb) & mask;
    return 1;
}

static int WriteBitfieldLE(uintptr_t base, uint32_t off, uint8_t sb, uint8_t sz, uint32_t val) {
    if (!base || sz == 0 || sz > 24 || sb > 7) return 0;
    size_t nbytes = (size_t)(((unsigned)sb + (unsigned)sz + 7U) / 8U);
    if (nbytes == 0 || nbytes > 4) return 0;
    uint32_t raw = 0;
    for (size_t i = 0; i < nbytes; i++) {
        uint8_t b = 0;
        if (!SafeReadU8(base + off + i, &b)) return 0;
        raw |= ((uint32_t)b) << (i * 8U);
    }
    uint32_t mask = (1U << sz) - 1U;
    uint32_t next_raw = (raw & ~(mask << sb)) | ((val & mask) << sb);
    for (size_t i = 0; i < nbytes; i++) {
        uint8_t b = (uint8_t)((next_raw >> (i * 8U)) & 0xFFU);
        if (!SafeWriteU8(base + off + i, b)) return 0;
    }
    return 1;
}

static int CollectMyPlayerPDsMainThread(uintptr_t cd, size_t min_size, int require_writable,
                                        int allow_mode_ctx_vcall, uintptr_t out_pds[4]) {
    uintptr_t candidates[4] = {0, 0, 0, 0};
    uint64_t p1 = 0;
    if (SafeReadU64(ADDR_PTR_ACTIVE_MYPLAYER_PD, &p1) && p1 != 0) {
        candidates[0] = (uintptr_t)p1;
    }
    uint64_t mode_ctx = 0;
    uint64_t vt = 0;
    if (allow_mode_ctx_vcall && g_prog_sigs_ok &&
        SafeReadU64(ADDR_PTR_MODE_CTX, &mode_ctx) && mode_ctx != 0 &&
        SafeReadU64((uintptr_t)mode_ctx, &vt) && IsReadablePtr((uintptr_t)vt, 0x2b0U)) {
        uintptr_t p2 = (uintptr_t)((FnGetModeMyPlayerPD)ADDR_GET_MODE_MYPLAYER_PD)();
        if (p2 != 0) {
            candidates[1] = p2;
        }
    }
    uint16_t ridx = 0xFFFFU;
    if (SafeReadU16(cd + OFF_CD_MYPLAYER_ROSTER_IDX, &ridx) && ridx != 0xFFFFU) {
        uint64_t roster = 0;
        if (SafeReadU64(ADDR_PTR_ROSTER_TABLE, &roster) && roster != 0 &&
            IsReadablePtr((uintptr_t)roster, 0x20)) {
            int32_t rcount = 0;
            uint64_t rbase = 0;
            if (SafeReadI32((uintptr_t)roster + 0x10U, &rcount) &&
                SafeReadU64((uintptr_t)roster + 0x18U, &rbase) &&
                rbase != 0 && (int32_t)ridx < rcount) {
                uint64_t p3 = 0;
                if (SafeReadU64((uintptr_t)rbase + (size_t)ridx * ROSTER_ENTRY_STRIDE + OFF_ROSTER_ENTRY_PD, &p3) && p3 != 0) {
                    candidates[2] = (uintptr_t)p3;
                }
            }
        }
    }
    candidates[3] = IsMyPlayerUserDataReady() ? (uintptr_t)ADDR_USERDATA_MYPLAYER_BODY : 0;

    uint32_t cd_arch = 0;
    SafeReadU32(cd + OFF_CD_PROG_ARCHETYPE, &cd_arch);

    int count = 0;
    for (int idx = 0; idx < 4; idx++) {
        uintptr_t pd = candidates[idx];
        if (!pd) continue;
        int dup = 0;
        for (int j = 0; j < count; j++) {
            if (out_pds[j] == pd) {
                dup = 1;
                break;
            }
        }
        if (dup) continue;
        if (!(require_writable ? IsWritablePtr(pd, min_size) : IsReadablePtr(pd, min_size))) continue;
        uint32_t pd_arch_bits = 0;
        if (!SafeReadU32(pd + OFF_PD_ARCHETYPE_BITS, &pd_arch_bits)) continue;
        if (((pd_arch_bits >> 7) & 0x1fU) != (cd_arch & 0x1fU)) continue;
        out_pds[count++] = pd;
    }
    return count;
}

static void VerifyAndRestoreArchetypeBits(uintptr_t pd, uint32_t arch_before, const char *op_name) {
    uint32_t arch_after = 0;
    if (!SafeReadU32(pd + OFF_PD_ARCHETYPE_BITS, &arch_after)) return;
    uint32_t exp_bits = (arch_before >> 7) & 0x1fU;
    uint32_t got_bits = (arch_after >> 7) & 0x1fU;
    if (got_bits != exp_bits) {
        uint32_t restored = (arch_after & ~0x00000F80U) | (arch_before & 0x00000F80U);
        SafeWriteU32(pd + OFF_PD_ARCHETYPE_BITS, restored);
        BridgeLog("ERROR: %s altered archetype bits (%u -> %u) on pd=0x%llx; restored",
                  op_name, (unsigned)exp_bits, (unsigned)got_bits, (unsigned long long)pd);
    }
}

static void SnapshotAccessoriesFromPDMainThread(uintptr_t pd, int pd_count) {
    uint32_t tmp[ACC_FIELD_COUNT];
    for (int i = 0; i < ACC_FIELD_COUNT; i++) {
        uint32_t v = 0;
        if (!ReadBitfieldLE(pd, kAccFields[i].offset, kAccFields[i].startbit, kAccFields[i].size, &v)) {
            return;
        }
        tmp[i] = v;
    }
    int prev_valid = (int)InterlockedCompareExchange(&g_live_acc_valid, 0, 0);
    int prev_cnt = (int)InterlockedCompareExchange(&g_live_acc_pd_count, 0, 0);
    if (!prev_valid || prev_cnt != pd_count || memcmp(g_live_acc_vals, tmp, sizeof(tmp)) != 0) {
        memcpy(g_live_acc_vals, tmp, sizeof(tmp));
        InterlockedExchange(&g_live_acc_pd_count, (LONG)pd_count);
        InterlockedExchange(&g_live_acc_valid, 1);
        InterlockedExchange(&g_acc_state_dirty, 1);
    }
}

static void ApplySavedAccessoriesToPDsMainThread(const uintptr_t pds[4], int pd_count,
                                                 int quiet_if_unchanged, int try_lock) {
    if (pd_count <= 0) {
        if (!quiet_if_unchanged) {
            snprintf(g_acc_result_msg, sizeof(g_acc_result_msg),
                     "MyPLAYER PLAYERDATA not active in memory yet (enter Locker/Neighborhood/Game)");
            InterlockedExchange(&g_acc_last_ok, 0);
        }
        return;
    }

    uint8_t local_has[ACC_FIELD_COUNT];
    uint32_t local_vals[ACC_FIELD_COUNT];
    int local_count = 0;
    if (!g_acc_cs_init) return;
    if (try_lock) {
        if (!TryEnterCriticalSection(&g_acc_cs)) return;
    } else {
        EnterCriticalSection(&g_acc_cs);
    }
    local_count = g_saved_acc_count;
    memcpy(local_has, g_saved_acc_has, sizeof(local_has));
    memcpy(local_vals, g_saved_acc_vals, sizeof(local_vals));
    LeaveCriticalSection(&g_acc_cs);

    if (local_count <= 0) {
        SnapshotAccessoriesFromPDMainThread(pds[0], pd_count);
        if (!quiet_if_unchanged) {
            snprintf(g_acc_result_msg, sizeof(g_acc_result_msg), "No saved accessory fields to apply");
            InterlockedExchange(&g_acc_last_ok, 0);
        }
        return;
    }

    int written = 0;
    int changed = 0;
    for (int p = 0; p < pd_count; p++) {
        uint32_t arch_before = 0;
        int have_arch = SafeReadU32(pds[p] + OFF_PD_ARCHETYPE_BITS, &arch_before);
        for (int i = 0; i < ACC_FIELD_COUNT; i++) {
            if (!local_has[i]) continue;
            uint32_t target = local_vals[i];
            if (target > kAccFields[i].max_val) continue;
            uint32_t cur = 0;
            if (ReadBitfieldLE(pds[p], kAccFields[i].offset, kAccFields[i].startbit, kAccFields[i].size, &cur) &&
                cur != target) {
                if (WriteBitfieldLE(pds[p], kAccFields[i].offset, kAccFields[i].startbit, kAccFields[i].size, target)) {
                    changed++;
                }
            }
            written++;
        }
        if (have_arch) {
            VerifyAndRestoreArchetypeBits(pds[p], arch_before, "ApplySavedAccessories");
        }
    }

    InterlockedExchange(&g_saved_acc_applied_once, 1);
    SnapshotAccessoriesFromPDMainThread(pds[0], pd_count);

    if (!quiet_if_unchanged || changed > 0) {
        snprintf(g_acc_result_msg, sizeof(g_acc_result_msg),
                 "Applied %d accessory field(s) across %d PlayerData (%d modified)",
                 local_count, pd_count, changed);
        InterlockedExchange(&g_acc_last_ok, 1);
        BridgeLog("OK: %s (writes=%d, pd0=0x%llx, pd_count=%d)",
                  g_acc_result_msg, written, (unsigned long long)pds[0], pd_count);
    }
}

static void ApplySavedAccessoriesMainThread(uintptr_t cd, int quiet_if_unchanged, int try_lock) {
    uintptr_t pds[4] = {0, 0, 0, 0};
    int pd_count = CollectMyPlayerPDsMainThread(cd, PLAYERDATA_ACCESSORY_MIN_SIZE, 1, 1, pds);
    ApplySavedAccessoriesToPDsMainThread(pds, pd_count, quiet_if_unchanged, try_lock);
}

static void ClearAccessoriesMainThread(uintptr_t cd) {
    uintptr_t pds[4] = {0, 0, 0, 0};
    int pd_count = CollectMyPlayerPDsMainThread(cd, PLAYERDATA_ACCESSORY_MIN_SIZE, 1, 1, pds);
    if (pd_count <= 0) {
        snprintf(g_acc_result_msg, sizeof(g_acc_result_msg),
                 "MyPLAYER PLAYERDATA not active in memory yet");
        InterlockedExchange(&g_acc_last_ok, 0);
        return;
    }

    int changed = 0;
    for (int p = 0; p < pd_count; p++) {
        uint32_t arch_before = 0;
        int have_arch = SafeReadU32(pds[p] + OFF_PD_ARCHETYPE_BITS, &arch_before);
        for (int i = 0; i < ACC_FIELD_COUNT; i++) {
            if (!kAccFields[i].clearable) continue;
            uint32_t cur = 0;
            if (ReadBitfieldLE(pds[p], kAccFields[i].offset, kAccFields[i].startbit, kAccFields[i].size, &cur) &&
                cur != 0U) {
                if (WriteBitfieldLE(pds[p], kAccFields[i].offset, kAccFields[i].startbit, kAccFields[i].size, 0U)) {
                    changed++;
                }
            }
        }
        if (have_arch) {
            VerifyAndRestoreArchetypeBits(pds[p], arch_before, "ClearAccessories");
        }
    }

    SnapshotAccessoriesFromPDMainThread(pds[0], pd_count);
    snprintf(g_acc_result_msg, sizeof(g_acc_result_msg),
             "Cleared body accessories on %d PlayerData (%d field(s) updated)",
             pd_count, changed);
    InterlockedExchange(&g_acc_last_ok, 1);
    BridgeLog("OK: %s", g_acc_result_msg);
}

static int ParseAccessoriesFile(const char *path,
                                uint8_t out_has[ACC_FIELD_COUNT],
                                uint32_t out_vals[ACC_FIELD_COUNT],
                                int *out_count,
                                char *out_preset,
                                size_t preset_sz,
                                int *out_auto_apply) {
    if (!path || !path[0]) return -1;
    FILE *f = fopen(path, "r");
    if (!f) return -1;

    memset(out_has, 0, ACC_FIELD_COUNT * sizeof(uint8_t));
    memset(out_vals, 0, ACC_FIELD_COUNT * sizeof(uint32_t));
    if (out_preset && preset_sz > 0) out_preset[0] = '\0';
    if (out_auto_apply) *out_auto_apply = 1;

    int count = 0;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == '\r' || *p == '\n') continue;
        if (*p == '#') {
            p++;
            while (*p == ' ' || *p == '\t') p++;
            if (strncmp(p, "preset=", 7) == 0 && out_preset) {
                SanitizeToken(p + 7, out_preset, preset_sz);
            } else if (strncmp(p, "auto_apply=", 11) == 0 && out_auto_apply) {
                *out_auto_apply = (atoi(p + 11) != 0) ? 1 : 0;
            }
            continue;
        }
        char *eq = strchr(p, '=');
        if (!eq) continue;
        *eq = '\0';
        char key_tok[64] = {0};
        SanitizeToken(p, key_tok, sizeof(key_tok));
        int idx = FindAccFieldIndex(key_tok);
        if (idx < 0) continue;

        char *vp = eq + 1;
        while (*vp == ' ' || *vp == '\t') vp++;
        errno = 0;
        char *endp = NULL;
        unsigned long val = strtoul(vp, &endp, 0);
        if (errno != 0 || endp == vp || val > (unsigned long)kAccFields[idx].max_val) continue;
        if (!out_has[idx]) {
            out_has[idx] = 1;
            count++;
        }
        out_vals[idx] = (uint32_t)val;
    }
    fclose(f);
    if (out_count) *out_count = count;
    return count;
}

static int SaveOfflineAccessoriesLocked(void) {
    if (!g_acc_persist_path[0]) return 0;
    char tmp[MAX_PATH * 2 + 16];
    int n = snprintf(tmp, sizeof(tmp), "%s.tmp", g_acc_persist_path);
    if (n <= 0 || (size_t)n >= sizeof(tmp)) return 0;
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;

    fprintf(f, "# preset=%s\n", g_saved_acc_preset);
    fprintf(f, "# auto_apply=%d\n", g_saved_acc_auto_apply ? 1 : 0);
    for (int i = 0; i < ACC_FIELD_COUNT; i++) {
        if (g_saved_acc_has[i]) {
            fprintf(f, "%s=%u\n", kAccFields[i].name, (unsigned)g_saved_acc_vals[i]);
        }
    }
    fclose(f);
    MoveFileExA(tmp, g_acc_persist_path, MOVEFILE_REPLACE_EXISTING);
    return 1;
}

static void WriteAccessoriesStateJson(void) {
    if (!g_acc_state_path[0] || !g_acc_state_tmp_path[0] || !g_acc_cs_init) return;

    int live_valid = (InterlockedCompareExchange(&g_live_acc_valid, 0, 0) != 0);
    int pd_count = (int)InterlockedCompareExchange(&g_live_acc_pd_count, 0, 0);
    uint32_t live_copy[ACC_FIELD_COUNT];
    if (live_valid) {
        memcpy(live_copy, g_live_acc_vals, sizeof(live_copy));
    }

    uint8_t saved_has[ACC_FIELD_COUNT];
    uint32_t saved_vals[ACC_FIELD_COUNT];
    int auto_apply = 1;
    char preset[64] = {0};

    EnterCriticalSection(&g_acc_cs);
    memcpy(saved_has, g_saved_acc_has, sizeof(saved_has));
    memcpy(saved_vals, g_saved_acc_vals, sizeof(saved_vals));
    auto_apply = g_saved_acc_auto_apply;
    snprintf(preset, sizeof(preset), "%s", g_saved_acc_preset);
    LeaveCriticalSection(&g_acc_cs);

    FILE *f = fopen(g_acc_state_tmp_path, "wb");
    if (!f) return;

    fprintf(f,
        "{\n"
        "  \"ok\": true,\n"
        "  \"live_valid\": %s,\n"
        "  \"pd_count\": %d,\n"
        "  \"auto_apply\": %s,\n"
        "  \"active_preset\": \"%s\",\n"
        "  \"values\": {",
        live_valid ? "true" : "false",
        pd_count,
        auto_apply ? "true" : "false",
        preset
    );

    int emitted = 0;
    for (int i = 0; i < ACC_FIELD_COUNT; i++) {
        if (!live_valid && !saved_has[i]) continue;
        uint32_t val = live_valid ? live_copy[i] : saved_vals[i];
        fprintf(f, "%s\n    \"%s\": %u", emitted ? "," : "", kAccFields[i].name, (unsigned)val);
        emitted++;
    }
    fprintf(f, "%s}\n}\n", emitted ? "\n  " : "");
    fclose(f);
    MoveFileExA(g_acc_state_tmp_path, g_acc_state_path, MOVEFILE_REPLACE_EXISTING);
}

static void LoadOfflineAccessories(void) {
    if (!g_acc_cs_init) return;
    uint8_t has[ACC_FIELD_COUNT];
    uint32_t vals[ACC_FIELD_COUNT];
    int count = 0;
    int auto_apply = 1;
    char preset[64] = {0};
    if (ParseAccessoriesFile(g_acc_persist_path, has, vals, &count, preset, sizeof(preset), &auto_apply) < 0) {
        WriteAccessoriesStateJson();
        return;
    }

    EnterCriticalSection(&g_acc_cs);
    memcpy(g_saved_acc_has, has, sizeof(has));
    memcpy(g_saved_acc_vals, vals, sizeof(vals));
    g_saved_acc_count = count;
    g_saved_acc_auto_apply = auto_apply;
    snprintf(g_saved_acc_preset, sizeof(g_saved_acc_preset), "%s", preset);
    InterlockedExchange(&g_saved_acc_applied_once, 0);
    LeaveCriticalSection(&g_acc_cs);

    WriteAccessoriesStateJson();
    if (count > 0) {
        BridgeLog("Loaded %d offline accessory setting(s) from offline_accessories.txt (preset=%s auto=%d)",
                  count, preset[0] ? preset : "custom", auto_apply);
    }
}

static int RequestAccessoriesMainThread(LONG req_mode, char *msg, size_t msg_sz) {
    if (!g_acc_sigs_ok || !g_hook_gamemode_ok) {
        snprintf(msg, msg_sz, "Accessories bridge not active yet (restart NBA 2K22)");
        return 0;
    }
    int mode = GetRealGameMode();
    if (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) {
        snprintf(msg, msg_sz, "Load a MyCAREER save first for live accessory updates");
        return 0;
    }
    if (GetCareerDataPtr() == 0) {
        snprintf(msg, msg_sz, "CAREERMODE_DATA not active yet");
        return 0;
    }

    LONG prev_seq = InterlockedCompareExchange(&g_acc_done_seq, 0, 0);
    InterlockedExchange(&g_acc_req_mode, req_mode);

    for (int iter = 0; iter < 60; iter++) {
        if (InterlockedCompareExchange(&g_acc_done_seq, 0, 0) != prev_seq) {
            snprintf(msg, msg_sz, "%s", g_acc_result_msg);
            return (int)InterlockedCompareExchange(&g_acc_last_ok, 0, 0);
        }
        Sleep(25);
    }

    InterlockedExchange(&g_acc_req_mode, 0);
    snprintf(msg, msg_sz, "Timed out waiting for game main thread");
    return 0;
}

static int ApplyAccessoriesCommand(char *msg, size_t msg_sz) {
    uint8_t has[ACC_FIELD_COUNT];
    uint32_t vals[ACC_FIELD_COUNT];
    int count = 0;
    int auto_apply = 1;
    char preset[64] = {0};
    if (ParseAccessoriesFile(g_acc_cmd_path, has, vals, &count, preset, sizeof(preset), &auto_apply) <= 0) {
        snprintf(msg, msg_sz, "accessories_cmd.txt missing or empty");
        return 0;
    }

    EnterCriticalSection(&g_acc_cs);
    memcpy(g_saved_acc_has, has, sizeof(has));
    memcpy(g_saved_acc_vals, vals, sizeof(vals));
    g_saved_acc_count = count;
    g_saved_acc_auto_apply = auto_apply;
    snprintf(g_saved_acc_preset, sizeof(g_saved_acc_preset), "%s", preset);
    InterlockedExchange(&g_saved_acc_applied_once, 0);
    SaveOfflineAccessoriesLocked();
    LeaveCriticalSection(&g_acc_cs);
    InterlockedExchange(&g_acc_state_dirty, 1);

    int mode = GetRealGameMode();
    if (g_acc_sigs_ok && g_hook_gamemode_ok &&
        (mode == GAMEMODE_MYCAREER || mode == GAMEMODE_CAREEROFFLINE) &&
        GetCareerDataPtr() != 0) {
        int ok = RequestAccessoriesMainThread(1L, msg, msg_sz);
        if (InterlockedExchange(&g_acc_state_dirty, 0) != 0 || !ok) {
            WriteAccessoriesStateJson();
        }
        return ok;
    }

    WriteAccessoriesStateJson();
    snprintf(msg, msg_sz, "Saved %d accessory field(s) to offline_accessories.txt (auto-applies on MyCAREER load)", count);
    return 1;
}

static int ClearAccessoriesCommand(char *msg, size_t msg_sz) {
    EnterCriticalSection(&g_acc_cs);
    memset(g_saved_acc_has, 0, sizeof(g_saved_acc_has));
    memset(g_saved_acc_vals, 0, sizeof(g_saved_acc_vals));
    g_saved_acc_count = 0;
    g_saved_acc_preset[0] = '\0';
    InterlockedExchange(&g_saved_acc_applied_once, 0);
    SaveOfflineAccessoriesLocked();
    LeaveCriticalSection(&g_acc_cs);
    InterlockedExchange(&g_acc_state_dirty, 1);

    int mode = GetRealGameMode();
    if (g_acc_sigs_ok && g_hook_gamemode_ok &&
        (mode == GAMEMODE_MYCAREER || mode == GAMEMODE_CAREEROFFLINE) &&
        GetCareerDataPtr() != 0) {
        int ok = RequestAccessoriesMainThread(3L, msg, msg_sz);
        if (InterlockedExchange(&g_acc_state_dirty, 0) != 0 || !ok) {
            WriteAccessoriesStateJson();
        }
        return ok;
    }

    WriteAccessoriesStateJson();
    snprintf(msg, msg_sz, "Cleared saved body accessory preset");
    return 1;
}

static int RefreshAccessoriesCommand(char *msg, size_t msg_sz) {
    int ok = RequestAccessoriesMainThread(2L, msg, msg_sz);
    if (InterlockedExchange(&g_acc_state_dirty, 0) != 0) {
        WriteAccessoriesStateJson();
    }
    return ok;
}

/* Offline Badge Commit Hook, Disk Persistence & Post-Game/Restart Auto-Restore */
typedef void    (*FnProcessBadgeLevelChanges)(const uint8_t *old_badges, const uint8_t *new_badges,
                                              int update_career_data, void *player_data, int is_local_mode);
typedef void    (*FnSetBadgeLevel)(int badge_id, uint8_t level);
typedef void    (*FnSetPDBadgeLevel)(void *pd, int badge_id, uint8_t level);
typedef uint8_t (*FnGetPDBadgeLevel)(const void *pd, int badge_id, int include_temp_cap);

static FnProcessBadgeLevelChanges g_orig_process_badge_changes = NULL;
static void *g_badge_commit_trampoline = NULL;
static CRITICAL_SECTION g_badge_cs;
static int g_badge_cs_init = 0;
static uint8_t g_saved_badge_levels[BADGE_TOTAL_COUNT] = {0};
static int g_saved_badges_valid = 0;
static volatile LONG g_saved_badges_applied_once = 0;
static volatile LONG64 g_offline_badge_commits = 0;
static volatile LONG64 g_offline_badge_restores = 0;
static volatile LONG g_live_badges_equipped = 0;
static volatile LONG g_live_badges_pts = 0;

static void MarkMyPlayerUserDataDirtySafe(void) {
    if (!g_sig_mark_ud_dirty_ok || !IsMyPlayerUserDataReady()) return;
    ((FnMarkUserDataDirty)ADDR_MARK_USERDATA_DIRTY)((void*)(uintptr_t)ADDR_USERDATA_MYPLAYER, 1);
}

static void CountEquippedBadgeStats(const uint8_t levels[BADGE_TOTAL_COUNT],
                                    int *out_equipped, int *out_pts) {
    int equipped = 0;
    int pts = 0;
    for (int i = 0; i < BADGE_TOTAL_COUNT; i++) {
        uint8_t lvl = levels[i];
        if (lvl > 4U) lvl = 4U;
        if (lvl > 0U) {
            equipped++;
            pts += (int)lvl;
        }
    }
    if (out_equipped) *out_equipped = equipped;
    if (out_pts) *out_pts = pts;
}

static void LoadOfflineBadges(void) {
    if (!g_badge_persist_path[0]) return;
    FILE *f = fopen(g_badge_persist_path, "r");
    if (!f) return;

    uint8_t parsed[BADGE_TOTAL_COUNT];
    memset(parsed, 0, sizeof(parsed));
    int saw_valid = 0;

    char line[128];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == '\r' || *p == '\n' || *p == '#') continue;
        if (strncmp(p, "VERSION=", 8) == 0) {
            saw_valid = 1;
            continue;
        }
        char *eq = strchr(p, '=');
        if (!eq) continue;
        *eq = '\0';
        char *val_s = eq + 1;

        errno = 0;
        char *end_id = NULL;
        long id = strtol(p, &end_id, 10);
        if (errno != 0 || end_id == p || id < 0L || id >= (long)BADGE_TOTAL_COUNT) continue;

        errno = 0;
        char *end_lvl = NULL;
        long lvl = strtol(val_s, &end_lvl, 10);
        if (errno != 0 || end_lvl == val_s || lvl < 0L || lvl > 4L) continue;

        parsed[(int)id] = (uint8_t)lvl;
        saw_valid = 1;
    }
    fclose(f);

    if (!saw_valid) return;

    if (g_badge_cs_init) EnterCriticalSection(&g_badge_cs);
    memcpy(g_saved_badge_levels, parsed, sizeof(g_saved_badge_levels));
    g_saved_badges_valid = 1;
    if (g_badge_cs_init) LeaveCriticalSection(&g_badge_cs);

    int equipped = 0;
    int pts = 0;
    CountEquippedBadgeStats(parsed, &equipped, &pts);
    BridgeLog("Loaded %d offline badge(s) (pts=%d) from offline_badges.txt", equipped, pts);
}

static void SaveOfflineBadges(const uint8_t levels[BADGE_TOTAL_COUNT]) {
    if (!levels) return;
    if (g_badge_cs_init) EnterCriticalSection(&g_badge_cs);
    memcpy(g_saved_badge_levels, levels, sizeof(g_saved_badge_levels));
    g_saved_badges_valid = 1;

    if (g_badge_persist_path[0]) {
        char tmp[MAX_PATH * 2 + 16];
        snprintf(tmp, sizeof(tmp), "%s.tmp", g_badge_persist_path);
        FILE *f = fopen(tmp, "wb");
        if (f) {
            fprintf(f, "# NBA 2K22 Offline MyCAREER Equipped Badges (badge_id=level, 0..4)\n");
            fprintf(f, "VERSION=1\n");
            for (int i = 0; i < BADGE_TOTAL_COUNT; i++) {
                fprintf(f, "%d=%u\n", i, (unsigned)g_saved_badge_levels[i]);
            }
            fclose(f);
            MoveFileExA(tmp, g_badge_persist_path, MOVEFILE_REPLACE_EXISTING);
        }
    }
    if (g_badge_cs_init) LeaveCriticalSection(&g_badge_cs);
}

static int IsModeCtxBadgeNotifySafe(void) {
    uint64_t mode_ctx = 0;
    uint64_t vt = 0;
    if (!SafeReadU64(ADDR_PTR_MODE_CTX, &mode_ctx) || mode_ctx == 0) return 0;
    if (!SafeReadU64((uintptr_t)mode_ctx, &vt) || vt == 0) return 0;
    return IsReadablePtr((uintptr_t)vt, 0x1180U);
}

static void ClampBadgeLevelsForBuildMainThread(uintptr_t cd, const uint8_t src[BADGE_TOTAL_COUNT],
                                               uint8_t dst[BADGE_TOTAL_COUNT]) {
    int32_t pos = -1, arch = -1;
    int can_check_build = 0;
    if (cd != 0 && (g_badge_sigs_ok || g_hook_badge_commit_ok) &&
        SafeReadI32(cd + OFF_CD_PROG_POS, &pos) && pos >= 0 && pos < BADGE_POS_COUNT &&
        SafeReadI32(cd + OFF_CD_PROG_ARCHETYPE, &arch) && arch >= 0 && arch < BADGE_ARCH_COUNT) {
        can_check_build = 1;
    }

    for (int i = 0; i < BADGE_TOTAL_COUNT; i++) {
        uint8_t lvl = src[i];
        if (lvl > 4U) lvl = 4U;
        if (can_check_build) {
            int max_lvl = ((FnGetMaxBadgeLevel)ADDR_GET_MAX_BADGE_LEVEL)((int)pos, (int)arch, i);
            if (max_lvl < 0) max_lvl = 0;
            if (max_lvl > 4) max_lvl = 4;
            if ((int)lvl > max_lvl) lvl = (uint8_t)max_lvl;
        }
        dst[i] = lvl;
    }
}

static int ApplyBadgeLevelsToPDMainThread(uintptr_t pd, const uint8_t levels[BADGE_TOTAL_COUNT]) {
    if (!pd || !IsWritablePtr(pd, PLAYERDATA_BADGE_MIN_SIZE) || !IsModeCtxBadgeNotifySafe()) {
        return 0;
    }
    int modified = 0;
    for (int i = 0; i < BADGE_TOTAL_COUNT; i++) {
        uint8_t cur = ((FnGetPDBadgeLevel)ADDR_PD_GET_BADGE_LEVEL)((const void*)pd, i, 0);
        if (cur != levels[i]) {
            ((FnSetPDBadgeLevel)ADDR_BADGE_SET_PD_LEVEL)((void*)pd, i, levels[i]);
            modified++;
        }
    }
    return modified;
}

__attribute__((noinline))
static void Hook_ProcessBadgeLevelChanges(const uint8_t *old_badges, const uint8_t *new_badges,
                                          int update_career_data, void *player_data, int is_local_mode) {
    int mode = GetRealGameMode();
    if (is_local_mode != 0 ||
        (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) ||
        new_badges == NULL ||
        !IsReadablePtr((uintptr_t)new_badges, BADGE_TOTAL_COUNT)) {
        if (g_orig_process_badge_changes) {
            g_orig_process_badge_changes(old_badges, new_badges, update_career_data, player_data, is_local_mode);
        }
        return;
    }

    uintptr_t cd = 0;
    if (!IsProgressionDataReady(&cd) || !IsWritablePtr(cd + OFF_CD_BADGE_LEVELS, BADGE_TOTAL_COUNT)) {
        if (g_orig_process_badge_changes) {
            g_orig_process_badge_changes(old_badges, new_badges, update_career_data, player_data, is_local_mode);
        }
        return;
    }

    uint8_t committed[BADGE_TOTAL_COUNT];
    ClampBadgeLevelsForBuildMainThread(cd, new_badges, committed);

    int has_old = (old_badges != NULL && IsReadablePtr((uintptr_t)old_badges, BADGE_TOTAL_COUNT));
    int changed = 0;
    for (int i = 0; i < BADGE_TOTAL_COUNT; i++) {
        uint8_t cur_cd = 0;
        SafeReadU8(cd + OFF_CD_BADGE_LEVELS + (size_t)i, &cur_cd);
        uint8_t ref = has_old ? old_badges[i] : cur_cd;
        if (committed[i] != cur_cd || committed[i] != ref) {
            changed++;
        }
    }

    if (update_career_data) {
        for (int i = 0; i < BADGE_TOTAL_COUNT; i++) {
            ((FnSetBadgeLevel)ADDR_BADGE_SET_LEVEL)(i, committed[i]);
        }
    }

    uintptr_t pds[4] = {0, 0, 0, 0};
    int pd_count = CollectMyPlayerPDsMainThread(cd, PLAYERDATA_BADGE_MIN_SIZE, 1, 1, pds);

    uintptr_t sync_pds[5] = {0, 0, 0, 0, 0};
    int sync_total = 0;
    for (int i = 0; i < pd_count; i++) {
        sync_pds[sync_total++] = pds[i];
    }
    if (player_data != NULL) {
        uintptr_t extra_pd = (uintptr_t)player_data;
        int dup = 0;
        for (int i = 0; i < sync_total; i++) {
            if (sync_pds[i] == extra_pd) {
                dup = 1;
                break;
            }
        }
        if (!dup && IsWritablePtr(extra_pd, PLAYERDATA_BADGE_MIN_SIZE)) {
            uint32_t cd_arch = 0, pd_arch_bits = 0;
            if (SafeReadU32(cd + OFF_CD_PROG_ARCHETYPE, &cd_arch) &&
                SafeReadU32(extra_pd + OFF_PD_ARCHETYPE_BITS, &pd_arch_bits) &&
                ((pd_arch_bits >> 7) & 0x1fU) == (cd_arch & 0x1fU)) {
                sync_pds[sync_total++] = extra_pd;
            }
        }
    }

    int synced_pds = 0;
    int pd_writes = 0;
    if (IsModeCtxBadgeNotifySafe()) {
        for (int i = 0; i < sync_total; i++) {
            pd_writes += ApplyBadgeLevelsToPDMainThread(sync_pds[i], committed);
            synced_pds++;
        }
    }

    MarkMyPlayerUserDataDirtySafe();
    SaveOfflineBadges(committed);
    InterlockedExchange(&g_saved_badges_applied_once, 1L);

    int equipped = 0;
    int pts = 0;
    CountEquippedBadgeStats(committed, &equipped, &pts);
    InterlockedExchange(&g_live_badges_equipped, (LONG)equipped);
    InterlockedExchange(&g_live_badges_pts, (LONG)pts);
    InterlockedIncrement64(&g_offline_badge_commits);

    BridgeLog("OK: Offline badge commit (equipped=%d, level_sum=%d, changed=%d, synced_pds=%d, pd_writes=%d)",
              equipped, pts, changed, synced_pds, pd_writes);
}

static int InstallBadgeCommitHook(void) {
    if (!VerifySignature("ProcessBadgeLevelChanges", ADDR_BADGE_PROCESS_LEVEL_CHANGES,
                         SIG_BADGE_PROCESS_LEVEL_CHANGES, SIG_BADGE_PROCESS_LEVEL_CHANGES_LEN)) return 0;
    if (!VerifySignature("SetBadgeLevel", ADDR_BADGE_SET_LEVEL,
                         SIG_BADGE_SET_LEVEL, SIG_BADGE_SET_LEVEL_LEN)) return 0;
    if (!VerifySignature("SetPDBadgeLevel", ADDR_BADGE_SET_PD_LEVEL,
                         SIG_BADGE_SET_PD_LEVEL, SIG_BADGE_SET_PD_LEVEL_LEN)) return 0;
    if (!VerifySignature("GetPDBadgeLevel", ADDR_PD_GET_BADGE_LEVEL,
                         SIG_PD_GET_BADGE_LEVEL, SIG_PD_GET_BADGE_LEVEL_LEN)) return 0;
    if (!VerifySignature("GetMaxBadgeLevel", ADDR_GET_MAX_BADGE_LEVEL,
                         SIG_GET_MAX_BADGE_LEVEL, SIG_GET_MAX_BADGE_LEVEL_LEN)) return 0;

    if (!InstallRawTrampolineHook("ProcessBadgeLevelChanges", ADDR_BADGE_PROCESS_LEVEL_CHANGES,
                                  SIG_BADGE_PROCESS_LEVEL_CHANGES, SIG_BADGE_PROCESS_LEVEL_CHANGES_LEN,
                                  (const void*)&Hook_ProcessBadgeLevelChanges, &g_badge_commit_trampoline)) {
        return 0;
    }
    g_orig_process_badge_changes = (FnProcessBadgeLevelChanges)g_badge_commit_trampoline;
    return 1;
}

static void MaintainOfflineBadgesMainThread(uintptr_t cd) {
    if (!g_hook_badge_commit_ok || !cd || !IsWritablePtr(cd + OFF_CD_BADGE_LEVELS, BADGE_TOTAL_COUNT)) {
        return;
    }

    uint8_t cd_badges[BADGE_TOTAL_COUNT];
    for (int i = 0; i < BADGE_TOTAL_COUNT; i++) {
        uint8_t v = 0;
        if (!SafeReadU8(cd + OFF_CD_BADGE_LEVELS + (size_t)i, &v)) return;
        cd_badges[i] = (v <= 4U) ? v : 4U;
    }
    int cd_equipped = 0;
    int cd_pts = 0;
    CountEquippedBadgeStats(cd_badges, &cd_equipped, &cd_pts);

    if (!g_badge_cs_init || !TryEnterCriticalSection(&g_badge_cs)) return;
    int has_saved = g_saved_badges_valid;
    uint8_t saved[BADGE_TOTAL_COUNT];
    memcpy(saved, g_saved_badge_levels, sizeof(saved));
    LeaveCriticalSection(&g_badge_cs);

    int saved_equipped = 0;
    int saved_pts = 0;
    if (has_saved) {
        CountEquippedBadgeStats(saved, &saved_equipped, &saved_pts);
    }

    uintptr_t pds[4] = {0, 0, 0, 0};
    int pd_count = CollectMyPlayerPDsMainThread(cd, PLAYERDATA_BADGE_MIN_SIZE, 1, 0, pds);

    if (has_saved && saved_equipped > 0) {
        uint8_t desired[BADGE_TOTAL_COUNT];
        ClampBadgeLevelsForBuildMainThread(cd, saved, desired);
        int applied_once = (int)InterlockedCompareExchange(&g_saved_badges_applied_once, 0, 0);
        int need_restore_cd = 0;
        if (!applied_once || cd_equipped == 0) {
            for (int i = 0; i < BADGE_TOTAL_COUNT; i++) {
                if (cd_badges[i] != desired[i]) {
                    need_restore_cd = 1;
                    break;
                }
            }
        }
        if (need_restore_cd) {
            for (int i = 0; i < BADGE_TOTAL_COUNT; i++) {
                if (cd_badges[i] != desired[i]) {
                    ((FnSetBadgeLevel)ADDR_BADGE_SET_LEVEL)(i, desired[i]);
                    cd_badges[i] = desired[i];
                }
            }
            CountEquippedBadgeStats(cd_badges, &cd_equipped, &cd_pts);
            int synced_pds = 0;
            if (IsModeCtxBadgeNotifySafe()) {
                for (int i = 0; i < pd_count; i++) {
                    ApplyBadgeLevelsToPDMainThread(pds[i], desired);
                    synced_pds++;
                }
            }
            InterlockedExchange(&g_saved_badges_applied_once, 1L);
            InterlockedIncrement64(&g_offline_badge_restores);
            BridgeLog("OK: Restored %d offline badge(s) into CAREERMODE_DATA and %d PlayerData (pts=%d)",
                      cd_equipped, synced_pds, cd_pts);
        } else if (!applied_once) {
            InterlockedExchange(&g_saved_badges_applied_once, 1L);
        }
    } else if (!has_saved && cd_equipped > 0) {
        SaveOfflineBadges(cd_badges);
        InterlockedExchange(&g_saved_badges_applied_once, 1L);
        BridgeLog("OK: Captured %d existing CAREERMODE_DATA badge(s) to offline_badges.txt", cd_equipped);
    } else if (!has_saved && cd_equipped == 0 && pd_count > 0) {
        uint8_t pd_badges[BADGE_TOTAL_COUNT];
        int pd_equipped = 0;
        for (int i = 0; i < BADGE_TOTAL_COUNT; i++) {
            uint8_t v = ((FnGetPDBadgeLevel)ADDR_PD_GET_BADGE_LEVEL)((const void*)pds[0], i, 0);
            if (v > 4U) v = 4U;
            pd_badges[i] = v;
            if (v > 0U) pd_equipped++;
        }
        if (pd_equipped > 0) {
            uint8_t captured[BADGE_TOTAL_COUNT];
            ClampBadgeLevelsForBuildMainThread(cd, pd_badges, captured);
            for (int i = 0; i < BADGE_TOTAL_COUNT; i++) {
                if (cd_badges[i] != captured[i]) {
                    ((FnSetBadgeLevel)ADDR_BADGE_SET_LEVEL)(i, captured[i]);
                    cd_badges[i] = captured[i];
                }
            }
            CountEquippedBadgeStats(cd_badges, &cd_equipped, &cd_pts);
            if (IsModeCtxBadgeNotifySafe()) {
                for (int i = 0; i < pd_count; i++) {
                    ApplyBadgeLevelsToPDMainThread(pds[i], captured);
                }
            }
            SaveOfflineBadges(captured);
            InterlockedExchange(&g_saved_badges_applied_once, 1L);
            BridgeLog("OK: Captured %d PlayerData badge(s) into CAREERMODE_DATA + offline_badges.txt", cd_equipped);
        }
    }

    if (cd_equipped > 0 && pd_count > 0 && IsModeCtxBadgeNotifySafe()) {
        for (int idx = 0; idx < pd_count; idx++) {
            int pd_equipped = 0;
            for (int i = 0; i < BADGE_TOTAL_COUNT; i++) {
                uint8_t v = ((FnGetPDBadgeLevel)ADDR_PD_GET_BADGE_LEVEL)((const void*)pds[idx], i, 0);
                if (v > 0U) {
                    pd_equipped++;
                    break;
                }
            }
            if (pd_equipped == 0) {
                ApplyBadgeLevelsToPDMainThread(pds[idx], cd_badges);
                InterlockedIncrement64(&g_offline_badge_restores);
                BridgeLog("OK: Restored %d badge(s) to wiped PlayerData 0x%llx",
                          cd_equipped, (unsigned long long)pds[idx]);
            }
        }
    }

    InterlockedExchange(&g_live_badges_equipped, (LONG)cd_equipped);
    InterlockedExchange(&g_live_badges_pts, (LONG)cd_pts);
}

/* Native MyPLAYER Appearance Wardrobe (ONLINE_STORE_ITEM + USER_INVENTORY + MYPLAYER_EQUIP_DATA) */
typedef void (*FnEquipStoreItem)(void *item, void *userdata_myplayer, int closet_idx,
                                 uint8_t body_slot, int preview_only, int skip_conflict);
typedef void (*FnUnequipAccessory)(void *userdata_myplayer, int closet_idx, uint32_t slot_crc);
typedef void (*FnSyncEquipData)(void *userdata_myplayer);

static int VerifyWardrobeSignatures(void) {
    if (!VerifySignature("IsMainThread", ADDR_IS_MAIN_THREAD, SIG_IS_MAIN_THREAD, SIG_IS_MAIN_THREAD_LEN)) return 0;
    if (!VerifySignature("FindOnlineStoreItemByCrc", ADDR_FIND_STORE_ITEM_BY_CRC,
                         SIG_FIND_STORE_ITEM_BY_CRC, SIG_FIND_STORE_ITEM_BY_CRC_LEN)) return 0;
    if (!VerifySignature("VecAppendSlot", ADDR_VEC_APPEND_SLOT,
                         SIG_VEC_APPEND_SLOT, SIG_VEC_APPEND_SLOT_LEN)) return 0;
    if (!VerifySignature("EquipStoreItem", ADDR_EQUIP_STORE_ITEM,
                         SIG_EQUIP_STORE_ITEM, SIG_EQUIP_STORE_ITEM_LEN)) return 0;
    if (!VerifySignature("UnequipAccessory", ADDR_UNEQUIP_ACCESSORY,
                         SIG_UNEQUIP_ACCESSORY, SIG_UNEQUIP_ACCESSORY_LEN)) return 0;
    if (!VerifySignature("SyncEquipData", ADDR_SYNC_EQUIP_DATA,
                         SIG_SYNC_EQUIP_DATA, SIG_SYNC_EQUIP_DATA_LEN)) return 0;
    if (!VerifySignature("MarkUserDataDirty", ADDR_MARK_USERDATA_DIRTY,
                         SIG_MARK_USERDATA_DIRTY, SIG_MARK_USERDATA_DIRTY_LEN)) return 0;
    BridgeLog("OK: Verified native MyPLAYER wardrobe & EquipData signatures");
    return 1;
}

static void WriteJsonEscaped(FILE *f, const char *s) {
    if (!f) return;
    if (!s) {
        fputs("\"\"", f);
        return;
    }
    fputc('"', f);
    for (const unsigned char *p = (const unsigned char*)s; *p; p++) {
        unsigned char c = *p;
        if (c == '"' || c == '\\') {
            fputc('\\', f);
            fputc((int)c, f);
        } else if (c == '\t') {
            fputs("\\t", f);
        } else if (c == '\r' || c == '\n') {
            fputc(' ', f);
        } else if (c < 0x20U || c >= 0x7FU) {
            fputc(' ', f);
        } else {
            fputc((int)c, f);
        }
    }
    fputc('"', f);
}

static void SafeReadCstrBounded(uintptr_t ptr, char *dst, size_t dst_sz) {
    if (!dst || dst_sz == 0) return;
    dst[0] = '\0';
    if (ptr < 0x10000ULL) return;
    size_t i = 0;
    while (i + 1 < dst_sz) {
        if (!IsReadablePtr(ptr + i, 1)) break;
        unsigned char c = *(const volatile unsigned char*)(ptr + i);
        if (c == '\0') break;
        dst[i++] = (c >= 0x20U && c < 0x7FU) ? (char)c : ' ';
    }
    dst[i] = '\0';
}

static void FormatWardrobeAssetName(const char *asset, char *dst, size_t dst_sz) {
    if (!dst || dst_sz == 0) return;
    dst[0] = '\0';
    if (!asset || !asset[0]) return;

    const char *base = asset;
    for (const char *s = asset; *s; s++) {
        if (*s == '/' || *s == '\\') {
            base = s + 1;
        }
    }
    if (_strnicmp(base, "acc_", 4) == 0) {
        base += 4;
    }

    size_t out = 0;
    int new_word = 1;
    for (const char *p = base; *p && *p != '.' && out + 1 < dst_sz; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '_') {
            if (out > 0 && dst[out - 1] != ' ') {
                dst[out++] = ' ';
            }
            new_word = 1;
        } else {
            if (new_word && islower(c)) {
                c = (unsigned char)toupper(c);
            }
            dst[out++] = (char)c;
            new_word = (c == '-' || c == ' ');
        }
    }
    while (out > 0 && dst[out - 1] == ' ') {
        out--;
    }
    dst[out] = '\0';
}

static int IsWearableStoreItemPtr(const uint8_t *it, uint32_t *out_crc,
                                  uint8_t *out_slot, int *out_is_shoe) {
    uint32_t crc = *(const volatile uint32_t*)(it + OFF_STORE_ITEM_CRC);
    if (crc == 0U) return 0;
    uint32_t type_flags = *(const volatile uint32_t*)(it + OFF_STORE_ITEM_TYPE_FLAGS);
    if (((type_flags >> 11) & 0x1fU) != 0U) return 0; /* exclude hair/grooming */
    uint64_t asset_ptr = *(const volatile uint64_t*)(it + OFF_STORE_ITEM_ASSET_PTR);
    uint32_t shoe_crc = *(const volatile uint32_t*)(it + OFF_STORE_ITEM_SHOE_CRC);
    uint8_t body_slot = *(const volatile uint8_t*)(it + OFF_STORE_ITEM_BODY_SLOT);
    int is_shoe = ((type_flags & STORE_ITEM_TYPE_MASK) == STORE_ITEM_TYPE_SHOES);
    int is_wearable = ((body_slot >= 1U && body_slot <= 35U && asset_ptr != 0ULL) ||
                       (is_shoe && (asset_ptr != 0ULL || shoe_crc != 0U)));
    if (!is_wearable) return 0;
    if (out_crc) *out_crc = crc;
    if (out_slot) *out_slot = body_slot;
    if (out_is_shoe) *out_is_shoe = is_shoe;
    return 1;
}

static int UnlockWardrobeOwnedBitsMainThread(void) {
    if (!g_wardrobe_sigs_ok) return 0;

    uint32_t item_count_u32 = 0;
    uint64_t item_array = 0;
    uint32_t db_count = 0;
    uint64_t db_table = 0;
    if (!SafeReadU32(ADDR_STORE_ITEM_COUNT, &item_count_u32)) return 0;
    int32_t item_count = (int32_t)item_count_u32;
    if (item_count <= 0 || item_count > 200000) return 0;
    if (!SafeReadU64(ADDR_STORE_ITEM_ARRAY, &item_array) || item_array == 0) return 0;
    if (!SafeReadU32(ADDR_STORE_DB_COUNT, &db_count) || (int32_t)db_count <= 0) return 0;
    if (!SafeReadU64(ADDR_STORE_DB_TABLE, &db_table) || db_table == 0) return 0;

    size_t total_bytes = (size_t)item_count * STORE_ITEM_STRIDE;
    if (!IsReadablePtr((uintptr_t)item_array, total_bytes)) return 0;

    int array_writable = IsWritablePtr((uintptr_t)item_array, total_bytes);
    int wearable_total = 0;
    int flipped_count = 0;

    for (int32_t idx = 0; idx < item_count; idx++) {
        const uint8_t *it = (const uint8_t*)(uintptr_t)item_array + (size_t)idx * STORE_ITEM_STRIDE;
        uint32_t crc = 0;
        uint8_t body_slot = 0;
        int is_shoe = 0;
        if (!IsWearableStoreItemPtr(it, &crc, &body_slot, &is_shoe)) continue;

        wearable_total++;

        if (array_writable) {
            uint32_t flags = *(const volatile uint32_t*)(it + OFF_STORE_ITEM_OWNED_FLAGS);
            if (((flags >> 25) & 0x7FU) == 0U) {
                *(volatile uint32_t*)(uintptr_t)(it + OFF_STORE_ITEM_OWNED_FLAGS) =
                    (flags & 0x01FFFFFFU) | (1U << 25);
                flipped_count++;
            }
        } else {
            uint32_t flags = 0;
            uintptr_t flag_addr = (uintptr_t)it + OFF_STORE_ITEM_OWNED_FLAGS;
            if (SafeReadU32(flag_addr, &flags) && ((flags >> 25) & 0x7FU) == 0U) {
                if (SafeWriteU32(flag_addr, (flags & 0x01FFFFFFU) | (1U << 25))) {
                    flipped_count++;
                }
            }
        }
    }

    int32_t vcount = 0;
    uint64_t vec_ptr = 0;
    if (SafeReadU64(ADDR_PTR_USER_INVENTORY, &vec_ptr) && vec_ptr != 0 &&
        IsReadablePtr((uintptr_t)vec_ptr, sizeof(int32_t))) {
        int32_t raw_vc = *(const volatile int32_t*)(uintptr_t)vec_ptr;
        if (raw_vc >= 0 && raw_vc <= 300000) vcount = raw_vc;
    }

    InterlockedExchange(&g_wardrobe_wearable_total, (LONG)wearable_total);
    InterlockedExchange(&g_wardrobe_unlocked_count, (LONG)wearable_total);
    InterlockedExchange(&g_wardrobe_user_inv_count, (LONG)vcount);
    InterlockedExchange(&g_wardrobe_unlocked_once, 1);

    snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
             "Unlocked %d wearable store items (%d newly flipped; in-place owned flags; user_inv=%d)",
             wearable_total, flipped_count, (int)vcount);
    InterlockedExchange(&g_wardrobe_last_ok, 1);
    BridgeLog("OK: %s", g_wardrobe_result_msg);
    return 1;
}

static int ExportWardrobeCatalogWorkerThread(void) {
    if (!g_wardrobe_sigs_ok) return 0;
    if (!g_wardrobe_catalog_path[0] || !g_wardrobe_catalog_tmp_path[0]) return 0;

    uint32_t item_count_u32 = 0;
    uint64_t item_array = 0;
    uint32_t db_count = 0;
    uint64_t db_table = 0;
    if (!SafeReadU32(ADDR_STORE_ITEM_COUNT, &item_count_u32)) return 0;
    int32_t item_count = (int32_t)item_count_u32;
    if (item_count <= 0 || item_count > 200000) return 0;
    if (!SafeReadU64(ADDR_STORE_ITEM_ARRAY, &item_array) || item_array == 0) return 0;
    if (!SafeReadU32(ADDR_STORE_DB_COUNT, &db_count) || (int32_t)db_count <= 0) return 0;
    if (!SafeReadU64(ADDR_STORE_DB_TABLE, &db_table) || db_table == 0) return 0;

    size_t total_bytes = (size_t)item_count * STORE_ITEM_STRIDE;
    if (!IsReadablePtr((uintptr_t)item_array, total_bytes)) return 0;

    FILE *cat_f = fopen(g_wardrobe_catalog_tmp_path, "wb");
    if (!cat_f) return 0;
    fprintf(cat_f, "{\n  \"ok\": true,\n  \"items\": [\n");

    int cat_emitted = 0;
    int aborted = 0;
    for (int32_t idx = 0; idx < item_count; idx++) {
        if ((idx & 255) == 0) {
            uint64_t cur_arr = 0;
            uint32_t cur_cnt = 0;
            int mode = GetRealGameMode();
            if (InterlockedCompareExchange(&g_stop_requested, 0, 0) != 0 ||
                (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) ||
                !SafeReadU64(ADDR_STORE_ITEM_ARRAY, &cur_arr) || cur_arr != item_array ||
                !SafeReadU32(ADDR_STORE_ITEM_COUNT, &cur_cnt) || (int32_t)cur_cnt != item_count) {
                aborted = 1;
                break;
            }
        }
        const uint8_t *it = (const uint8_t*)(uintptr_t)item_array + (size_t)idx * STORE_ITEM_STRIDE;
        if (!IsReadablePtr((uintptr_t)it, STORE_ITEM_STRIDE)) {
            aborted = 1;
            break;
        }
        uint32_t crc = 0;
        uint8_t body_slot = 0;
        int is_shoe = 0;
        if (!IsWearableStoreItemPtr(it, &crc, &body_slot, &is_shoe)) continue;

        uint64_t asset_ptr = *(const volatile uint64_t*)(it + OFF_STORE_ITEM_ASSET_PTR);
        char asset_buf[160];
        char name_buf[128];
        char cat_buf[65];
        SafeReadCstrBounded((uintptr_t)asset_ptr, asset_buf, sizeof(asset_buf));
        FormatWardrobeAssetName(asset_buf, name_buf, sizeof(name_buf));
        memcpy(cat_buf, it + OFF_STORE_ITEM_CAT_STR, 64);
        cat_buf[64] = '\0';

        if (cat_emitted > 0) fputs(",\n", cat_f);
        fprintf(cat_f, "    {\"crc\":\"0x%08X\",\"slot\":%u,\"shoe\":%s,\"name\":",
                (unsigned)crc, (unsigned)body_slot, is_shoe ? "true" : "false");
        WriteJsonEscaped(cat_f, name_buf[0] ? name_buf : (asset_buf[0] ? asset_buf : ""));
        fputs(",\"asset\":", cat_f);
        WriteJsonEscaped(cat_f, asset_buf);
        fputs(",\"cat\":", cat_f);
        WriteJsonEscaped(cat_f, cat_buf);
        fputc('}', cat_f);
        cat_emitted++;
    }

    if (aborted) {
        fclose(cat_f);
        DeleteFileA(g_wardrobe_catalog_tmp_path);
        return 0;
    }

    fprintf(cat_f, "\n  ],\n  \"total\": %d\n}\n", cat_emitted);
    fclose(cat_f);
    if (MoveFileExA(g_wardrobe_catalog_tmp_path, g_wardrobe_catalog_path, MOVEFILE_REPLACE_EXISTING)) {
        InterlockedExchange(&g_wardrobe_catalog_written, 1);
        InterlockedExchange(&g_wardrobe_catalog_force_export, 0);
        InterlockedExchange(&g_wardrobe_wearable_total, (LONG)cat_emitted);
        BridgeLog("OK: Exported %d wearable item(s) to wardrobe_catalog.json (worker thread)", cat_emitted);
        return 1;
    }
    return 0;
}

static void SnapshotWardrobeEquippedMainThread(void) {
    if (!g_wardrobe_state_path[0] || !g_wardrobe_state_tmp_path[0]) return;
    if (!IsMyPlayerUserDataReady()) return;
    uintptr_t ud_body = (uintptr_t)ADDR_USERDATA_MYPLAYER_BODY;
    if (!IsReadablePtr(ud_body + OFF_UD_EQUIP_DATA, 0x100U)) return;

    char shoe_home[128] = {0}, shoe_away[128] = {0}, shoe_street[128] = {0};
    SafeReadCstrBounded(ud_body + OFF_UD_SHOE_HOME, shoe_home, sizeof(shoe_home));
    SafeReadCstrBounded(ud_body + OFF_UD_SHOE_AWAY, shoe_away, sizeof(shoe_away));
    SafeReadCstrBounded(ud_body + OFF_UD_SHOE_STREET, shoe_street, sizeof(shoe_street));

    FILE *f = fopen(g_wardrobe_state_tmp_path, "wb");
    if (!f) return;

    fprintf(f, "{\n  \"ok\": true,\n  \"shoes\": {\n    \"home\": ");
    WriteJsonEscaped(f, shoe_home);
    fputs(",\n    \"away\": ", f);
    WriteJsonEscaped(f, shoe_away);
    fputs(",\n    \"street\": ", f);
    WriteJsonEscaped(f, shoe_street);
    fputs("\n  },\n  \"closets\": {\n", f);

    const int closets_to_dump[5] = {0, 1, 2, 3, 4};
    for (int ci = 0; ci < 5; ci++) {
        int c = closets_to_dump[ci];
        uintptr_t closet_base = ud_body + OFF_UD_CLOSET_BASE + (size_t)c * UD_CLOSET_STRIDE;
        fprintf(f, "    \"%d\": [", c);
        int emitted = 0;
        if (IsReadablePtr(closet_base, (size_t)UD_CLOSET_MAX_SLOTS * UD_ACC_ITEM_STRIDE)) {
            for (int s = 0; s < UD_CLOSET_MAX_SLOTS; s++) {
                const uint8_t *slot = (const uint8_t*)(closet_base + (size_t)s * UD_ACC_ITEM_STRIDE);
                uint32_t flags = *(const volatile uint32_t*)(slot + OFF_ACC_ITEM_FLAGS);
                if ((flags & 0x80000000U) == 0U) continue;
                uint32_t item_crc = *(const volatile uint32_t*)(slot + OFF_ACC_ITEM_CRC);
                uint32_t slot_crc = *(const volatile uint32_t*)(slot + OFF_ACC_ITEM_SLOT_CRC);
                char asset_buf[96];
                SafeReadCstrBounded((uintptr_t)(slot + OFF_ACC_ITEM_ASSET), asset_buf, sizeof(asset_buf));
                fprintf(f, "%s\n      {\"slot_idx\":%d,\"slot_crc\":\"0x%08X\",\"item_crc\":\"0x%08X\",\"flags\":\"0x%08X\",\"asset\":",
                        emitted ? "," : "", s, (unsigned)slot_crc, (unsigned)item_crc, (unsigned)flags);
                WriteJsonEscaped(f, asset_buf);
                fputc('}', f);
                emitted++;
            }
        }
        fprintf(f, "%s]%s\n", emitted ? "\n    " : "", (ci + 1 < 5) ? "," : "");
    }
    fputs("  }\n}\n", f);
    fclose(f);
    if (MoveFileExA(g_wardrobe_state_tmp_path, g_wardrobe_state_path, MOVEFILE_REPLACE_EXISTING)) {
        InterlockedExchange(&g_wardrobe_state_written_once, 1);
    }
}

static int EquipWardrobeCrcMainThread(uint32_t crc, int closet_idx) {
    if (!g_wardrobe_sigs_ok || crc == 0U) {
        snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
                 "Wardrobe equip unavailable (sigs=%d, crc=0x%08X)", g_wardrobe_sigs_ok, (unsigned)crc);
        InterlockedExchange(&g_wardrobe_last_ok, 0);
        return 0;
    }

    int targets[2] = {0, 0};
    int n_targets = 0;
    if (closet_idx == -1) {
        targets[0] = 0;
        targets[1] = 1;
        n_targets = 2;
    } else if (closet_idx >= 0 && closet_idx < UD_CLOSET_COUNT) {
        targets[0] = closet_idx;
        n_targets = 1;
    } else {
        snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
                 "Invalid closet index %d", closet_idx);
        InterlockedExchange(&g_wardrobe_last_ok, 0);
        return 0;
    }

    uint32_t db_count = 0;
    uint64_t db_table = 0;
    uintptr_t ud_body = (uintptr_t)ADDR_USERDATA_MYPLAYER_BODY;
    if (!IsMyPlayerUserDataReady() ||
        !SafeReadU32(ADDR_STORE_DB_COUNT, &db_count) || (int32_t)db_count <= 0 ||
        !SafeReadU64(ADDR_STORE_DB_TABLE, &db_table) || db_table == 0 ||
        !IsWritablePtr(ud_body + OFF_UD_EQUIP_DATA, 0x100U)) {
        snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
                 "MYPLAYER_EQUIP_DATA or store DB not active yet");
        InterlockedExchange(&g_wardrobe_last_ok, 0);
        return 0;
    }

    void *item = ((FnFindOnlineStoreItemByCrc)ADDR_FIND_STORE_ITEM_BY_CRC)(crc);
    if (!item || !IsReadablePtr((uintptr_t)item, STORE_ITEM_STRIDE)) {
        snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
                 "Store item CRC 0x%08X not found", (unsigned)crc);
        InterlockedExchange(&g_wardrobe_last_ok, 0);
        return 0;
    }

    uint8_t body_slot = *(const volatile uint8_t*)((const uint8_t*)item + OFF_STORE_ITEM_BODY_SLOT);
    uint32_t type_flags = *(const volatile uint32_t*)((const uint8_t*)item + OFF_STORE_ITEM_TYPE_FLAGS);
    int is_shoe = ((type_flags & STORE_ITEM_TYPE_MASK) == STORE_ITEM_TYPE_SHOES);
    if (is_shoe) {
        uint64_t mode_ctx = 0;
        if (!SafeReadU64(ADDR_PTR_MODE_CTX, &mode_ctx) || mode_ctx == 0) {
            snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
                     "Mode context not active yet for shoe equip (load MyCAREER Hub first)");
            InterlockedExchange(&g_wardrobe_last_ok, 0);
            return 0;
        }
    }

    GrantOnlineStoreItemMainThread(crc, 0);
    RecordOfflineStoreCrc(crc);
    if (g_sig_validate_clothes_ok && !g_validate_clothes_bypassed) {
        ApplyValidateClothesBypass(1);
    }

    BridgeLog("WARDROBE Equip PRE: crc=0x%08X slot=%u shoe=%d closet=%d body=0x%llx",
              (unsigned)crc, (unsigned)body_slot, is_shoe, closet_idx, (unsigned long long)ud_body);

    for (int i = 0; i < n_targets; i++) {
        ((FnEquipStoreItem)ADDR_EQUIP_STORE_ITEM)(
            item, (void*)ud_body, targets[i], body_slot, 0, 0);
    }
    ((FnSyncEquipData)ADDR_SYNC_EQUIP_DATA)((void*)ud_body);
    ((FnMarkUserDataDirty)ADDR_MARK_USERDATA_DIRTY)((void*)(uintptr_t)ADDR_USERDATA_MYPLAYER, 1);

    SnapshotWardrobeEquippedMainThread();

    uint64_t vec_ptr = 0;
    if (SafeReadU64(ADDR_PTR_USER_INVENTORY, &vec_ptr) && vec_ptr != 0 &&
        IsReadablePtr((uintptr_t)vec_ptr, sizeof(int32_t))) {
        int32_t vc = *(const volatile int32_t*)(uintptr_t)vec_ptr;
        if (vc >= 0 && vc <= 300000) InterlockedExchange(&g_wardrobe_user_inv_count, (LONG)vc);
    }

    snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
             "Equipped CRC 0x%08X (slot=%u) into closet=%s and synced CareerData",
             (unsigned)crc, (unsigned)body_slot, (closet_idx == -1) ? "Home+Away" :
             (closet_idx == 0 ? "Home(0)" : (closet_idx == 1 ? "Away(1)" :
              (closet_idx == 4 ? "Street(4)" : "Closet"))));
    InterlockedExchange(&g_wardrobe_last_ok, 1);
    BridgeLog("OK: %s", g_wardrobe_result_msg);
    return 1;
}

static int UnequipWardrobeSlotMainThread(uint32_t slot_crc, int closet_idx) {
    if (!g_wardrobe_sigs_ok || slot_crc == 0U) {
        snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
                 "Wardrobe unequip unavailable");
        InterlockedExchange(&g_wardrobe_last_ok, 0);
        return 0;
    }

    int targets[2] = {0, 0};
    int n_targets = 0;
    if (closet_idx == -1) {
        targets[0] = 0;
        targets[1] = 1;
        n_targets = 2;
    } else if (closet_idx >= 0 && closet_idx < UD_CLOSET_COUNT) {
        targets[0] = closet_idx;
        n_targets = 1;
    } else {
        snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
                 "Invalid closet index %d", closet_idx);
        InterlockedExchange(&g_wardrobe_last_ok, 0);
        return 0;
    }

    uintptr_t ud_body = (uintptr_t)ADDR_USERDATA_MYPLAYER_BODY;
    if (!IsMyPlayerUserDataReady() || !IsWritablePtr(ud_body + OFF_UD_EQUIP_DATA, 0x100U)) {
        snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
                 "MYPLAYER_EQUIP_DATA not active yet");
        InterlockedExchange(&g_wardrobe_last_ok, 0);
        return 0;
    }

    BridgeLog("WARDROBE Unequip PRE: slot_crc=0x%08X closet=%d body=0x%llx",
              (unsigned)slot_crc, closet_idx, (unsigned long long)ud_body);

    for (int i = 0; i < n_targets; i++) {
        ((FnUnequipAccessory)ADDR_UNEQUIP_ACCESSORY)((void*)ud_body, targets[i], slot_crc);
    }
    ((FnSyncEquipData)ADDR_SYNC_EQUIP_DATA)((void*)ud_body);
    ((FnMarkUserDataDirty)ADDR_MARK_USERDATA_DIRTY)((void*)(uintptr_t)ADDR_USERDATA_MYPLAYER, 1);

    SnapshotWardrobeEquippedMainThread();

    snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
             "Unequipped slot 0x%08X from closet=%d and synced CareerData",
             (unsigned)slot_crc, closet_idx);
    InterlockedExchange(&g_wardrobe_last_ok, 1);
    BridgeLog("OK: %s", g_wardrobe_result_msg);
    return 1;
}

static int ParseWardrobeCmdFile(uint32_t *out_crc, uint32_t *out_slot_crc, int *out_closet) {
    if (out_crc) *out_crc = 0U;
    if (out_slot_crc) *out_slot_crc = 0U;
    if (out_closet) *out_closet = -1;
    if (!g_wardrobe_cmd_path[0]) return 0;
    FILE *f = fopen(g_wardrobe_cmd_path, "r");
    if (!f) return 0;

    char line[128];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == '\r' || *p == '\n' || *p == '#') continue;
        char *eq = strchr(p, '=');
        if (!eq) continue;
        *eq = '\0';
        char key[32] = {0};
        SanitizeToken(p, key, sizeof(key));
        char *vp = eq + 1;
        while (*vp == ' ' || *vp == '\t') vp++;
        errno = 0;
        char *endp = NULL;
        if (strcmp(key, "crc") == 0 && out_crc) {
            unsigned long v = strtoul(vp, &endp, 0);
            if (errno == 0 && endp != vp) *out_crc = (uint32_t)v;
        } else if (strcmp(key, "slot_crc") == 0 && out_slot_crc) {
            unsigned long v = strtoul(vp, &endp, 0);
            if (errno == 0 && endp != vp) *out_slot_crc = (uint32_t)v;
        } else if (strcmp(key, "closet") == 0 && out_closet) {
            long v = strtol(vp, &endp, 0);
            if (errno == 0 && endp != vp && v >= -1L && v < (long)UD_CLOSET_COUNT) {
                *out_closet = (int)v;
            }
        }
    }
    fclose(f);
    return 1;
}

static int RequestWardrobeMainThread(LONG req_mode, char *msg, size_t msg_sz) {
    if (!g_wardrobe_sigs_ok || !g_hook_gamemode_ok) {
        snprintf(msg, msg_sz, "Native wardrobe bridge not active yet (restart NBA 2K22)");
        return 0;
    }
    int mode = GetRealGameMode();
    if (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) {
        snprintf(msg, msg_sz, "Load a MyCAREER save first for native wardrobe actions");
        return 0;
    }

    LONG prev_seq = InterlockedCompareExchange(&g_wardrobe_done_seq, 0, 0);
    InterlockedExchange(&g_wardrobe_req_mode, req_mode);

    for (int iter = 0; iter < 80; iter++) {
        if (InterlockedCompareExchange(&g_wardrobe_done_seq, 0, 0) != prev_seq) {
            snprintf(msg, msg_sz, "%s", g_wardrobe_result_msg);
            return (int)InterlockedCompareExchange(&g_wardrobe_last_ok, 0, 0);
        }
        Sleep(25);
    }

    InterlockedExchange(&g_wardrobe_req_mode, 0);
    snprintf(msg, msg_sz, "Timed out waiting for game main thread");
    return 0;
}

static int WardrobeUnlockCommand(char *msg, size_t msg_sz) {
    return RequestWardrobeMainThread(1L, msg, msg_sz);
}

static int WardrobeRefreshCommand(char *msg, size_t msg_sz) {
    return RequestWardrobeMainThread(2L, msg, msg_sz);
}

static int WardrobeEquipCommand(char *msg, size_t msg_sz) {
    uint32_t crc = 0, slot_crc = 0;
    int closet = -1;
    if (!ParseWardrobeCmdFile(&crc, &slot_crc, &closet) || crc == 0U) {
        snprintf(msg, msg_sz, "wardrobe_cmd.txt missing or invalid crc");
        return 0;
    }
    g_wardrobe_req_crc = crc;
    g_wardrobe_req_closet = closet;
    return RequestWardrobeMainThread(3L, msg, msg_sz);
}

static int WardrobeUnequipCommand(char *msg, size_t msg_sz) {
    uint32_t crc = 0, slot_crc = 0;
    int closet = -1;
    if (!ParseWardrobeCmdFile(&crc, &slot_crc, &closet) || slot_crc == 0U) {
        snprintf(msg, msg_sz, "wardrobe_cmd.txt missing or invalid slot_crc");
        return 0;
    }
    g_wardrobe_req_slot_crc = slot_crc;
    g_wardrobe_req_closet = closet;
    return RequestWardrobeMainThread(4L, msg, msg_sz);
}

__attribute__((noinline))
static void ServiceMainThreadProgressionTasks(int mode) {
    if ((!g_prog_sigs_ok && !g_badge_sigs_ok && !g_hook_badge_commit_ok &&
         !g_sig_mark_ud_dirty_ok && !g_acc_sigs_ok &&
         !g_wardrobe_sigs_ok && !g_cfg.offline_neighborhood_guard) ||
        (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE)) {
        return;
    }
    LONG ovr_req = g_prog_sigs_ok ? InterlockedCompareExchange(&g_attr_max_req_mode, 0, 0) : 0;
    LONG badge_req = g_badge_sigs_ok ? InterlockedCompareExchange(&g_badge_auto_req_pending, 0, 0) : 0;
    LONG acc_req = g_acc_sigs_ok ? InterlockedCompareExchange(&g_acc_req_mode, 0, 0) : 0;
    LONG wardrobe_req = g_wardrobe_sigs_ok ? InterlockedCompareExchange(&g_wardrobe_req_mode, 0, 0) : 0;
    LONG ud_dirty_req = g_sig_mark_ud_dirty_ok ? InterlockedCompareExchange(&g_ud_dirty_req, 0, 0) : 0;
    ULONGLONG now = GetTickCount64();
    int poll_due = (now >= (ULONGLONG)g_live_ovr_last_tick + 1000ULL);
    if (!ovr_req && !badge_req && !acc_req && !wardrobe_req && !ud_dirty_req && !poll_due) return;

    if (InterlockedCompareExchange(&g_attr_max_in_progress, 1, 0) != 0) return;

    if (((FnIsMainThread)ADDR_IS_MAIN_THREAD)() != 0) {
        int handled_req = 0;
        if (g_sig_mark_ud_dirty_ok && InterlockedExchange(&g_ud_dirty_req, 0L) != 0L) {
            MarkMyPlayerUserDataDirtySafe();
            handled_req = 1;
        }
        if (g_wardrobe_sigs_ok && InterlockedCompareExchange(&g_wardrobe_req_mode, 0, 0) != 0) {
            LONG claimed = InterlockedExchange(&g_wardrobe_req_mode, 0);
            if (claimed != 0) {
                if (claimed == 1L) {
                    if (UnlockWardrobeOwnedBitsMainThread()) {
                        InterlockedExchange(&g_wardrobe_catalog_force_export, 1);
                        SnapshotWardrobeEquippedMainThread();
                    } else {
                        snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
                                 "Store catalog not initialized in memory yet (enter Locker or Store once)");
                        InterlockedExchange(&g_wardrobe_last_ok, 0);
                    }
                } else if (claimed == 2L) {
                    if (!InterlockedCompareExchange(&g_wardrobe_catalog_written, 0, 0)) {
                        InterlockedExchange(&g_wardrobe_catalog_force_export, 1);
                    }
                    SnapshotWardrobeEquippedMainThread();
                    snprintf(g_wardrobe_result_msg, sizeof(g_wardrobe_result_msg),
                             "Refreshed live equipped wardrobe closets (%d unlocked)",
                             (int)InterlockedCompareExchange(&g_wardrobe_unlocked_count, 0, 0));
                    InterlockedExchange(&g_wardrobe_last_ok, 1);
                } else if (claimed == 3L) {
                    EquipWardrobeCrcMainThread(g_wardrobe_req_crc, g_wardrobe_req_closet);
                } else if (claimed == 4L) {
                    UnequipWardrobeSlotMainThread(g_wardrobe_req_slot_crc, g_wardrobe_req_closet);
                }
                handled_req = 1;
                InterlockedIncrement(&g_wardrobe_done_seq);
            }
        }
        if (g_prog_sigs_ok && InterlockedCompareExchange(&g_attr_max_req_mode, 0, 0) != 0) {
            LONG claimed = InterlockedExchange(&g_attr_max_req_mode, 0);
            if (claimed != 0) {
                ApplyMaxAttributes99MainThread((int)claimed);
                handled_req = 1;
                InterlockedIncrement(&g_attr_max_done_seq);
            }
        }
        if (g_badge_sigs_ok && InterlockedCompareExchange(&g_badge_auto_req_pending, 0, 0) != 0) {
            LONG claimed = InterlockedExchange(&g_badge_auto_req_pending, 0);
            if (claimed != 0) {
                ApplyAutoMaxBadgesMainThread(0);
                handled_req = 1;
                InterlockedIncrement(&g_badge_auto_done_seq);
            }
        }
        if (g_acc_sigs_ok && InterlockedCompareExchange(&g_acc_req_mode, 0, 0) != 0) {
            LONG claimed = InterlockedExchange(&g_acc_req_mode, 0);
            if (claimed != 0) {
                uintptr_t cd = 0;
                if (IsProgressionDataReady(&cd)) {
                    if (claimed == 1L) {
                        ApplySavedAccessoriesMainThread(cd, 0, 0);
                    } else if (claimed == 3L) {
                        ClearAccessoriesMainThread(cd);
                    } else {
                        uintptr_t pds[4] = {0, 0, 0, 0};
                        int pd_count = CollectMyPlayerPDsMainThread(cd, PLAYERDATA_ACCESSORY_MIN_SIZE, 1, 1, pds);
                        if (pd_count > 0) {
                            SnapshotAccessoriesFromPDMainThread(pds[0], pd_count);
                            snprintf(g_acc_result_msg, sizeof(g_acc_result_msg),
                                     "Refreshed %d accessory field(s) from %d PlayerData",
                                     ACC_FIELD_COUNT, pd_count);
                            InterlockedExchange(&g_acc_last_ok, 1);
                        } else {
                            snprintf(g_acc_result_msg, sizeof(g_acc_result_msg),
                                     "MyPLAYER PLAYERDATA not active in memory yet");
                            InterlockedExchange(&g_acc_last_ok, 0);
                        }
                    }
                } else {
                    snprintf(g_acc_result_msg, sizeof(g_acc_result_msg),
                             "MyCAREER progression data not ready yet");
                    InterlockedExchange(&g_acc_last_ok, 0);
                }
                handled_req = 1;
                InterlockedIncrement(&g_acc_done_seq);
            }
        }
        if (handled_req) {
            g_live_ovr_last_tick = (LONG64)now;
        } else if (poll_due) {
            g_live_ovr_last_tick = (LONG64)now;
            if (g_wardrobe_sigs_ok && g_cfg.auto_unlock_wardrobe &&
                InterlockedCompareExchange(&g_wardrobe_unlocked_once, 0, 0) == 0) {
                UnlockWardrobeOwnedBitsMainThread();
            }
            if (g_wardrobe_sigs_ok &&
                InterlockedCompareExchange(&g_wardrobe_state_written_once, 0, 0) == 0 &&
                IsMyPlayerUserDataReady()) {
                SnapshotWardrobeEquippedMainThread();
            }
            if (g_cfg.offline_neighborhood_guard &&
                (mode == GAMEMODE_MYCAREER || mode == GAMEMODE_CAREEROFFLINE)) {
                uintptr_t cd_guard = GetCareerDataPtr();
                if (cd_guard != 0) {
                    uint32_t ev = 0;
                    int32_t arena_id = 0, tk_act = 0;
                    SafeReadU32(cd_guard + OFF_CD_STORY_EVENT, &ev);
                    SafeReadI32(ADDR_TKWORLD_ARENA_ID, &arena_id);
                    SafeReadI32(ADDR_TKWORLD_ACTIVATED, &tk_act);
                    if (ev == STORY_EVENT_NEIGHBORHOOD && !(tk_act && arena_id == ARENA_ID_TEAM_PRACTICE)) {
                        if (SafeWriteU32(cd_guard + OFF_CD_STORY_EVENT, STORY_EVENT_OFFLINE_HUB)) {
                            InterlockedIncrement64(&g_story_event_heals);
                            BridgeLog("INFO: Healed offline STORY_EVENT 0x0F -> 0x1E (prevented Neighborhood save lockout)");
                        }
                    }
                }
            }
            uintptr_t cd = 0;
            if (IsProgressionDataReady(&cd)) {
                if (g_prog_sigs_ok) {
                    RefreshLiveOvrStatsMainThread(cd);
                }
                if (g_badge_sigs_ok) {
                    if (g_cfg.auto_max_badges) {
                        ApplyAutoMaxBadgesMainThread(1);
                    }
                    RefreshLiveBadgeMetaMainThread(cd);
                }
                if (g_hook_badge_commit_ok) {
                    MaintainOfflineBadgesMainThread(cd);
                }
                if (g_acc_sigs_ok) {
                    uintptr_t pds[4] = {0, 0, 0, 0};
                    int pd_count = CollectMyPlayerPDsMainThread(cd, PLAYERDATA_ACCESSORY_MIN_SIZE, 1, 0, pds);
                    if (pd_count > 0) {
                        if (g_saved_acc_count > 0 &&
                            (g_saved_acc_auto_apply || !InterlockedCompareExchange(&g_saved_acc_applied_once, 0, 0))) {
                            ApplySavedAccessoriesToPDsMainThread(pds, pd_count, 1, 1);
                        } else {
                            SnapshotAccessoriesFromPDMainThread(pds[0], pd_count);
                        }
                    } else {
                        int prev_v = (int)InterlockedExchange(&g_live_acc_valid, 0);
                        InterlockedExchange(&g_live_acc_pd_count, 0);
                        InterlockedExchange(&g_saved_acc_applied_once, 0);
                        if (prev_v) InterlockedExchange(&g_acc_state_dirty, 1);
                    }
                }
            } else {
                InterlockedExchange(&g_live_ovr_valid, 0);
                InterlockedExchange(&g_live_badge_meta_valid, 0);
                InterlockedExchange(&g_saved_badges_applied_once, 0L);
                InterlockedExchange(&g_live_badges_equipped, 0L);
                InterlockedExchange(&g_live_badges_pts, 0L);
                int prev_v = (int)InterlockedExchange(&g_live_acc_valid, 0);
                InterlockedExchange(&g_live_acc_pd_count, 0);
                InterlockedExchange(&g_saved_acc_applied_once, 0);
                if (prev_v) InterlockedExchange(&g_acc_state_dirty, 1);
            }
        }
    }

    InterlockedExchange(&g_attr_max_in_progress, 0);
}

static int RequestMaxAttributes99(int unlock_all_caps, char *msg, size_t msg_sz) {
    if (!g_prog_sigs_ok || !g_hook_gamemode_ok) {
        snprintf(msg, msg_sz, "Progression/99-OVR signatures not active (restart NBA 2K22)");
        return 0;
    }
    int mode = GetRealGameMode();
    if (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) {
        snprintf(msg, msg_sz, "Load a MyCAREER save first to set 99 OVR");
        return 0;
    }
    if (GetCareerDataPtr() == 0) {
        snprintf(msg, msg_sz, "CAREERMODE_DATA not active yet");
        return 0;
    }

    LONG prev_seq = InterlockedCompareExchange(&g_attr_max_done_seq, 0, 0);
    InterlockedExchange(&g_attr_max_req_mode, unlock_all_caps ? 2L : 1L);

    for (int iter = 0; iter < 60; iter++) {
        if (InterlockedCompareExchange(&g_attr_max_done_seq, 0, 0) != prev_seq) {
            snprintf(msg, msg_sz, "%s", g_attr_max_result_msg);
            return (int)InterlockedCompareExchange(&g_attr_max_last_ok, 0, 0);
        }
        Sleep(25);
    }

    InterlockedExchange(&g_attr_max_req_mode, 0);
    snprintf(msg, msg_sz, "Timed out waiting for game main thread (unpause or enter MyCAREER menu)");
    return 0;
}

static int SetOfflineSP(uint32_t amount, char *msg, size_t msg_sz) {
    uintptr_t obj = GetCareerCurrencyObjPtr();
    if (!obj) {
        snprintf(msg, msg_sz, "Offline currency pointer not ready");
        return 0;
    }
    if (amount > 99999999U) amount = 99999999U;
    if (!SafeWriteU32(obj + OFF_CAREER_OFFLINE_SP, amount)) {
        snprintf(msg, msg_sz, "Offline SP address not writable");
        return 0;
    }
    snprintf(msg, msg_sz, "Offline SP set to %u", amount);
    return 1;
}

static int SetOnlineCurrencies(int64_t vc, int64_t mt, int64_t tokens, char *msg, size_t msg_sz) {
    int updated = 0;
    if (vc >= 0 && SafeWriteI64(ADDR_GLOBAL_VC_ARRAY + 0, vc)) updated++;
    if (mt >= 0 && SafeWriteI64(ADDR_GLOBAL_VC_ARRAY + 8, mt)) updated++;
    if (tokens >= 0 && SafeWriteI64(ADDR_GLOBAL_VC_ARRAY + 16, tokens)) updated++;
    if (updated == 0) {
        snprintf(msg, msg_sz, "Global VC array not writable yet");
        return 0;
    }
    snprintf(msg, msg_sz, "Global currencies updated (VC/MT/Tokens)");
    return 1;
}

static int SetBadgePointsSafe(const int cat_pts[4], int extra_per_cat, char *msg, size_t msg_sz) {
    int mode = GetRealGameMode();
    if (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) {
        snprintf(msg, msg_sz, "Enter MyCAREER save first to edit Badge Points");
        return 0;
    }
    uintptr_t cd = GetCareerDataPtr();
    if (!cd || !IsWritablePtr(cd + OFF_CD_BADGE_EARNED, 0x60)) {
        snprintf(msg, msg_sz, "CAREERMODE_DATA not active yet");
        return 0;
    }
    uintptr_t pool_addr = ADDR_USERDATA_MYPLAYER + OFF_UD_EXTRA_BADGE_POOL;
    uint32_t pool_raw = 0;
    if (!SafeReadU32(pool_addr, &pool_raw) || !IsWritablePtr(pool_addr, sizeof(uint32_t))) {
        snprintf(msg, msg_sz, "USERDATA_MYPLAYER extra badge pool not ready");
        return 0;
    }

    if (extra_per_cat < 0) extra_per_cat = 0;
    if (extra_per_cat > 63) extra_per_cat = 63;

    /* Clear index 0 (NONE) and sum extra over unused 5..8 only */
    SafeWriteU16(cd + OFF_CD_BADGE_EXTRA, 0U);
    SafeWriteU16(cd + OFF_CD_BADGE_EARNED, 0U);

    uint32_t existing_other_extra = 0;
    for (int i = BADGE_CAT_MAX + 1; i < 9; i++) {
        uint16_t v = 0;
        SafeReadU16(cd + OFF_CD_BADGE_EXTRA + (size_t)i * 2U, &v);
        existing_other_extra += v;
    }

    uint32_t pool_target = existing_other_extra + (uint32_t)extra_per_cat * 4U;
    if (pool_target > 255U) {
        extra_per_cat = (int)((255U - (existing_other_extra < 255U ? existing_other_extra : 255U)) / 4U);
        pool_target = existing_other_extra + (uint32_t)extra_per_cat * 4U;
    }

    /* Update 8-bit extra pool in USERDATA_MYPLAYER + 0x2822c (bits 1..8) */
    uint32_t new_pool_raw = (pool_raw & ~0x1FEU) | ((pool_target & 0xFFU) << 1);
    SafeWriteU32(pool_addr, new_pool_raw);

    int applied_pts[4] = {0, 0, 0, 0};
    for (int i = 0; i < 4; i++) {
        int cat = BADGE_CAT_MIN + i;
        int desired = cat_pts[i];
        if (desired < extra_per_cat) desired = extra_per_cat;
        if (desired > 200) desired = 200;
        applied_pts[i] = desired;
        SafeWriteU16(cd + OFF_CD_BADGE_EXTRA + (size_t)cat * 2U, (uint16_t)extra_per_cat);
        SafeWriteU16(cd + OFF_CD_BADGE_EARNED + (size_t)cat * 2U, (uint16_t)desired);
    }
    g_live_ovr_last_tick = 0;
    InterlockedExchange(&g_ud_dirty_req, 1L);

    snprintf(msg, msg_sz, "Badge points set [%d,%d,%d,%d] (extra=%d, pool=%u)",
             applied_pts[0], applied_pts[1], applied_pts[2], applied_pts[3],
             extra_per_cat, pool_target);
    return 1;
}

static int RequestAutoMaxBadges(char *msg, size_t msg_sz) {
    if (!g_badge_sigs_ok || !g_hook_gamemode_ok) {
        int fallback_cats[4] = {80, 60, 60, 60};
        return SetBadgePointsSafe(fallback_cats, 59, msg, msg_sz);
    }
    int mode = GetRealGameMode();
    if (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) {
        snprintf(msg, msg_sz, "Enter MyCAREER save first to auto-max Badge Points");
        return 0;
    }
    if (GetCareerDataPtr() == 0) {
        snprintf(msg, msg_sz, "CAREERMODE_DATA not active yet");
        return 0;
    }

    LONG prev_seq = InterlockedCompareExchange(&g_badge_auto_done_seq, 0, 0);
    InterlockedExchange(&g_badge_auto_req_pending, 1L);

    for (int iter = 0; iter < 60; iter++) {
        if (InterlockedCompareExchange(&g_badge_auto_done_seq, 0, 0) != prev_seq) {
            snprintf(msg, msg_sz, "%s", g_badge_auto_result_msg);
            return (int)InterlockedCompareExchange(&g_badge_auto_last_ok, 0, 0);
        }
        Sleep(25);
    }

    InterlockedExchange(&g_badge_auto_req_pending, 0);
    snprintf(msg, msg_sz, "Timed out waiting for game main thread (unpause or enter MyCAREER menu)");
    return 0;
}

static int SetPreludeOverFlag(int val, char *msg, size_t msg_sz) {
    int mode = GetRealGameMode();
    if (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) {
        snprintf(msg, msg_sz, "Enter MyCAREER save first to edit IsPreludeOver");
        return 0;
    }
    uintptr_t cd = GetCareerDataPtr();
    if (!cd) {
        snprintf(msg, msg_sz, "CAREERMODE_DATA not active yet");
        return 0;
    }
    uint8_t b = val ? 1 : 0;
    if (!SafeWriteU8(cd + OFF_CD_STORY_DATA + OFF_SD_PRELUDE_OVER, b)) {
        snprintf(msg, msg_sz, "StoryData+0xc3 not writable");
        return 0;
    }
    snprintf(msg, msg_sz, "IsPreludeOver set to %u", b);
    return 1;
}

static int QueueStoryScene(const char *slot, uint32_t scene_id, char *msg, size_t msg_sz) {
    int mode = GetRealGameMode();
    if (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) {
        snprintf(msg, msg_sz, "Enter MyCAREER save first to trigger StoryScene");
        return 0;
    }
    if (scene_id == 0 || scene_id > STORY_SCENE_MAX_ID) {
        snprintf(msg, msg_sz, "Scene ID must be between 1..%u", (unsigned)STORY_SCENE_MAX_ID);
        return 0;
    }
    uintptr_t cd = GetCareerDataPtr();
    if (!cd) {
        snprintf(msg, msg_sz, "CAREERMODE_DATA not active yet");
        return 0;
    }
    uintptr_t off = OFF_SD_QUEUED_SCENE;
    const char *label = "queued_story";
    if (slot && _stricmp(slot, "oncourt") == 0) {
        off = OFF_SD_ONCOURT_SCENE;
        label = "oncourt";
    } else if (slot && _stricmp(slot, "pregame") == 0) {
        off = OFF_SD_PREGAME_SCENE;
        label = "pregame";
    }
    if (!SafeWriteU32(cd + OFF_CD_STORY_DATA + off, scene_id)) {
        snprintf(msg, msg_sz, "StoryData scene slot not writable");
        return 0;
    }
    snprintf(msg, msg_sz, "Scene %u queued into slot %s", (unsigned)scene_id, label);
    return 1;
}

static int AddPurchasedItemCrc(uint32_t category, uint32_t crc, char *msg, size_t msg_sz) {
    int mode = GetRealGameMode();
    if (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) {
        snprintf(msg, msg_sz, "Enter MyCAREER save first for AddPurchased");
        return 0;
    }
    if (category >= PURCHASED_MAX_CATS || crc == 0) {
        snprintf(msg, msg_sz, "Invalid category (0..%d) or CRC (nonzero)", PURCHASED_MAX_CATS - 1);
        return 0;
    }
    uintptr_t cd = GetCareerDataPtr();
    if (!cd) {
        snprintf(msg, msg_sz, "CAREERMODE_DATA not active yet");
        return 0;
    }
    uintptr_t arr = cd + OFF_CD_PURCHASED_BASE + (uintptr_t)category * PURCHASED_CAT_STRIDE;
    if (!IsWritablePtr(arr, PURCHASED_CAT_SLOTS * sizeof(uint32_t))) {
        snprintf(msg, msg_sz, "Purchased array cat=%u not writable", (unsigned)category);
        return 0;
    }
    for (int i = 0; i < PURCHASED_CAT_SLOTS; i++) {
        uint32_t cur = 0;
        SafeReadU32(arr + (size_t)i * 4U, &cur);
        if (cur == crc) {
            snprintf(msg, msg_sz, "CRC 0x%08X already exists in category %u slot %d", (unsigned)crc, (unsigned)category, i);
            return 1;
        }
        if (cur == 0) {
            SafeWriteU32(arr + (size_t)i * 4U, crc);
            snprintf(msg, msg_sz, "CRC 0x%08X added to category %u slot %d", (unsigned)crc, (unsigned)category, i);
            return 1;
        }
    }
    snprintf(msg, msg_sz, "Category %u is full (%d slots)", (unsigned)category, PURCHASED_CAT_SLOTS);
    return 0;
}

/* Minimal flat-object JSON parsing helpers */
static const char* FindJsonValue(const char *json, const char *key) {
    if (!json || !key) return NULL;
    char pat[128];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = json;
    while ((p = strstr(p, pat)) != NULL) {
        const char *q = p + strlen(pat);
        while (*q && (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')) q++;
        if (*q == ':') {
            q++;
            while (*q && (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')) q++;
            return q;
        }
        p = q;
    }
    return NULL;
}

static int JsonGetI64(const char *json, const char *key, int64_t *out) {
    const char *v = FindJsonValue(json, key);
    if (!v) return 0;
    if (strncmp(v, "true", 4) == 0) { *out = 1; return 1; }
    if (strncmp(v, "false", 5) == 0) { *out = 0; return 1; }
    if (!isdigit((unsigned char)*v) && *v != '-' && *v != '+') return 0;
    errno = 0;
    char *endptr = NULL;
    long long val = strtoll(v, &endptr, 0);
    if (errno != 0 || endptr == v) return 0;
    *out = (int64_t)val;
    return 1;
}

static int JsonGetDouble(const char *json, const char *key, double *out) {
    const char *v = FindJsonValue(json, key);
    if (!v) return 0;
    if (!isdigit((unsigned char)*v) && *v != '-' && *v != '+' && *v != '.') return 0;
    errno = 0;
    char *endptr = NULL;
    double val = strtod(v, &endptr);
    if (errno != 0 || endptr == v) return 0;
    *out = val;
    return 1;
}

static int JsonGetStr(const char *json, const char *key, char *out, size_t out_sz) {
    const char *v = FindJsonValue(json, key);
    if (!v || *v != '"') return 0;
    v++;
    size_t i = 0;
    while (*v && *v != '"' && i + 1 < out_sz) {
        if (*v == '\\' && v[1] != '\0') {
            v++;
        }
        out[i++] = *v++;
    }
    out[i] = '\0';
    return 1;
}

static char* ReadTextFile(const char *path, size_t max_bytes) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz < 0 || (size_t)sz > max_bytes) { fclose(f); return NULL; }
    rewind(f);
    char *buf = (char*)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t rd = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[rd] = '\0';
    return buf;
}

static void SaveBridgeConfig(void) {
    char tmp[MAX_PATH * 2 + 16];
    int n = snprintf(tmp, sizeof(tmp), "%s.tmp", g_cfg_path);
    if (n <= 0 || (size_t)n >= sizeof(tmp)) return;
    FILE *f = fopen(tmp, "wb");
    if (!f) return;
    fprintf(f,
        "{\n"
        "  \"cutscene_bridge\": %d,\n"
        "  \"bypass_validate_clothes\": %d,\n"
        "  \"freeze_sp\": %d,\n"
        "  \"freeze_sp_val\": %u,\n"
        "  \"freeze_vc\": %d,\n"
        "  \"freeze_vc_val\": %lld,\n"
        "  \"auto_max_badges\": %d,\n"
        "  \"offline_store_purchase\": %d,\n"
        "  \"offline_practice_fix\": %d,\n"
        "  \"max_all_include_ovr\": %d,\n"
        "  \"offline_neighborhood_guard\": %d,\n"
        "  \"auto_unlock_wardrobe\": %d\n"
        "}\n",
        g_cfg.cutscene_bridge ? 1 : 0,
        g_cfg.bypass_validate_clothes ? 1 : 0,
        g_cfg.freeze_sp ? 1 : 0,
        (unsigned)g_cfg.freeze_sp_val,
        g_cfg.freeze_vc ? 1 : 0,
        (long long)g_cfg.freeze_vc_val,
        g_cfg.auto_max_badges ? 1 : 0,
        g_cfg.offline_store_purchase ? 1 : 0,
        g_cfg.offline_practice_fix ? 1 : 0,
        g_cfg.max_all_include_ovr ? 1 : 0,
        g_cfg.offline_neighborhood_guard ? 1 : 0,
        g_cfg.auto_unlock_wardrobe ? 1 : 0
    );
    fclose(f);
    MoveFileExA(tmp, g_cfg_path, MOVEFILE_REPLACE_EXISTING);
}

static void LoadBridgeConfig(void) {
    char *txt = ReadTextFile(g_cfg_path, 32768);
    if (!txt) {
        SaveBridgeConfig();
        return;
    }
    int64_t v = 0;
    if (JsonGetI64(txt, "cutscene_bridge", &v)) g_cfg.cutscene_bridge = (v != 0);
    if (JsonGetI64(txt, "bypass_validate_clothes", &v)) g_cfg.bypass_validate_clothes = (v != 0);
    if (JsonGetI64(txt, "freeze_sp", &v)) g_cfg.freeze_sp = (v != 0);
    if (JsonGetI64(txt, "freeze_sp_val", &v) && v >= 0 && v <= 99999999LL) g_cfg.freeze_sp_val = (uint32_t)v;
    if (JsonGetI64(txt, "freeze_vc", &v)) g_cfg.freeze_vc = (v != 0);
    if (JsonGetI64(txt, "freeze_vc_val", &v) && v >= 0) g_cfg.freeze_vc_val = v;
    if (JsonGetI64(txt, "auto_max_badges", &v)) g_cfg.auto_max_badges = (v != 0);
    if (JsonGetI64(txt, "offline_store_purchase", &v)) g_cfg.offline_store_purchase = (v != 0);
    if (JsonGetI64(txt, "offline_practice_fix", &v)) g_cfg.offline_practice_fix = (v != 0);
    if (JsonGetI64(txt, "max_all_include_ovr", &v)) g_cfg.max_all_include_ovr = (v != 0);
    if (JsonGetI64(txt, "offline_neighborhood_guard", &v)) g_cfg.offline_neighborhood_guard = (v != 0);
    if (JsonGetI64(txt, "auto_unlock_wardrobe", &v)) g_cfg.auto_unlock_wardrobe = (v != 0);
    free(txt);
}

static void ProcessPendingCommand(void) {
    char *txt = ReadTextFile(g_cmd_path, 32768);
    if (!txt) return;

    int64_t seq = 0;
    if (!JsonGetI64(txt, "seq", &seq) || seq <= g_last_cmd_seq) {
        free(txt);
        return;
    }
    g_last_cmd_seq = seq;

    char action[64] = {0};
    if (!JsonGetStr(txt, "action", action, sizeof(action))) {
        snprintf(g_last_status, sizeof(g_last_status), "cmd seq %lld: missing action", (long long)seq);
        free(txt);
        return;
    }

    char msg[768] = {0};
    if (strcmp(action, "set_config") == 0) {
        int64_t v = 0;
        if (JsonGetI64(txt, "cutscene_bridge", &v)) g_cfg.cutscene_bridge = (v != 0);
        if (JsonGetI64(txt, "bypass_validate_clothes", &v)) {
            g_cfg.bypass_validate_clothes = (v != 0);
            ApplyValidateClothesBypass(g_cfg.bypass_validate_clothes);
        }
        if (JsonGetI64(txt, "freeze_sp", &v)) g_cfg.freeze_sp = (v != 0);
        if (JsonGetI64(txt, "freeze_sp_val", &v) && v >= 0 && v <= 99999999LL) g_cfg.freeze_sp_val = (uint32_t)v;
        if (JsonGetI64(txt, "freeze_vc", &v)) g_cfg.freeze_vc = (v != 0);
        if (JsonGetI64(txt, "freeze_vc_val", &v) && v >= 0) g_cfg.freeze_vc_val = v;
        if (JsonGetI64(txt, "auto_max_badges", &v)) g_cfg.auto_max_badges = (v != 0);
        if (JsonGetI64(txt, "offline_store_purchase", &v)) g_cfg.offline_store_purchase = (v != 0);
        if (JsonGetI64(txt, "offline_practice_fix", &v)) g_cfg.offline_practice_fix = (v != 0);
        if (JsonGetI64(txt, "max_all_include_ovr", &v)) g_cfg.max_all_include_ovr = (v != 0);
        if (JsonGetI64(txt, "offline_neighborhood_guard", &v)) g_cfg.offline_neighborhood_guard = (v != 0);
        if (JsonGetI64(txt, "auto_unlock_wardrobe", &v)) g_cfg.auto_unlock_wardrobe = (v != 0);
        SaveBridgeConfig();
        snprintf(msg, sizeof(msg), "Configuration updated");
    } else if (strcmp(action, "set_sp") == 0) {
        int64_t amt = 9999999LL;
        JsonGetI64(txt, "amount", &amt);
        if (amt < 0) amt = 0;
        if (amt > 99999999LL) amt = 99999999LL;
        g_cfg.freeze_sp_val = (uint32_t)amt;
        SetOfflineSP((uint32_t)amt, msg, sizeof(msg));
        SaveBridgeConfig();
    } else if (strcmp(action, "set_vc") == 0) {
        int64_t vc = -1, mt = -1, tokens = -1;
        JsonGetI64(txt, "vc", &vc);
        JsonGetI64(txt, "mt", &mt);
        JsonGetI64(txt, "tokens", &tokens);
        if (vc >= 0) g_cfg.freeze_vc_val = vc;
        SetOnlineCurrencies(vc, mt, tokens, msg, sizeof(msg));
        SaveBridgeConfig();
    } else if (strcmp(action, "set_badges") == 0) {
        int cats[4] = {80, 60, 60, 60};
        int64_t v = 0, extra = 59;
        if (JsonGetI64(txt, "finishing", &v)) cats[0] = (int)v;
        if (JsonGetI64(txt, "shooting", &v)) cats[1] = (int)v;
        if (JsonGetI64(txt, "playmaking", &v)) cats[2] = (int)v;
        if (JsonGetI64(txt, "defense", &v)) cats[3] = (int)v;
        if (JsonGetI64(txt, "extra_per_cat", &v)) extra = v;
        SetBadgePointsSafe(cats, (int)extra, msg, sizeof(msg));
    } else if (strcmp(action, "max_badges_auto") == 0) {
        RequestAutoMaxBadges(msg, sizeof(msg));
    } else if (strcmp(action, "max_all") == 0) {
        int64_t include_ovr = g_cfg.max_all_include_ovr ? 1 : 0;
        int64_t unlock_caps = 0;
        if (JsonGetI64(txt, "include_ovr", &include_ovr)) g_cfg.max_all_include_ovr = (include_ovr != 0);
        JsonGetI64(txt, "unlock_all_caps", &unlock_caps);

        g_cfg.cutscene_bridge = 1;
        g_cfg.bypass_validate_clothes = 1;
        g_cfg.offline_store_purchase = 1;
        g_cfg.offline_practice_fix = 1;
        g_cfg.freeze_sp_val = 9999999U;
        g_cfg.freeze_vc_val = 9999999LL;
        ApplyValidateClothesBypass(1);
        SaveBridgeConfig();

        char m1[64] = {0}, m2[64] = {0}, m3[192] = {0}, m4[192] = {0};
        SetOfflineSP(9999999U, m1, sizeof(m1));
        SetOnlineCurrencies(9999999LL, 9999999LL, 9999LL, m2, sizeof(m2));
        if (include_ovr != 0) {
            RequestMaxAttributes99(unlock_caps != 0, m4, sizeof(m4));
            RequestAutoMaxBadges(m3, sizeof(m3));
            snprintf(msg, sizeof(msg), "Max All: %s | %s | %s | %s", m1, m2, m3, m4);
        } else {
            RequestAutoMaxBadges(m3, sizeof(m3));
            snprintf(msg, sizeof(msg), "Max All: %s | %s | %s", m1, m2, m3);
        }
    } else if (strcmp(action, "set_ovr_99") == 0) {
        int64_t unlock_caps = 0;
        JsonGetI64(txt, "unlock_all_caps", &unlock_caps);
        RequestMaxAttributes99(unlock_caps != 0, msg, sizeof(msg));
    } else if (strcmp(action, "set_prelude_over") == 0) {
        int64_t val = 1;
        JsonGetI64(txt, "value", &val);
        SetPreludeOverFlag((int)val, msg, sizeof(msg));
    } else if (strcmp(action, "queue_scene") == 0) {
        char slot[32] = "story";
        int64_t scene_id = 0;
        JsonGetStr(txt, "slot", slot, sizeof(slot));
        JsonGetI64(txt, "scene_id", &scene_id);
        QueueStoryScene(slot, (uint32_t)scene_id, msg, sizeof(msg));
    } else if (strcmp(action, "add_purchased_crc") == 0) {
        int64_t cat = 0, crc = 0;
        JsonGetI64(txt, "category", &cat);
        JsonGetI64(txt, "crc", &crc);
        AddPurchasedItemCrc((uint32_t)cat, (uint32_t)crc, msg, sizeof(msg));
    } else if (strcmp(action, "tattoo_apply_pack") == 0) {
        ApplyTattooPackCommand(msg, sizeof(msg));
    } else if (strcmp(action, "tattoo_clear") == 0) {
        ClearTattoosCommand(msg, sizeof(msg));
    } else if (strcmp(action, "tattoo_inject") == 0) {
        TattooSlotSpec spec;
        memset(&spec, 0, sizeof(spec));
        int64_t zone = 0, id = 0, slot_idx = -1, style = 0;
        double x = 0.0, y = 0.0, scale = 0.25, sx = 0.0, sy = 0.0, rot = 0.0;
        JsonGetI64(txt, "zone", &zone);
        JsonGetI64(txt, "tattoo_id", &id);
        JsonGetI64(txt, "slot", &slot_idx);
        JsonGetI64(txt, "style", &style);
        JsonGetDouble(txt, "x", &x);
        JsonGetDouble(txt, "y", &y);
        if (!JsonGetDouble(txt, "scale", &scale)) scale = 0.25;
        sx = JsonGetDouble(txt, "sx", &sx) ? sx : scale;
        sy = JsonGetDouble(txt, "sy", &sy) ? sy : scale;
        JsonGetDouble(txt, "rotation", &rot);
        spec.zone = (int)zone;
        spec.id = (int)id;
        spec.x = (float)x;
        spec.y = (float)y;
        spec.sx = (float)sx;
        spec.sy = (float)sy;
        spec.rot = (float)rot;
        spec.style = ClampTattooStyle((int)style);
        InjectTattooCommand(&spec, (int)slot_idx, msg, sizeof(msg));
    } else if (strcmp(action, "tattoo_remove") == 0) {
        int64_t slot_idx = -1;
        JsonGetI64(txt, "slot", &slot_idx);
        RemoveTattooCommand((int)slot_idx, msg, sizeof(msg));
    } else if (strcmp(action, "accessories_apply") == 0) {
        ApplyAccessoriesCommand(msg, sizeof(msg));
    } else if (strcmp(action, "accessories_clear") == 0) {
        ClearAccessoriesCommand(msg, sizeof(msg));
    } else if (strcmp(action, "accessories_refresh") == 0) {
        RefreshAccessoriesCommand(msg, sizeof(msg));
    } else if (strcmp(action, "wardrobe_unlock") == 0) {
        WardrobeUnlockCommand(msg, sizeof(msg));
    } else if (strcmp(action, "wardrobe_refresh") == 0) {
        WardrobeRefreshCommand(msg, sizeof(msg));
    } else if (strcmp(action, "wardrobe_equip") == 0) {
        WardrobeEquipCommand(msg, sizeof(msg));
    } else if (strcmp(action, "wardrobe_unequip") == 0) {
        WardrobeUnequipCommand(msg, sizeof(msg));
    } else {
        snprintf(msg, sizeof(msg), "Unknown action: %s", action);
    }

    snprintf(g_last_status, sizeof(g_last_status), "%s", msg);
    BridgeLog("CMD seq=%lld action=%s -> %s", (long long)seq, action, msg);
    free(txt);
}

static void WriteStateJson(const TkWorldDiag *tk_in) {
    TkWorldDiag empty_tk;
    if (!tk_in) {
        memset(&empty_tk, 0, sizeof(empty_tk));
        tk_in = &empty_tk;
    }
    const TkWorldDiag *tk = tk_in;
    WsM7Diag m7 = g_ws_m7_diag;
    m7.sub60_cur_name[sizeof(m7.sub60_cur_name) - 1] = '\0';
    m7.first_stuck_child_name[sizeof(m7.first_stuck_child_name) - 1] = '\0';
    int practice_fix_ok = (g_hook_netmode_ok && g_hook_tkworld_activate_ok &&
                           g_hook_prelude_practice_ok && g_hook_story_practice_ok &&
                           g_hook_ws_load_ok && g_hook_season_clamp_ok);

    int mode = GetRealGameMode();
    uintptr_t cd = GetCareerDataPtr();
    uintptr_t cur_obj = GetCareerCurrencyObjPtr();

    uint32_t offline_sp = 0;
    int sp_valid = (cur_obj && SafeReadU32(cur_obj + OFF_CAREER_OFFLINE_SP, &offline_sp));

    int64_t vc = 0, mt = 0, tokens = 0;
    int vc_valid = (SafeReadI64(ADDR_GLOBAL_VC_ARRAY + 0, &vc) &&
                    SafeReadI64(ADDR_GLOBAL_VC_ARRAY + 8, &mt) &&
                    SafeReadI64(ADDR_GLOBAL_VC_ARRAY + 16, &tokens));

    uint16_t earned[4] = {0, 0, 0, 0};
    uint16_t extra[4]  = {0, 0, 0, 0};
    uint32_t prog[4]   = {0, 0, 0, 0};
    uint32_t extra_pool = 0;
    int badges_valid = 0;
    int story_valid = 0;
    uint8_t prelude_over = 0;
    uint32_t oncourt_scene = 0, pregame_scene = 0, queued_scene = 0;

    if ((mode == GAMEMODE_MYCAREER || mode == GAMEMODE_CAREEROFFLINE) && cd != 0) {
        if (IsReadablePtr(cd + OFF_CD_BADGE_EARNED, 0x60)) {
            badges_valid = 1;
            for (int i = 0; i < 4; i++) {
                int cat = BADGE_CAT_MIN + i;
                SafeReadU16(cd + OFF_CD_BADGE_EARNED + (size_t)cat * 2U, &earned[i]);
                SafeReadU16(cd + OFF_CD_BADGE_EXTRA + (size_t)cat * 2U, &extra[i]);
                SafeReadU32(cd + OFF_CD_BADGE_PROGRESS + (size_t)cat * 4U, &prog[i]);
            }
            uint32_t pool_raw = 0;
            if (SafeReadU32(ADDR_USERDATA_MYPLAYER + OFF_UD_EXTRA_BADGE_POOL, &pool_raw)) {
                extra_pool = (pool_raw & 0x1FEU) >> 1;
            }
        }
        if (IsReadablePtr(cd + OFF_CD_STORY_DATA, 0x6000)) {
            story_valid = 1;
            SafeReadU8(cd + OFF_CD_STORY_DATA + OFF_SD_PRELUDE_OVER, &prelude_over);
            SafeReadU32(cd + OFF_CD_STORY_DATA + OFF_SD_ONCOURT_SCENE, &oncourt_scene);
            SafeReadU32(cd + OFF_CD_STORY_DATA + OFF_SD_PREGAME_SCENE, &pregame_scene);
            SafeReadU32(cd + OFF_CD_STORY_DATA + OFF_SD_QUEUED_SCENE, &queued_scene);
        }
    }

    int badge_meta_valid = (badges_valid && InterlockedCompareExchange(&g_live_badge_meta_valid, 0, 0) != 0);
    int b_base[4] = {0, 0, 0, 0};
    int b_pot[4] = {0, 0, 0, 0};
    int b_max[4] = {0, 0, 0, 0};
    if (badge_meta_valid) {
        for (int i = 0; i < 4; i++) {
            b_base[i] = (int)InterlockedCompareExchange(&g_live_badge_base[i], 0, 0);
            b_pot[i] = (int)InterlockedCompareExchange(&g_live_badge_pot[i], 0, 0);
            b_max[i] = (int)InterlockedCompareExchange(&g_live_badge_max_spend[i], 0, 0);
        }
    }

    int tat_db_entries = InspectTattooDb(86, NULL, 0);
    uint64_t tat_arc = 0;
    SafeReadU64(ADDR_TATTOO_ARCHIVE_PTR, &tat_arc);

    FILE *f = fopen(g_state_tmp_path, "wb");
    if (!f) return;

    fprintf(f,
        "{\n"
        "  \"pid\": %lu,\n"
        "  \"tick_ms\": %llu,\n"
        "  \"hook_gamemode_ok\": %s,\n"
        "  \"hook_cart_ok\": %s,\n"
        "  \"hook_anim_sync_ok\": %s,\n"
        "  \"hook_badge_commit_ok\": %s,\n"
        "  \"hook_inv_reset_ok\": %s,\n"
        "  \"hook_tattoo_provider_ok\": %s,\n"
        "  \"hook_tattoo_live_ok\": %s,\n"
        "  \"hook_practice_fix_ok\": %s,\n"
        "  \"sig_validate_clothes_ok\": %s,\n"
        "  \"validate_clothes_bypassed\": %s,\n"
        "  \"looyh_dinput8_chained\": %s,\n"
        "  \"looyh_d3d11_present\": %s,\n"
        "  \"nba2k_hook_loaded\": %s,\n"
        "  \"real_mode\": %d,\n"
        "  \"pointers\": {\"career_data_valid\": %s, \"currency_obj_valid\": %s, \"vc_valid\": %s},\n"
        "  \"currency\": {\"sp_valid\": %s, \"offline_sp\": %u, \"vc_valid\": %s, \"vc\": %lld, \"mt\": %lld, \"tokens\": %lld},\n"
        "  \"badges\": {\"valid\": %s, \"sigs_ok\": %s, \"meta_valid\": %s, \"extra_pool\": %u, \"earned\": [%u,%u,%u,%u], \"potential\": [%d,%d,%d,%d], \"base_potential\": [%d,%d,%d,%d], \"max_spendable\": [%d,%d,%d,%d], \"extra\": [%u,%u,%u,%u], \"progress\": [%u,%u,%u,%u], \"commit_hook_ok\": %s, \"equipped_count\": %d, \"equipped_pts\": %d, \"commits\": %lld, \"restores\": %lld},\n"
        "  \"store\": {\n"
        "    \"purchases_ok\": %lld,\n"
        "    \"items_granted\": %lld,\n"
        "    \"last_cost_vc\": %lld,\n"
        "    \"saved_store_crcs\": %d,\n"
        "    \"saved_anim_crcs\": %d\n"
        "  },\n"
        "  \"tattoos\": {\n"
        "    \"count\": %d,\n"
        "    \"max_slots\": %d,\n"
        "    \"rts_ready\": %s,\n"
        "    \"live_hits\": %lld,\n"
        "    \"get_next_hits\": %lld,\n"
        "    \"use_live_hits\": %lld,\n"
        "    \"composited_hits\": %lld,\n"
        "    \"db_entries\": %d,\n"
        "    \"arc_ready\": %s,\n"
        "    \"diag_part\": %ld,\n"
        "    \"diag_slots\": %ld,\n"
        "    \"diag_tex_nonnull\": %ld,\n"
        "    \"diag_tex_ready\": %ld,\n"
        "    \"diag_tex0_status\": %ld,\n"
        "    \"diag_tex0_res_state\": %ld,\n"
        "    \"diag_tex0_arc_ok\": %ld,\n"
        "    \"diag_scene_ok\": %ld,\n"
        "    \"diag_static_baked_ok\": %ld,\n"
        "    \"active_preset\": \"%s\",\n"
        "    \"active_scope\": \"%s\"\n"
        "  },\n"
        "  \"story\": {\n"
        "    \"valid\": %s,\n"
        "    \"prelude_over\": %u,\n"
        "    \"oncourt_scene\": %u,\n"
        "    \"pregame_scene\": %u,\n"
        "    \"queued_scene\": %u,\n"
        "    \"hits_dir_story\": %lld,\n"
        "    \"hits_story_env\": %lld,\n"
        "    \"hits_director2\": %lld,\n"
        "    \"hits_timeline\": %lld,\n"
        "    \"last_cutscene_ra\": \"0x%llx\"\n"
        "  },\n",
        (unsigned long)GetCurrentProcessId(),
        (unsigned long long)GetTickCount64(),
        g_hook_gamemode_ok ? "true" : "false",
        g_hook_cart_ok ? "true" : "false",
        g_hook_anim_sync_ok ? "true" : "false",
        g_hook_badge_commit_ok ? "true" : "false",
        g_hook_inv_reset_ok ? "true" : "false",
        g_hook_tattoo_provider_ok ? "true" : "false",
        g_hook_tattoo_live_ok ? "true" : "false",
        practice_fix_ok ? "true" : "false",
        g_sig_validate_clothes_ok ? "true" : "false",
        g_validate_clothes_bypassed ? "true" : "false",
        g_looyh_dinput8_chained ? "true" : "false",
        g_looyh_d3d11_present ? "true" : "false",
        g_nba2k_hook_loaded ? "true" : "false",
        mode,
        cd ? "true" : "false",
        cur_obj ? "true" : "false",
        vc_valid ? "true" : "false",
        sp_valid ? "true" : "false", (unsigned)offline_sp,
        vc_valid ? "true" : "false", (long long)vc, (long long)mt, (long long)tokens,
        badges_valid ? "true" : "false",
        g_badge_sigs_ok ? "true" : "false",
        badge_meta_valid ? "true" : "false",
        (unsigned)extra_pool,
        (unsigned)earned[0], (unsigned)earned[1], (unsigned)earned[2], (unsigned)earned[3],
        b_pot[0], b_pot[1], b_pot[2], b_pot[3],
        b_base[0], b_base[1], b_base[2], b_base[3],
        b_max[0], b_max[1], b_max[2], b_max[3],
        (unsigned)extra[0],  (unsigned)extra[1],  (unsigned)extra[2],  (unsigned)extra[3],
        (unsigned)prog[0],   (unsigned)prog[1],   (unsigned)prog[2],   (unsigned)prog[3],
        g_hook_badge_commit_ok ? "true" : "false",
        (int)InterlockedCompareExchange(&g_live_badges_equipped, 0, 0),
        (int)InterlockedCompareExchange(&g_live_badges_pts, 0, 0),
        (long long)g_offline_badge_commits,
        (long long)g_offline_badge_restores,
        (long long)g_offline_purchases_ok,
        (long long)g_offline_items_granted,
        (long long)g_last_purchase_vc,
        g_saved_store_crc_count,
        g_saved_anim_crc_count,
        (int)InterlockedCompareExchange(&g_live_tattoo_count, 0, 0),
        TATTOO_MAX_SLOTS,
        g_tattoo_rts_ready ? "true" : "false",
        (long long)g_tattoo_live_hits,
        (long long)g_tattoo_get_next_hits,
        (long long)g_tattoo_use_live_hits,
        (long long)g_tattoo_composited_hits,
        tat_db_entries,
        tat_arc ? "true" : "false",
        (long)g_tattoo_diag_part,
        (long)g_tattoo_diag_slots,
        (long)g_tattoo_diag_tex_nonnull,
        (long)g_tattoo_diag_tex_ready,
        (long)g_tattoo_diag_tex0_status,
        (long)g_tattoo_diag_tex0_res_state,
        (long)g_tattoo_diag_tex0_arc_ok,
        (long)g_tattoo_diag_scene_ok,
        (long)g_tattoo_diag_static_baked_ok,
        g_active_preset,
        g_active_scope,
        story_valid ? "true" : "false",
        (unsigned)prelude_over,
        (unsigned)oncourt_scene,
        (unsigned)pregame_scene,
        (unsigned)queued_scene,
        (long long)g_hits_dir_story,
        (long long)g_hits_story_env,
        (long long)g_hits_director2,
        (long long)g_hits_timeline,
        (unsigned long long)g_last_cutscene_ra
    );

    fprintf(f,
        "  \"tkworld\": {\n"
        "    \"hook_netmode_ok\": %s,\n"
        "    \"hook_activate_ok\": %s,\n"
        "    \"hook_deactivate_ok\": %s,\n"
        "    \"sig_deferred_switch_ok\": %s,\n"
        "    \"hook_prelude_ok\": %s,\n"
        "    \"hook_story_ok\": %s,\n"
        "    \"hook_ws_load_ok\": %s,\n"
        "    \"hook_season_clamp_ok\": %s,\n"
        "    \"netmode_forced_offline\": %lld,\n"
        "    \"practice_routes_fixed\": %lld,\n"
        "    \"neighborhood_blocks\": %lld,\n"
        "    \"story_event_heals\": %lld,\n"
        "    \"season_last_orig\": %d,\n"
        "    \"season_clamped_count\": %lld,\n"
        "    \"tk_state\": %d,\n"
        "    \"load_pct\": %d,\n"
        "    \"arena_id\": %d,\n"
        "    \"desired_loc\": %d,\n"
        "    \"has_desired\": %d,\n"
        "    \"activated\": %d,\n"
        "    \"online_err\": %d,\n"
        "    \"online_profile_state\": %d,\n"
        "    \"world_arena_id\": %d,\n"
        "    \"world_m_state\": %d,\n"
        "    \"mgr_sync_418\": %d,\n"
        "    \"sub38_ready_1e0\": %d,\n"
        "    \"sub38_load_1e8\": %d,\n"
        "    \"sub38_start_crc\": \"0x%08x\",\n"
        "    \"child_count\": %d,\n"
        "    \"tpf_found\": %s,\n"
        "    \"tpf_state_298\": %d,\n"
        "    \"tpf_enter_310\": %d,\n"
        "    \"tpf_type_488\": %d,\n"
        "    \"gate3_ptr_nonzero\": %s,\n"
        "    \"gate3_state\": %d,\n"
        "    \"gate4_val\": %d,\n"
        "    \"career_event\": \"0x%x\",\n"
        "    \"practice_avail\": %d,\n"
        "    \"practice_type\": %u,\n"
        "    \"in_college\": %d,\n"
        "    \"in_gleague\": %d,\n"
        "    \"drafted\": %d,\n"
        "    \"prelude_over\": %d,\n"
        "    \"story_next_state\": \"0x%x\",\n"
        "    \"college_practice_flag\": %d,\n",
        g_hook_netmode_ok ? "true" : "false",
        g_hook_tkworld_activate_ok ? "true" : "false",
        g_hook_tkworld_deactivate_ok ? "true" : "false",
        g_sig_deferred_switch_ok ? "true" : "false",
        g_hook_prelude_practice_ok ? "true" : "false",
        g_hook_story_practice_ok ? "true" : "false",
        g_hook_ws_load_ok ? "true" : "false",
        g_hook_season_clamp_ok ? "true" : "false",
        (long long)g_tkworld_netmode_forced_offline,
        (long long)g_practice_routes_fixed,
        (long long)g_neighborhood_blocks,
        (long long)g_story_event_heals,
        (int)InterlockedCompareExchange(&g_season_last_orig, 0, 0),
        (long long)g_season_clamped_count,
        (int)tk->tk_state,
        tk->load_pct,
        (int)tk->arena_id,
        (int)tk->desired_loc,
        (int)tk->has_desired,
        (int)tk->activated,
        (int)tk->online_err,
        (int)tk->online_profile_state,
        (int)tk->world_arena_id,
        (int)tk->world_m_state,
        (int)tk->mgr_sync_418,
        (int)tk->sub38_ready_1e0,
        (int)tk->sub38_load_1e8,
        (unsigned)tk->sub38_start_crc,
        (int)tk->child_count,
        tk->tpf_found ? "true" : "false",
        (int)tk->tpf_state_298,
        (int)tk->tpf_enter_310,
        (int)tk->tpf_type_488,
        tk->gate3_ptr_nonzero ? "true" : "false",
        (int)tk->gate3_state,
        (int)tk->gate4_val,
        (unsigned)tk->career_event,
        tk->practice_avail,
        (unsigned)tk->practice_type,
        tk->in_college,
        tk->in_gleague,
        tk->drafted,
        tk->prelude_over,
        (unsigned)tk->story_next_state,
        tk->college_practice_flag
    );

    int prog_valid = 0;
    int prog_ovr = 0;
    int prog_at_cap = 0;
    int prog_total = 0;
    int prog_left = 0;
    double prog_eg = 0.0;
    if ((mode == GAMEMODE_MYCAREER || mode == GAMEMODE_CAREEROFFLINE) && cd != 0 &&
        InterlockedCompareExchange(&g_live_ovr_valid, 0, 0) != 0) {
        prog_valid = 1;
        prog_ovr = (int)InterlockedCompareExchange(&g_live_ovr, 0, 0);
        prog_at_cap = (int)InterlockedCompareExchange(&g_live_attrs_at_cap, 0, 0);
        prog_total = (int)InterlockedCompareExchange(&g_live_attrs_total, 0, 0);
        prog_left = (int)InterlockedCompareExchange(&g_live_upgrades_left, 0, 0);
        prog_eg = (double)InterlockedCompareExchange(&g_live_endgame_x10, 0, 0) / 10.0;
    }

    fprintf(f,
        "    \"m7_probe\": {\n"
        "      \"valid\": %s,\n"
        "      \"last_ret\": %d,\n"
        "      \"sub60_ret\": %d,\n"
        "      \"sub60_state\": %d,\n"
        "      \"sub60_done\": %d,\n"
        "      \"sub60_total\": %d,\n"
        "      \"sub60_failed\": %d,\n"
        "      \"sub60_cur_status\": %d,\n"
        "      \"sub60_cur_file_crc\": \"0x%08x\",\n"
        "      \"sub60_cur_name\": \"%s\",\n"
        "      \"myplayer_active\": %d,\n"
        "      \"pm_ok\": %d,\n"
        "      \"lp_ok\": %d,\n"
        "      \"pc_ok\": %d,\n"
        "      \"ci_ok\": %d,\n"
        "      \"ci_loading\": %d,\n"
        "      \"ci_state_crc\": \"0x%08x\",\n"
        "      \"lp_dirty\": %d,\n"
        "      \"lp_ready_fn\": %d,\n"
        "      \"sub38_ret\": %d,\n"
        "      \"s258_started\": %d,\n"
        "      \"s258_status\": %d,\n"
        "      \"s258_done\": %d,\n"
        "      \"s258_total\": %d,\n"
        "      \"s258_failed\": %d,\n"
        "      \"s1c0_started\": %d,\n"
        "      \"s1c0_status\": %d,\n"
        "      \"s1c0_done\": %d,\n"
        "      \"s1c0_total\": %d,\n"
        "      \"s1c0_failed\": %d,\n"
        "      \"stuck_child_count\": %d,\n"
        "      \"first_stuck_child_crc\": \"0x%08x\",\n"
        "      \"first_stuck_child_name\": \"%s\"\n"
        "    }\n"
        "  },\n"
        "  \"progression\": {\n"
        "    \"sigs_ok\": %s,\n"
        "    \"valid\": %s,\n"
        "    \"ovr\": %d,\n"
        "    \"attrs_at_cap\": %d,\n"
        "    \"attrs_total\": %d,\n"
        "    \"upgrades_left\": %d,\n"
        "    \"endgame_progress\": %.1f\n"
        "  },\n"
        "  \"accessories\": {\n"
        "    \"sigs_ok\": %s,\n"
        "    \"live_valid\": %s,\n"
        "    \"pd_count\": %d,\n"
        "    \"saved_count\": %d,\n"
        "    \"auto_apply\": %s,\n"
        "    \"active_preset\": \"%s\"\n"
        "  },\n"
        "  \"wardrobe\": {\n"
        "    \"sigs_ok\": %s,\n"
        "    \"unlocked\": %s,\n"
        "    \"wearable_total\": %d,\n"
        "    \"unlocked_count\": %d,\n"
        "    \"user_inv_count\": %d,\n"
        "    \"catalog_ready\": %s,\n"
        "    \"last_msg\": \"%s\"\n"
        "  },\n"
        "  \"config\": {\n"
        "    \"cutscene_bridge\": %d,\n"
        "    \"bypass_validate_clothes\": %d,\n"
        "    \"freeze_sp\": %d,\n"
        "    \"freeze_sp_val\": %u,\n"
        "    \"freeze_vc\": %d,\n"
        "    \"freeze_vc_val\": %lld,\n"
        "    \"auto_max_badges\": %d,\n"
        "    \"offline_store_purchase\": %d,\n"
        "    \"offline_practice_fix\": %d,\n"
        "    \"max_all_include_ovr\": %d,\n"
        "    \"offline_neighborhood_guard\": %d,\n"
        "    \"auto_unlock_wardrobe\": %d\n"
        "  },\n"
        "  \"last_cmd_seq\": %lld,\n"
        "  \"last_status\": \"%s\"\n"
        "}\n",
        m7.valid ? "true" : "false",
        m7.last_ret,
        m7.sub60_ret,
        (int)m7.sub60_state,
        (int)m7.sub60_done,
        (int)m7.sub60_total,
        (int)m7.sub60_failed,
        (int)m7.sub60_cur_status,
        (unsigned)m7.sub60_cur_file_crc,
        m7.sub60_cur_name,
        (int)m7.myplayer_active,
        m7.pm_ok,
        m7.lp_ok,
        m7.pc_ok,
        m7.ci_ok,
        m7.ci_loading,
        (unsigned)m7.ci_state_crc,
        m7.lp_dirty,
        m7.lp_ready_fn,
        m7.sub38_ret,
        (int)m7.s258_started,
        (int)m7.s258_status,
        (int)m7.s258_done,
        (int)m7.s258_total,
        (int)m7.s258_failed,
        (int)m7.s1c0_started,
        (int)m7.s1c0_status,
        (int)m7.s1c0_done,
        (int)m7.s1c0_total,
        (int)m7.s1c0_failed,
        m7.stuck_child_count,
        (unsigned)m7.first_stuck_child_crc,
        m7.first_stuck_child_name,
        g_prog_sigs_ok ? "true" : "false",
        prog_valid ? "true" : "false",
        prog_ovr,
        prog_at_cap,
        prog_total,
        prog_left,
        prog_eg,
        g_acc_sigs_ok ? "true" : "false",
        (InterlockedCompareExchange(&g_live_acc_valid, 0, 0) != 0) ? "true" : "false",
        (int)InterlockedCompareExchange(&g_live_acc_pd_count, 0, 0),
        g_saved_acc_count,
        g_saved_acc_auto_apply ? "true" : "false",
        g_saved_acc_preset,
        g_wardrobe_sigs_ok ? "true" : "false",
        (InterlockedCompareExchange(&g_wardrobe_unlocked_once, 0, 0) != 0) ? "true" : "false",
        (int)InterlockedCompareExchange(&g_wardrobe_wearable_total, 0, 0),
        (int)InterlockedCompareExchange(&g_wardrobe_unlocked_count, 0, 0),
        (int)InterlockedCompareExchange(&g_wardrobe_user_inv_count, 0, 0),
        (InterlockedCompareExchange(&g_wardrobe_catalog_written, 0, 0) != 0) ? "true" : "false",
        g_wardrobe_result_msg,
        g_cfg.cutscene_bridge ? 1 : 0,
        g_cfg.bypass_validate_clothes ? 1 : 0,
        g_cfg.freeze_sp ? 1 : 0,
        (unsigned)g_cfg.freeze_sp_val,
        g_cfg.freeze_vc ? 1 : 0,
        (long long)g_cfg.freeze_vc_val,
        g_cfg.auto_max_badges ? 1 : 0,
        g_cfg.offline_store_purchase ? 1 : 0,
        g_cfg.offline_practice_fix ? 1 : 0,
        g_cfg.max_all_include_ovr ? 1 : 0,
        g_cfg.offline_neighborhood_guard ? 1 : 0,
        g_cfg.auto_unlock_wardrobe ? 1 : 0,
        (long long)g_last_cmd_seq,
        g_last_status
    );
    fclose(f);
    MoveFileExA(g_state_tmp_path, g_state_path, MOVEFILE_REPLACE_EXISTING);
}

static void InitPaths(void) {
    char dll_path[MAX_PATH * 2] = {0};
    GetModuleFileNameA(g_hModule, dll_path, (DWORD)sizeof(dll_path) - 1);
    snprintf(g_game_dir, sizeof(g_game_dir), "%s", dll_path);
    char *slash = strrchr(g_game_dir, '\\');
    if (slash) *slash = '\0';

    snprintf(g_bridge_dir, sizeof(g_bridge_dir), "%.400s\\nba2k22_bridge", g_game_dir);
    CreateDirectoryA(g_bridge_dir, NULL);

    snprintf(g_log_path, sizeof(g_log_path), "%.450s\\bridge.log", g_bridge_dir);
    snprintf(g_cfg_path, sizeof(g_cfg_path), "%.450s\\bridge_config.json", g_bridge_dir);
    snprintf(g_cmd_path, sizeof(g_cmd_path), "%.450s\\cmd.json", g_bridge_dir);
    snprintf(g_state_path, sizeof(g_state_path), "%.450s\\state.json", g_bridge_dir);
    snprintf(g_state_tmp_path, sizeof(g_state_tmp_path), "%.450s\\state.json.tmp", g_bridge_dir);
    snprintf(g_inv_path, sizeof(g_inv_path), "%.450s\\offline_inventory.txt", g_bridge_dir);
    snprintf(g_anim_inv_path, sizeof(g_anim_inv_path), "%.450s\\offline_animations.txt", g_bridge_dir);
    snprintf(g_badge_persist_path, sizeof(g_badge_persist_path), "%.450s\\offline_badges.txt", g_bridge_dir);
    snprintf(g_tattoo_persist_path, sizeof(g_tattoo_persist_path), "%.450s\\offline_tattoos.txt", g_bridge_dir);
    snprintf(g_tattoo_pack_cmd_path, sizeof(g_tattoo_pack_cmd_path), "%.450s\\tattoo_pack_cmd.txt", g_bridge_dir);
    snprintf(g_tattoo_slots_path, sizeof(g_tattoo_slots_path), "%.450s\\tattoos_slots.json", g_bridge_dir);
    snprintf(g_tattoo_slots_tmp_path, sizeof(g_tattoo_slots_tmp_path), "%.450s\\tattoos_slots.json.tmp", g_bridge_dir);
    snprintf(g_acc_persist_path, sizeof(g_acc_persist_path), "%.450s\\offline_accessories.txt", g_bridge_dir);
    snprintf(g_acc_cmd_path, sizeof(g_acc_cmd_path), "%.450s\\accessories_cmd.txt", g_bridge_dir);
    snprintf(g_acc_state_path, sizeof(g_acc_state_path), "%.450s\\accessories_state.json", g_bridge_dir);
    snprintf(g_acc_state_tmp_path, sizeof(g_acc_state_tmp_path), "%.450s\\accessories_state.json.tmp", g_bridge_dir);
    snprintf(g_wardrobe_catalog_path, sizeof(g_wardrobe_catalog_path), "%.450s\\wardrobe_catalog.json", g_bridge_dir);
    snprintf(g_wardrobe_catalog_tmp_path, sizeof(g_wardrobe_catalog_tmp_path), "%.450s\\wardrobe_catalog.json.tmp", g_bridge_dir);
    snprintf(g_wardrobe_state_path, sizeof(g_wardrobe_state_path), "%.450s\\wardrobe_state.json", g_bridge_dir);
    snprintf(g_wardrobe_state_tmp_path, sizeof(g_wardrobe_state_tmp_path), "%.450s\\wardrobe_state.json.tmp", g_bridge_dir);
    snprintf(g_wardrobe_cmd_path, sizeof(g_wardrobe_cmd_path), "%.450s\\wardrobe_cmd.txt", g_bridge_dir);
}

static DWORD WINAPI BridgeWorkerThread(LPVOID param) {
    (void)param;
    InitializeCriticalSection(&g_inv_cs);
    g_inv_cs_init = 1;
    InitializeCriticalSection(&g_tat_cs);
    g_tat_cs_init = 1;
    InitializeCriticalSection(&g_acc_cs);
    g_acc_cs_init = 1;
    InitializeCriticalSection(&g_badge_cs);
    g_badge_cs_init = 1;
    InitPaths();
    /* Start a clean session log */
    FILE *lf = fopen(g_log_path, "w");
    if (lf) fclose(lf);
    CacheSelfImageBounds(g_hModule);
    g_veh_handle = AddVectoredExceptionHandler(1, BridgeCrashDiagVEH);

    uintptr_t image_base = (uintptr_t)GetModuleHandleA(NULL);
    BridgeLog("NBA 2K22 Offline Bridge starting (PID=%lu, ImageBase=0x%llx, GameDir=%s)",
              (unsigned long)GetCurrentProcessId(), (unsigned long long)image_base, g_game_dir);

    if (image_base != EXPECTED_IMAGE_BASE) {
        snprintf(g_last_status, sizeof(g_last_status), "ImageBase mismatch (got 0x%llx, expected 0x%llx)",
                 (unsigned long long)image_base, (unsigned long long)EXPECTED_IMAGE_BASE);
        BridgeLog("ERROR: %s", g_last_status);
        WriteStateJson(NULL);
        return 1;
    }

    LoadBridgeConfig();
    LoadOfflineInventory();
    LoadOfflineAnimations();
    LoadOfflineBadges();

    /* Detect Looyh Hook alongside us (either d3d11.dll or chained looyh_dinput8.dll) */
    char check_path[MAX_PATH * 2];
    snprintf(check_path, sizeof(check_path), "%.450s\\d3d11.dll", g_game_dir);
    if (GetFileAttributesA(check_path) != INVALID_FILE_ATTRIBUTES) {
        g_looyh_d3d11_present = 1;
        BridgeLog("Detected local d3d11.dll (Looyh Hook proxy)");
    }
    snprintf(check_path, sizeof(check_path), "%.450s\\looyh_dinput8.dll", g_game_dir);
    if (GetFileAttributesA(check_path) != INVALID_FILE_ATTRIBUTES) {
        if (LoadLibraryA(check_path)) {
            g_looyh_dinput8_chained = 1;
            BridgeLog("OK: Chained looyh_dinput8.dll");
        } else {
            BridgeLog("WARN: Found looyh_dinput8.dll but LoadLibraryA failed (%lu)", GetLastError());
        }
        Sleep(300);
    }

    HMODULE hHook = GetModuleHandleA("NBA2K_Hook.dll");
    if (!hHook) {
        snprintf(check_path, sizeof(check_path), "%.450s\\NBA2K_Hook.dll", g_game_dir);
        if (GetFileAttributesA(check_path) != INVALID_FILE_ATTRIBUTES) {
            BridgeLog("INFO: NBA2K_Hook.dll not yet loaded by loader stub, loading directly...");
            hHook = LoadLibraryA(check_path);
            if (!hHook) {
                BridgeLog("WARN: Direct LoadLibraryA(NBA2K_Hook.dll) failed (%lu)", GetLastError());
            }
        }
    }
    if (hHook) {
        g_nba2k_hook_loaded = 1;
        BridgeLog("OK: NBA2K_Hook.dll loaded at %p", (void*)hHook);
    }

    Sleep(200);

    g_hook_gamemode_ok = InstallGameModeHook();
    g_sig_validate_clothes_ok = VerifyValidateClothes();
    if (g_sig_validate_clothes_ok && g_cfg.bypass_validate_clothes) {
        ApplyValidateClothesBypass(1);
    }
    g_hook_cart_ok = InstallCartPurchaseHook();
    g_hook_anim_sync_ok = InstallAnimSyncHook();
    g_hook_inv_reset_ok = InstallInvResetHook();
    g_prog_sigs_ok = VerifyProgressionSignatures();
    g_badge_sigs_ok = VerifyBadgeSignatures();
    g_sig_mark_ud_dirty_ok = VerifySignature("MarkUserDataDirty", ADDR_MARK_USERDATA_DIRTY,
                                             SIG_MARK_USERDATA_DIRTY, SIG_MARK_USERDATA_DIRTY_LEN);
    g_hook_badge_commit_ok = InstallBadgeCommitHook();
    g_acc_sigs_ok = VerifyAccessoriesSignatures();
    g_wardrobe_sigs_ok = VerifyWardrobeSignatures();
    g_sig_deferred_switch_ok = VerifySignature("DeferredClearStackSwitchTo",
                                               ADDR_DEFERRED_CLEAR_STACK_SWITCH,
                                               SIG_DEFERRED_CLEAR_STACK_SWITCH,
                                               SIG_DEFERRED_CLEAR_STACK_SWITCH_LEN);
    InstallTattooHooks();
    LoadOfflineTattoos();
    LoadOfflineAccessories();
    g_hook_netmode_ok = InstallGetArenaNetModeHook();
    g_hook_tkworld_activate_ok = InstallTkWorldActivateHook();
    g_hook_tkworld_deactivate_ok = InstallTkWorldDeactivateHook();
    g_hook_prelude_practice_ok = InstallPreludePracticeHook();
    g_hook_story_practice_ok = InstallStoryPracticeVtableHook();
    g_hook_ws_load_ok = InstallWsIsLoadFinishedHook();
    g_hook_season_clamp_ok = InstallGetContentSeasonHook();

    int all_practice_ok = (g_hook_netmode_ok && g_hook_tkworld_activate_ok &&
                           g_hook_prelude_practice_ok && g_hook_story_practice_ok &&
                           g_hook_ws_load_ok && g_hook_season_clamp_ok);
    if (g_hook_gamemode_ok && g_hook_cart_ok && g_hook_anim_sync_ok && g_hook_inv_reset_ok &&
        g_hook_badge_commit_ok && g_hook_tattoo_provider_ok && g_hook_tattoo_live_ok && all_practice_ok) {
        snprintf(g_last_status, sizeof(g_last_status),
                 "Bridge active (Cutscene + Cart + Anim/Inv + BadgeCommit + Live Tattoo + Practice96 OK)");
    } else if (g_hook_gamemode_ok && g_hook_cart_ok) {
        snprintf(g_last_status, sizeof(g_last_status),
                 "Bridge active (Cutscene + Cart OK; Anim=%d InvReset=%d Badge=%d Tat=%d/%d Practice96=%d/%d/%d/%d/%d/%d)",
                 g_hook_anim_sync_ok, g_hook_inv_reset_ok, g_hook_badge_commit_ok,
                 g_hook_tattoo_provider_ok, g_hook_tattoo_live_ok,
                 g_hook_netmode_ok, g_hook_tkworld_activate_ok,
                 g_hook_prelude_practice_ok, g_hook_story_practice_ok,
                 g_hook_ws_load_ok, g_hook_season_clamp_ok);
    } else if (g_hook_gamemode_ok) {
        snprintf(g_last_status, sizeof(g_last_status), "Bridge active (Cutscene Hook OK, Cart Hook failed)");
    } else {
        snprintf(g_last_status, sizeof(g_last_status), "Bridge running, hook verification failed");
    }

    /* Fast-forward cmd seq if cmd.json already existed from before launch?
     * Keep seq=0 so explicit commands from Web Studio can execute, unless file is stale;
     * actually let Web Studio track seq cleanly on its side. */
    while (!InterlockedCompareExchange(&g_stop_requested, 0, 0)) {
        ProcessPendingCommand();
        if (g_hook_tattoo_provider_ok) {
            MaintainMyPlayerTattooLinks();
        }

        if (g_cfg.offline_store_purchase &&
            g_saved_store_crc_count > 0 &&
            InterlockedCompareExchange(&g_saved_inv_bits_applied, 0, 0) == 0) {
            ApplySavedInventoryOwnedBitsSafe();
        }

        int mode = GetRealGameMode();
        if (mode == 0) {
            InterlockedExchange(&g_wardrobe_unlocked_once, 0);
            InterlockedExchange(&g_wardrobe_state_written_once, 0);
            InterlockedExchange(&g_saved_badges_applied_once, 0L);
            InterlockedExchange(&g_live_badges_equipped, 0L);
            InterlockedExchange(&g_live_badges_pts, 0L);
        } else if (g_wardrobe_sigs_ok &&
                   (mode == GAMEMODE_MYCAREER || mode == GAMEMODE_CAREEROFFLINE)) {
            if (InterlockedCompareExchange(&g_wardrobe_catalog_force_export, 0, 0) != 0 ||
                (g_cfg.auto_unlock_wardrobe &&
                 InterlockedCompareExchange(&g_wardrobe_catalog_written, 0, 0) == 0)) {
                ExportWardrobeCatalogWorkerThread();
            }
        }
        if (g_cfg.freeze_sp && (mode == GAMEMODE_MYCAREER || mode == GAMEMODE_CAREEROFFLINE)) {
            char dummy[128];
            SetOfflineSP(g_cfg.freeze_sp_val, dummy, sizeof(dummy));
        }
        if (g_cfg.freeze_vc && mode > 0) {
            SafeWriteI64(ADDR_GLOBAL_VC_ARRAY + 0, g_cfg.freeze_vc_val);
        }
        if (g_cfg.auto_max_badges && !g_badge_sigs_ok &&
            (mode == GAMEMODE_MYCAREER || mode == GAMEMODE_CAREEROFFLINE)) {
            int max_cats[4] = {80, 60, 60, 60};
            char dummy[128];
            SetBadgePointsSafe(max_cats, 59, dummy, sizeof(dummy));
        }

        TkWorldDiag tk_diag;
        PollTkWorldDiagnostics(&tk_diag);
        if (InterlockedExchange(&g_acc_state_dirty, 0) != 0) {
            WriteAccessoriesStateJson();
        }
        WriteStateJson(&tk_diag);
        Sleep(200);
    }

    BridgeLog("Bridge worker stopping cleanly");
    return 0;
}

void Bridge_Start(HMODULE hModule) {
    g_hModule = hModule;
    g_worker_thread = CreateThread(NULL, 0, BridgeWorkerThread, NULL, 0, NULL);
    if (g_worker_thread) {
        CloseHandle(g_worker_thread);
        g_worker_thread = NULL;
    }
}

void Bridge_Stop(void) {
    InterlockedExchange(&g_stop_requested, 1);
    if (g_veh_handle != NULL) {
        RemoveVectoredExceptionHandler(g_veh_handle);
        g_veh_handle = NULL;
    }
}
