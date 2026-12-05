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

static int g_hook_gamemode_ok = 0;
static int g_sig_validate_clothes_ok = 0;
static int g_validate_clothes_bypassed = 0;
static int g_looyh_dinput8_chained = 0;
static int g_looyh_d3d11_present = 0;
static int g_nba2k_hook_loaded = 0;

static int64_t g_last_cmd_seq = 0;
static char g_last_status[256] = "Initializing bridge...";

static BridgeConfig g_cfg = {
    .cutscene_bridge = 1,
    .bypass_validate_clothes = 1,
    .freeze_sp = 0,
    .freeze_sp_val = 9999999U,
    .freeze_vc = 0,
    .freeze_vc_val = 9999999LL,
    .auto_max_badges = 0
};

/* Lock-free counters updated in Hook_GameMode_GetMode */
static volatile LONG64 g_hits_dir_story = 0;
static volatile LONG64 g_hits_story_env = 0;
static volatile LONG64 g_hits_director2 = 0;
static volatile LONG64 g_hits_timeline  = 0;
static volatile uintptr_t g_last_cutscene_ra = 0;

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

/* Hook_GameMode_GetMode:
 * Intercepts 0x140ede630. Reads real mode from [0x14632b470]+4.
 * If real mode == CAREEROFFLINE (4) and cutscene_bridge is enabled,
 * returns MYCAREER (3) strictly when called from the verified cutscene subsystems.
 */
