#ifndef NBA2K22_BRIDGE_OFFSETS_H
#define NBA2K22_BRIDGE_OFFSETS_H

#include <stdint.h>

#define EXPECTED_IMAGE_BASE 0x140000000ULL

/* Function hook & patch targets */
#define ADDR_GAMEMODE_GETMODE   0x140ede630ULL
#define SIG_GAMEMODE_GETMODE_LEN 11
static const uint8_t SIG_GAMEMODE_GETMODE[SIG_GAMEMODE_GETMODE_LEN] = {
    0x48, 0x8B, 0x05, 0x39, 0xCE, 0x44, 0x05, 0x8B, 0x40, 0x04, 0xC3
};

#define ADDR_VALIDATE_CLOTHES   0x140be4750ULL
#define SIG_VALIDATE_CLOTHES_LEN 15
static const uint8_t SIG_VALIDATE_CLOTHES[SIG_VALIDATE_CLOTHES_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};

/* Store / Cart purchase hook & helper targets */
#define ADDR_CART_UPDATE_STATE          0x1413ecf40ULL
#define SIG_CART_UPDATE_STATE_LEN       15
static const uint8_t SIG_CART_UPDATE_STATE[SIG_CART_UPDATE_STATE_LEN] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x91,
    0x24, 0x03, 0x00, 0x00, 0x48, 0x8B, 0xD9
};

#define ADDR_ON_CART_PURCHASE_COMPLETE  0x141426b00ULL
#define SIG_ON_CART_PURCHASE_COMPLETE_LEN 16
static const uint8_t SIG_ON_CART_PURCHASE_COMPLETE[SIG_ON_CART_PURCHASE_COMPLETE_LEN] = {
    0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x40, 0x18, 0x48,
    0x89, 0x50, 0x10, 0x57, 0x48, 0x81, 0xEC, 0x00
};

#define ADDR_CART_GET_TOTAL_VC          0x141387490ULL
#define SIG_CART_GET_TOTAL_VC_LEN       16
static const uint8_t SIG_CART_GET_TOTAL_VC[SIG_CART_GET_TOTAL_VC_LEN] = {
    0x8B, 0x05, 0x92, 0x2F, 0x02, 0x05, 0x45, 0x33,
    0xC0, 0x85, 0xC0, 0x7E, 0x34, 0x48, 0x8D, 0x0D
};

#define ADDR_SET_CURRENCY_NOTIFY        0x1413deec0ULL
#define SIG_SET_CURRENCY_NOTIFY_LEN     16
static const uint8_t SIG_SET_CURRENCY_NOTIFY[SIG_SET_CURRENCY_NOTIFY_LEN] = {
    0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74,
    0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x41
};

#define ADDR_GET_ATTR_LEVEL             0x1411cde30ULL
#define SIG_GET_ATTR_LEVEL_LEN          16
static const uint8_t SIG_GET_ATTR_LEVEL[SIG_GET_ATTR_LEVEL_LEN] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x70, 0x48, 0x63,
    0xD9, 0xE8, 0xA2, 0x93, 0x78, 0x00, 0x85, 0xC0
};

#define ADDR_FIND_STORE_ITEM_BY_CRC     0x140588ff0ULL
#define SIG_FIND_STORE_ITEM_BY_CRC_LEN  14
static const uint8_t SIG_FIND_STORE_ITEM_BY_CRC[SIG_FIND_STORE_ITEM_BY_CRC_LEN] = {
    0x8B, 0xD1, 0x48, 0x8D, 0x0D, 0xF7, 0xC9, 0xE4,
    0x05, 0xE9, 0xB2, 0xB3, 0xDF, 0x00
};

#define ADDR_VEC_APPEND_SLOT            0x141ed0500ULL
#define SIG_VEC_APPEND_SLOT_LEN         16
static const uint8_t SIG_VEC_APPEND_SLOT[SIG_VEC_APPEND_SLOT_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48
};

/* Animation sync & UserInventory reset hooks / helpers */
#define ADDR_CLEAR_ALL_ANIM_OWNED       0x141178330ULL
#define SIG_CLEAR_ALL_ANIM_OWNED_LEN    15
static const uint8_t SIG_CLEAR_ALL_ANIM_OWNED[SIG_CLEAR_ALL_ANIM_OWNED_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20
};

#define ADDR_GRANT_ANIM                 0x141177b40ULL
#define SIG_GRANT_ANIM_LEN              16
static const uint8_t SIG_GRANT_ANIM[SIG_GRANT_ANIM_LEN] = {
    0x48, 0x83, 0xEC, 0x38, 0x45, 0x33, 0xC9, 0x48,
    0x8D, 0x05, 0xCA, 0x21, 0xBA, 0x02, 0x41, 0x8B
};

#define ADDR_SET_ANIM_OWNED_FLAG        0x1405d8b70ULL
#define SIG_SET_ANIM_OWNED_FLAG_LEN     16
static const uint8_t SIG_SET_ANIM_OWNED_FLAG[SIG_SET_ANIM_OWNED_FLAG_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83,
    0xEC, 0x20, 0x8B, 0xDA, 0x4C, 0x8D, 0x44, 0x24
};
#define ADDR_ANIM_OWNED_CTX             0x14526cb78ULL

#define ADDR_RESET_USER_INVENTORY       0x1405a0a90ULL
#define SIG_RESET_USER_INVENTORY_LEN    16
static const uint8_t SIG_RESET_USER_INVENTORY[SIG_RESET_USER_INVENTORY_LEN] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B,
    0x1D, 0xBB, 0x21, 0xB7, 0x04, 0x48, 0x85, 0xDB
};

/* Global singletons and arrays */
#define ADDR_PTR_GAMEMODE_MGR   0x14632b470ULL
#define OFF_GAMEMODE_CURRENT    0x4

