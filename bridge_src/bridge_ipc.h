#ifndef NBA2K22_BRIDGE_IPC_H
#define NBA2K22_BRIDGE_IPC_H

#include <windows.h>
#include <stdint.h>

typedef struct BridgeConfig {
    int cutscene_bridge;
    int bypass_validate_clothes;
    int freeze_sp;
    uint32_t freeze_sp_val;
    int freeze_vc;
    int64_t freeze_vc_val;
    int auto_max_badges;
    int offline_store_purchase;
    int offline_practice_fix;
    int max_all_include_ovr;
    int offline_neighborhood_guard;
    int auto_unlock_wardrobe;
} BridgeConfig;

void Bridge_Start(HMODULE hModule);
void Bridge_Stop(void);

#endif /* NBA2K22_BRIDGE_IPC_H */