__attribute__((noinline))
static int Hook_GameMode_GetMode(void) {
    uint64_t mgr = *(const volatile uint64_t*)ADDR_PTR_GAMEMODE_MGR;
    int mode = mgr ? *(const volatile int*)(uintptr_t)(mgr + OFF_GAMEMODE_CURRENT) : 0;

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

static int SetOfflineSP(uint32_t amount, char *msg, size_t msg_sz) {
    uintptr_t obj = GetCareerCurrencyObjPtr();
    if (!obj) {
        snprintf(msg, msg_sz, "Pointer currency offline belum siap");
        return 0;
    }
    if (amount > 99999999U) amount = 99999999U;
    if (!SafeWriteU32(obj + OFF_CAREER_OFFLINE_SP, amount)) {
        snprintf(msg, msg_sz, "Alamat Offline SP tidak dapat ditulis");
        return 0;
    }
    snprintf(msg, msg_sz, "Offline SP diatur ke %u", amount);
    return 1;
}

static int SetOnlineCurrencies(int64_t vc, int64_t mt, int64_t tokens, char *msg, size_t msg_sz) {
    int updated = 0;
    if (vc >= 0 && SafeWriteI64(ADDR_GLOBAL_VC_ARRAY + 0, vc)) updated++;
    if (mt >= 0 && SafeWriteI64(ADDR_GLOBAL_VC_ARRAY + 8, mt)) updated++;
    if (tokens >= 0 && SafeWriteI64(ADDR_GLOBAL_VC_ARRAY + 16, tokens)) updated++;
    if (updated == 0) {
        snprintf(msg, msg_sz, "Array VC global belum dapat ditulis");
        return 0;
    }
    snprintf(msg, msg_sz, "Currency global diperbarui (VC/MT/Tokens)");
    return 1;
}

static int SetBadgePointsSafe(const int cat_pts[4], int extra_per_cat, char *msg, size_t msg_sz) {
    int mode = GetRealGameMode();
    if (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) {
        snprintf(msg, msg_sz, "Masuk ke save MyCAREER dulu untuk mengubah Badge Points");
        return 0;
    }
    uintptr_t cd = GetCareerDataPtr();
    if (!cd || !IsWritablePtr(cd + OFF_CD_BADGE_EARNED, 0x60)) {
        snprintf(msg, msg_sz, "CAREERMODE_DATA belum aktif");
        return 0;
    }
    uintptr_t pool_addr = ADDR_USERDATA_MYPLAYER + OFF_UD_EXTRA_BADGE_POOL;
    uint32_t pool_raw = 0;
    if (!SafeReadU32(pool_addr, &pool_raw) || !IsWritablePtr(pool_addr, sizeof(uint32_t))) {
        snprintf(msg, msg_sz, "USERDATA_MYPLAYER extra badge pool belum siap");
        return 0;
    }

    if (extra_per_cat < 0) extra_per_cat = 0;
    if (extra_per_cat > 60) extra_per_cat = 60;

    /* Keep sum(extra[0..8]) <= 255 (fits 8-bit pool bits 1..8) */
    uint32_t existing_other_extra = 0;
    for (int i = 4; i < 9; i++) {
        uint16_t v = 0;
        SafeReadU16(cd + OFF_CD_BADGE_EXTRA + (size_t)i * 2U, &v);
        existing_other_extra += v;
    }

    uint32_t pool_target = 240U;
    if (existing_other_extra + (uint32_t)extra_per_cat * 4U > pool_target) {
        pool_target = existing_other_extra + (uint32_t)extra_per_cat * 4U;
        if (pool_target > 250U) {
            extra_per_cat = (int)((250U - (existing_other_extra < 250U ? existing_other_extra : 250U)) / 4U);
            pool_target = existing_other_extra + (uint32_t)extra_per_cat * 4U;
        }
    }

    /* Update 8-bit extra pool in USERDATA_MYPLAYER + 0x2822c (bits 1..8) */
    uint32_t new_pool_raw = (pool_raw & ~0x1FEU) | ((pool_target & 0xFFU) << 1);
    SafeWriteU32(pool_addr, new_pool_raw);

    for (int i = 0; i < 4; i++) {
        int desired = cat_pts[i];
        if (desired < extra_per_cat) desired = extra_per_cat;
        if (desired > 200) desired = 200;
        SafeWriteU16(cd + OFF_CD_BADGE_EXTRA + (size_t)i * 2U, (uint16_t)extra_per_cat);
        SafeWriteU16(cd + OFF_CD_BADGE_EARNED + (size_t)i * 2U, (uint16_t)desired);
    }

    snprintf(msg, msg_sz, "Badge points diatur [%d,%d,%d,%d] (extra=%d, pool=%u)",
             cat_pts[0], cat_pts[1], cat_pts[2], cat_pts[3], extra_per_cat, pool_target);
    return 1;
}

static int SetPreludeOverFlag(int val, char *msg, size_t msg_sz) {
    int mode = GetRealGameMode();
    if (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) {
        snprintf(msg, msg_sz, "Masuk ke save MyCAREER dulu untuk mengubah IsPreludeOver");
        return 0;
    }
    uintptr_t cd = GetCareerDataPtr();
    if (!cd) {
        snprintf(msg, msg_sz, "CAREERMODE_DATA belum aktif");
        return 0;
    }
    uint8_t b = val ? 1 : 0;
    if (!SafeWriteU8(cd + OFF_CD_STORY_DATA + OFF_SD_PRELUDE_OVER, b)) {
        snprintf(msg, msg_sz, "StoryData+0xc3 tidak dapat ditulis");
        return 0;
    }
    snprintf(msg, msg_sz, "IsPreludeOver diatur ke %u", b);
    return 1;
}

static int QueueStoryScene(const char *slot, uint32_t scene_id, char *msg, size_t msg_sz) {
    int mode = GetRealGameMode();
    if (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) {
        snprintf(msg, msg_sz, "Masuk ke save MyCAREER dulu untuk memicu StoryScene");
        return 0;
    }
    if (scene_id == 0 || scene_id > STORY_SCENE_MAX_ID) {
        snprintf(msg, msg_sz, "Scene ID harus di antara 1..%u", (unsigned)STORY_SCENE_MAX_ID);
        return 0;
    }
    uintptr_t cd = GetCareerDataPtr();
    if (!cd) {
        snprintf(msg, msg_sz, "CAREERMODE_DATA belum aktif");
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
        snprintf(msg, msg_sz, "Slot scene StoryData tidak dapat ditulis");
        return 0;
    }
    snprintf(msg, msg_sz, "Scene %u masuk antrean slot %s", (unsigned)scene_id, label);
    return 1;
}

static int AddPurchasedItemCrc(uint32_t category, uint32_t crc, char *msg, size_t msg_sz) {
    int mode = GetRealGameMode();
    if (mode != GAMEMODE_MYCAREER && mode != GAMEMODE_CAREEROFFLINE) {
        snprintf(msg, msg_sz, "Masuk ke save MyCAREER dulu untuk AddPurchased");
        return 0;
    }
    if (category >= PURCHASED_MAX_CATS || crc == 0) {
        snprintf(msg, msg_sz, "Kategori (0..%d) atau CRC (nonzero) tidak valid", PURCHASED_MAX_CATS - 1);
        return 0;
    }
    uintptr_t cd = GetCareerDataPtr();
    if (!cd) {
        snprintf(msg, msg_sz, "CAREERMODE_DATA belum aktif");
        return 0;
    }
    uintptr_t arr = cd + OFF_CD_PURCHASED_BASE + (uintptr_t)category * PURCHASED_CAT_STRIDE;
    if (!IsWritablePtr(arr, PURCHASED_CAT_SLOTS * sizeof(uint32_t))) {
        snprintf(msg, msg_sz, "Array Purchased cat=%u tidak dapat ditulis", (unsigned)category);
        return 0;
    }
    for (int i = 0; i < PURCHASED_CAT_SLOTS; i++) {
        uint32_t cur = 0;
        SafeReadU32(arr + (size_t)i * 4U, &cur);
        if (cur == crc) {
            snprintf(msg, msg_sz, "CRC 0x%08X sudah ada di kategori %u slot %d", (unsigned)crc, (unsigned)category, i);
            return 1;
        }
        if (cur == 0) {
            SafeWriteU32(arr + (size_t)i * 4U, crc);
            snprintf(msg, msg_sz, "CRC 0x%08X ditambahkan ke kategori %u slot %d", (unsigned)crc, (unsigned)category, i);
            return 1;
        }
    }
    snprintf(msg, msg_sz, "Kategori %u penuh (%d slot)", (unsigned)category, PURCHASED_CAT_SLOTS);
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
    char tmp[MAX_PATH * 2];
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
        "  \"auto_max_badges\": %d\n"
        "}\n",
        g_cfg.cutscene_bridge ? 1 : 0,
        g_cfg.bypass_validate_clothes ? 1 : 0,
        g_cfg.freeze_sp ? 1 : 0,
        (unsigned)g_cfg.freeze_sp_val,
        g_cfg.freeze_vc ? 1 : 0,
        (long long)g_cfg.freeze_vc_val,
        g_cfg.auto_max_badges ? 1 : 0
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
        snprintf(g_last_status, sizeof(g_last_status), "cmd seq %lld: action hilang", (long long)seq);
        free(txt);
        return;
    }

    char msg[256] = {0};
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
        SaveBridgeConfig();
        snprintf(msg, sizeof(msg), "Konfigurasi diperbarui");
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
        int cats[4] = {60, 60, 60, 60};
        int64_t v = 0, extra = 40;
        if (JsonGetI64(txt, "finishing", &v)) cats[0] = (int)v;
        if (JsonGetI64(txt, "shooting", &v)) cats[1] = (int)v;
        if (JsonGetI64(txt, "playmaking", &v)) cats[2] = (int)v;
        if (JsonGetI64(txt, "defense", &v)) cats[3] = (int)v;
        if (JsonGetI64(txt, "extra_per_cat", &v)) extra = v;
        SetBadgePointsSafe(cats, (int)extra, msg, sizeof(msg));
    } else if (strcmp(action, "max_all") == 0) {
        g_cfg.cutscene_bridge = 1;
        g_cfg.bypass_validate_clothes = 1;
        g_cfg.freeze_sp_val = 9999999U;
        g_cfg.freeze_vc_val = 9999999LL;
        ApplyValidateClothesBypass(1);
        SaveBridgeConfig();

        char m1[64] = {0}, m2[64] = {0}, m3[96] = {0};
        SetOfflineSP(9999999U, m1, sizeof(m1));
        SetOnlineCurrencies(9999999LL, 9999999LL, 9999LL, m2, sizeof(m2));
        int max_cats[4] = {60, 60, 60, 60};
        SetBadgePointsSafe(max_cats, 40, m3, sizeof(m3));
        snprintf(msg, sizeof(msg), "Max All: %s | %s | %s", m1, m2, m3);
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
    } else {
        snprintf(msg, sizeof(msg), "Action tidak dikenal: %s", action);
    }

    snprintf(g_last_status, sizeof(g_last_status), "%s", msg);
    BridgeLog("CMD seq=%lld action=%s -> %s", (long long)seq, action, msg);
    free(txt);
}

