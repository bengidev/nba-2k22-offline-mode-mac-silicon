#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "bridge_ipc.h"

static HMODULE g_real_dinput8 = NULL;
static INIT_ONCE g_dinput8_once = INIT_ONCE_STATIC_INIT;

typedef HRESULT (WINAPI *PFN_DirectInput8Create)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
typedef HRESULT (WINAPI *PFN_DllCanUnloadNow)(void);
typedef HRESULT (WINAPI *PFN_DllGetClassObject)(REFCLSID, REFIID, LPVOID*);
typedef HRESULT (WINAPI *PFN_DllRegisterServer)(void);
typedef HRESULT (WINAPI *PFN_DllUnregisterServer)(void);
typedef const void* (WINAPI *PFN_GetdfDIJoystick)(void);

static PFN_DirectInput8Create pfn_DirectInput8Create = NULL;
static PFN_DllCanUnloadNow pfn_DllCanUnloadNow = NULL;
static PFN_DllGetClassObject pfn_DllGetClassObject = NULL;
static PFN_DllRegisterServer pfn_DllRegisterServer = NULL;
static PFN_DllUnregisterServer pfn_DllUnregisterServer = NULL;
static PFN_GetdfDIJoystick pfn_GetdfDIJoystick = NULL;

static BOOL CALLBACK InitRealDInput8Callback(PINIT_ONCE InitOnce, PVOID Parameter, PVOID *Context) {
    (void)InitOnce;
    (void)Parameter;
    (void)Context;

    char sys_dir[MAX_PATH];
    UINT len = GetSystemDirectoryA(sys_dir, MAX_PATH);
    if (len == 0 || len >= MAX_PATH - 16) {
        return FALSE;
    }

    char dll_path[MAX_PATH * 2];
    snprintf(dll_path, sizeof(dll_path), "%s\\dinput8.dll", sys_dir);
    g_real_dinput8 = LoadLibraryA(dll_path);
    if (!g_real_dinput8) {
        return FALSE;
    }

    pfn_DirectInput8Create  = (PFN_DirectInput8Create)(void*)GetProcAddress(g_real_dinput8, "DirectInput8Create");
    pfn_DllCanUnloadNow     = (PFN_DllCanUnloadNow)(void*)GetProcAddress(g_real_dinput8, "DllCanUnloadNow");
    pfn_DllGetClassObject   = (PFN_DllGetClassObject)(void*)GetProcAddress(g_real_dinput8, "DllGetClassObject");
    pfn_DllRegisterServer   = (PFN_DllRegisterServer)(void*)GetProcAddress(g_real_dinput8, "DllRegisterServer");
    pfn_DllUnregisterServer = (PFN_DllUnregisterServer)(void*)GetProcAddress(g_real_dinput8, "DllUnregisterServer");
    pfn_GetdfDIJoystick     = (PFN_GetdfDIJoystick)(void*)GetProcAddress(g_real_dinput8, "GetdfDIJoystick");
    return TRUE;
}

static void EnsureRealDInput8(void) {
    InitOnceExecuteOnce(&g_dinput8_once, InitRealDInput8Callback, NULL, NULL);
}

HRESULT WINAPI DirectInput8Create(HINSTANCE hinst, DWORD dwVersion, REFIID riidltf, LPVOID *ppvOut, LPUNKNOWN punkOuter) {
    EnsureRealDInput8();
    if (!pfn_DirectInput8Create) {
        return E_FAIL;
    }
    return pfn_DirectInput8Create(hinst, dwVersion, riidltf, ppvOut, punkOuter);
}

HRESULT WINAPI DllCanUnloadNow(void) {
    EnsureRealDInput8();
    if (!pfn_DllCanUnloadNow) {
        return S_FALSE;
    }
    return pfn_DllCanUnloadNow();
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID *ppv) {
    EnsureRealDInput8();
    if (!pfn_DllGetClassObject) {
        return CLASS_E_CLASSNOTAVAILABLE;
    }
    return pfn_DllGetClassObject(rclsid, riid, ppv);
}

HRESULT WINAPI DllRegisterServer(void) {
    EnsureRealDInput8();
    if (!pfn_DllRegisterServer) {
        return E_FAIL;
    }
    return pfn_DllRegisterServer();
}

HRESULT WINAPI DllUnregisterServer(void) {
    EnsureRealDInput8();
    if (!pfn_DllUnregisterServer) {
        return E_FAIL;
    }
    return pfn_DllUnregisterServer();
}

const void* WINAPI GetdfDIJoystick(void) {
    EnsureRealDInput8();
    if (!pfn_GetdfDIJoystick) {
        return NULL;
    }
    return pfn_GetdfDIJoystick();
}

static int IsTargetProcessNBA2K22(void) {
    char exe_path[MAX_PATH];
    DWORD n = GetModuleFileNameA(NULL, exe_path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        return 0;
    }
    const char *base = strrchr(exe_path, '\\');
    base = base ? (base + 1) : exe_path;
    return _stricmp(base, "NBA2K22.exe") == 0;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpReserved) {
    (void)lpReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinstDLL);
        if (IsTargetProcessNBA2K22()) {
            Bridge_Start(hinstDLL);
        }
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        Bridge_Stop();
    }
    return TRUE;
}