#define ADDR_PTR_CAREER_CURRENCY 0x14632b478ULL
#define OFF_CAREER_OFFLINE_SP   0x469b58

#define ADDR_GLOBAL_VC_ARRAY    0x14648db08ULL  /* int64_t[3]: 0=VC, 1=MT, 2=Tokens */

#define ADDR_PTR_CAREER_DATA    0x14632b4a8ULL
#define OFF_CD_PURCHASED_BASE   0x924
#define PURCHASED_CAT_STRIDE    0x100
#define PURCHASED_CAT_SLOTS     64
#define PURCHASED_MAX_CATS      32

#define OFF_CD_PROG_BASE        0x17958
#define OFF_CD_BADGE_EARNED     0x17a64  /* uint16_t[9] */
#define OFF_CD_BADGE_PROGRESS   0x17a78  /* uint32_t[9] */
#define OFF_CD_BADGE_EXTRA      0x17a9c  /* uint16_t[9] */

#define OFF_CD_STORY_DATA       0x2a930
#define OFF_SD_PRELUDE_OVER     0xc3     /* uint8_t */
#define OFF_SD_ONCOURT_SCENE    0x5da4   /* uint32_t */
#define OFF_SD_PREGAME_SCENE    0x5da8   /* uint32_t */
#define OFF_SD_QUEUED_SCENE     0x5dac   /* uint32_t */
#define STORY_SCENE_MAX_ID      0xe7b    /* 3707 */

#define ADDR_USERDATA_MYPLAYER  0x145510d60ULL
#define OFF_UD_EXTRA_BADGE_POOL 0x2822c  /* uint32_t bitfield bits 1..8 = pool */

#define ADDR_TATTOO_BUFFER      0x143767b00ULL

/* Online Store & Cart globals/offsets */
#define ADDR_CART_COUNT             0x1463aa428ULL  /* int32_t */
#define ADDR_CART_ITEMS             0x1463aa430ULL  /* CartItem[100] */
#define CART_ITEM_STRIDE            0x2d8U
#define CART_MAX_ITEMS              100

#define OFF_CART_ITEM_CRC           0x00   /* uint32_t */
#define OFF_CART_ITEM_PRICE         0x08   /* int32_t */
#define OFF_CART_ITEM_QTY           0x58   /* int32_t */
#define OFF_CART_ITEM_TYPE          0x74   /* int32_t: 0=Store, 1=Attr, 2=Boost, 3=Anim */
#define OFF_CART_ITEM_ATTR_IDX      0x7c   /* int32_t: 0..23 */
#define OFF_CART_ITEM_ATTR_FROM     0x80   /* int32_t */
#define OFF_CART_ITEM_ATTR_TO       0x84   /* int32_t */

#define OFF_CART_UI_STATE           0x324  /* int32_t */
#define ADDR_CART_STATUS            0x146569f20ULL  /* int32_t */
#define ADDR_CART_PENDING_PTR       0x14648da90ULL  /* uint64_t */

#define ADDR_ATTR_CRC_TABLE         0x142430060ULL  /* uint32_t[24] */
#define ATTR_MAX_COUNT              24

#define ADDR_STORE_DB_TABLE         0x1463d59f0ULL  /* uint64_t hash table ptr */
#define ADDR_STORE_DB_COUNT         0x1463d59f8ULL  /* int32_t */
#define ADDR_STORE_ITEM_ARRAY       0x145112c60ULL  /* ONLINE_STORE_ITEM* */
#define STORE_ITEM_STRIDE           0x1a0U
#define OFF_STORE_ITEM_CRC          0x54   /* uint32_t */
#define OFF_STORE_ITEM_OWNED_FLAGS  0x190  /* uint32_t: bits 25..31 = owned_count */
#define ADDR_STORE_ITEM_COUNT       0x145112c68ULL  /* int32_t */
#define ADDR_PTR_USER_INVENTORY     0x145112c58ULL  /* vector: +0x00 int32 count, +0x08 void** data */

/* Game modes */
#define GAMEMODE_FRANCHISE      1
#define GAMEMODE_MYCAREER       3
#define GAMEMODE_CAREEROFFLINE  4
#define GAMEMODE_MYTEAM         5

/* Cutscene caller subsystems */
enum CutsceneSubsystem {
    CS_SUBSYS_NONE          = 0,
    CS_SUBSYS_DIR_STORY     = 1,
    CS_SUBSYS_STORY_ENV     = 2,
    CS_SUBSYS_DIRECTOR2     = 3,
    CS_SUBSYS_TIMELINE      = 4
};

static inline int IsCutsceneCaller(uintptr_t ra) {
    /* 1. dir_story.vcc */
    if (ra >= 0x141085000ULL && ra < 0x141094000ULL) {
        return CS_SUBSYS_DIR_STORY;
    }
    /* 2. StorySceneEnvironment exact call sites (+5) */
    switch (ra) {
        case 0x140a0061bULL:
        case 0x140a1f619ULL:
        case 0x140a1f811ULL:
        case 0x140a286ebULL:
            return CS_SUBSYS_STORY_ENV;
        /* 3. Director2 exact call sites (+5) */
        case 0x1417bcbbeULL:
        case 0x1417d83beULL:
        case 0x1417d84f2ULL:
        case 0x1417d9adeULL:
        case 0x1417d9c2eULL:
        case 0x1417f0b29ULL:
            return CS_SUBSYS_DIRECTOR2;
        /* 4. CareerTimeline exact call site (+5) */
        case 0x14040cad7ULL:
            return CS_SUBSYS_TIMELINE;
        default:
            return CS_SUBSYS_NONE;
    }
}

#endif /* NBA2K22_BRIDGE_OFFSETS_H */