static void WriteStateJson(void) {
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
                SafeReadU16(cd + OFF_CD_BADGE_EARNED + (size_t)i * 2U, &earned[i]);
                SafeReadU16(cd + OFF_CD_BADGE_EXTRA + (size_t)i * 2U, &extra[i]);
                SafeReadU32(cd + OFF_CD_BADGE_PROGRESS + (size_t)i * 4U, &prog[i]);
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

    FILE *f = fopen(g_state_tmp_path, "wb");
    if (!f) return;

    fprintf(f,
        "{\n"
        "  \"pid\": %lu,\n"
        "  \"tick_ms\": %llu,\n"
        "  \"hook_gamemode_ok\": %s,\n"
        "  \"sig_validate_clothes_ok\": %s,\n"
        "  \"validate_clothes_bypassed\": %s,\n"
        "  \"looyh_dinput8_chained\": %s,\n"
        "  \"looyh_d3d11_present\": %s,\n"
        "  \"nba2k_hook_loaded\": %s,\n"
        "  \"real_mode\": %d,\n"
        "  \"pointers\": {\"career_data_valid\": %s, \"currency_obj_valid\": %s, \"vc_valid\": %s},\n"
        "  \"currency\": {\"sp_valid\": %s, \"offline_sp\": %u, \"vc_valid\": %s, \"vc\": %lld, \"mt\": %lld, \"tokens\": %lld},\n"
        "  \"badges\": {\"valid\": %s, \"extra_pool\": %u, \"earned\": [%u,%u,%u,%u], \"extra\": [%u,%u,%u,%u], \"progress\": [%u,%u,%u,%u]},\n"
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
        "  },\n"
        "  \"config\": {\n"
        "    \"cutscene_bridge\": %d,\n"
        "    \"bypass_validate_clothes\": %d,\n"
        "    \"freeze_sp\": %d,\n"
        "    \"freeze_sp_val\": %u,\n"
        "    \"freeze_vc\": %d,\n"
        "    \"freeze_vc_val\": %lld,\n"
        "    \"auto_max_badges\": %d\n"
        "  },\n"
        "  \"last_cmd_seq\": %lld,\n"
        "  \"last_status\": \"%s\"\n"
        "}\n",
        (unsigned long)GetCurrentProcessId(),
        (unsigned long long)GetTickCount64(),
        g_hook_gamemode_ok ? "true" : "false",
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
        badges_valid ? "true" : "false", (unsigned)extra_pool,
        (unsigned)earned[0], (unsigned)earned[1], (unsigned)earned[2], (unsigned)earned[3],
        (unsigned)extra[0],  (unsigned)extra[1],  (unsigned)extra[2],  (unsigned)extra[3],
        (unsigned)prog[0],   (unsigned)prog[1],   (unsigned)prog[2],   (unsigned)prog[3],
        story_valid ? "true" : "false",
        (unsigned)prelude_over,
        (unsigned)oncourt_scene,
        (unsigned)pregame_scene,
        (unsigned)queued_scene,
        (long long)g_hits_dir_story,
        (long long)g_hits_story_env,
        (long long)g_hits_director2,
        (long long)g_hits_timeline,
        (unsigned long long)g_last_cutscene_ra,
        g_cfg.cutscene_bridge ? 1 : 0,
        g_cfg.bypass_validate_clothes ? 1 : 0,
        g_cfg.freeze_sp ? 1 : 0,
        (unsigned)g_cfg.freeze_sp_val,
        g_cfg.freeze_vc ? 1 : 0,
        (long long)g_cfg.freeze_vc_val,
        g_cfg.auto_max_badges ? 1 : 0,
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
}

static DWORD WINAPI BridgeWorkerThread(LPVOID param) {
    (void)param;
    InitPaths();
    /* Start a clean session log */
    FILE *lf = fopen(g_log_path, "w");
    if (lf) fclose(lf);

    uintptr_t image_base = (uintptr_t)GetModuleHandleA(NULL);
    BridgeLog("NBA 2K22 Offline Bridge starting (PID=%lu, ImageBase=0x%llx, GameDir=%s)",
              (unsigned long)GetCurrentProcessId(), (unsigned long long)image_base, g_game_dir);

    if (image_base != EXPECTED_IMAGE_BASE) {
        snprintf(g_last_status, sizeof(g_last_status), "ImageBase mismatch (got 0x%llx, expected 0x%llx)",
                 (unsigned long long)image_base, (unsigned long long)EXPECTED_IMAGE_BASE);
        BridgeLog("ERROR: %s", g_last_status);
        WriteStateJson();
        return 1;
    }

    LoadBridgeConfig();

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

    if (g_hook_gamemode_ok) {
        snprintf(g_last_status, sizeof(g_last_status), "Bridge aktif (Cutscene Hook OK)");
    } else {
        snprintf(g_last_status, sizeof(g_last_status), "Bridge berjalan, hook gagal verifikasi");
    }

    /* Fast-forward cmd seq if cmd.json already existed from before launch?
     * Keep seq=0 so explicit commands from Web Studio can execute, unless file is stale;
     * actually let Web Studio track seq cleanly on its side. */
    while (!InterlockedCompareExchange(&g_stop_requested, 0, 0)) {
        ProcessPendingCommand();

        int mode = GetRealGameMode();
        if (g_cfg.freeze_sp && (mode == GAMEMODE_MYCAREER || mode == GAMEMODE_CAREEROFFLINE)) {
            char dummy[128];
            SetOfflineSP(g_cfg.freeze_sp_val, dummy, sizeof(dummy));
        }
        if (g_cfg.freeze_vc && mode > 0) {
            SafeWriteI64(ADDR_GLOBAL_VC_ARRAY + 0, g_cfg.freeze_vc_val);
        }
        if (g_cfg.auto_max_badges && (mode == GAMEMODE_MYCAREER || mode == GAMEMODE_CAREEROFFLINE)) {
            int max_cats[4] = {60, 60, 60, 60};
            char dummy[128];
            SetBadgePointsSafe(max_cats, 40, dummy, sizeof(dummy));
        }

        WriteStateJson();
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
}
