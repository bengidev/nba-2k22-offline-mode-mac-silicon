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
#define OFF_CD_PROG_POS         0x17958U /* int32_t (0..4: PG..C) */
#define OFF_CD_BADGE_LEVELS     0x17a00U /* uint8_t[99]: equipped badge levels (0..4) */
#define OFF_CD_BADGE_EARNED     0x17a64  /* uint16_t[9] */
#define OFF_CD_BADGE_PROGRESS   0x17a78  /* uint32_t[9] */
#define OFF_CD_BADGE_EXTRA      0x17a9c  /* uint16_t[9] */
#define BADGE_CAT_MIN           1
#define BADGE_CAT_MAX           4
#define BADGE_TOTAL_COUNT       99
#define BADGE_POS_COUNT         5
#define BADGE_ARCH_COUNT        18
#define ADDR_BADGE_CAT_TABLE    0x142d3a790ULL /* const int32_t[99]: badge_id -> cat 0..4 */

#define OFF_CD_STORY_DATA       0x2a930
#define OFF_CD_PRACTICE_AVAIL   0x7ff8U  /* uint8_t */
#define OFF_CD_PRACTICE_TYPE    0x7ffcU  /* uint32_t */
#define OFF_CD_STORY_EVENT      0xea268U /* uint32_t */

#define OFF_SD_IN_COLLEGE       0xbbU    /* uint8_t */
#define OFF_SD_IN_GLEAGUE       0xbcU    /* uint8_t */
#define OFF_SD_DRAFTED          0xc1U    /* uint8_t */
#define OFF_SD_PRELUDE_OVER     0xc3     /* uint8_t */
#define OFF_SD_NEXT_STATE       0x5d9cU  /* uint32_t: 0x2f = NBA Practice, 0x0f = Neighborhood */
#define OFF_SD_ONCOURT_SCENE    0x5da4   /* uint32_t */
#define OFF_SD_PREGAME_SCENE    0x5da8   /* uint32_t */
#define OFF_SD_QUEUED_SCENE     0x5dac   /* uint32_t */
#define OFF_SD_COLLEGE_PRACTICE 0x5f08U  /* uint8_t */
#define STORY_SCENE_MAX_ID      0xe7b    /* 3707 */

#define ADDR_USERDATA_MYPLAYER  0x145510d60ULL
#define OFF_UD_MYPLAYER_BODY    0x118U          /* Embedded PLAYERDATA + MYPLAYER_EQUIP_DATA base */
#define ADDR_USERDATA_MYPLAYER_BODY (ADDR_USERDATA_MYPLAYER + OFF_UD_MYPLAYER_BODY) /* 0x145510e78 */
#define OFF_UD_EXTRA_BADGE_POOL 0x2822c  /* uint32_t bitfield bits 1..8 = pool */

#define ADDR_TATTOO_BUFFER      0x143767b00ULL

/* Live 3D Tattoo Compositor hooks, native helpers, and MyPLAYER offsets */
#define ADDR_COMPOSITOR_USE_LIVE_SLOTS  0x140354560ULL
#define SIG_COMPOSITOR_USE_LIVE_SLOTS_LEN 16
static const uint8_t SIG_COMPOSITOR_USE_LIVE_SLOTS[SIG_COMPOSITOR_USE_LIVE_SLOTS_LEN] = {
    0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x01, 0xFF,
    0x90, 0x70, 0x01, 0x00, 0x00, 0xC1, 0xE8, 0x0E
};

#define ADDR_DEFAULT_PROVIDER_VT80      0x14034f0a0ULL
#define SIG_DEFAULT_PROVIDER_VT80_LEN   16
static const uint8_t SIG_DEFAULT_PROVIDER_VT80[SIG_DEFAULT_PROVIDER_VT80_LEN] = {
    0x48, 0x85, 0xD2, 0x74, 0x1D, 0x48, 0x8B, 0x82,
    0x98, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0, 0x74
};

#define ADDR_CREATE_TATTOO_RTS          0x1408a91e0ULL
#define SIG_CREATE_TATTOO_RTS_LEN       16
static const uint8_t SIG_CREATE_TATTOO_RTS[SIG_CREATE_TATTOO_RTS_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18, 0x55
};

#define ADDR_TATTOO_CLEAR               0x140ec3d30ULL
#define SIG_TATTOO_CLEAR_LEN            16
static const uint8_t SIG_TATTOO_CLEAR[SIG_TATTOO_CLEAR_LEN] = {
    0x4C, 0x8B, 0xD1, 0x48, 0x85, 0xC9, 0x0F, 0x84,
    0xD2, 0x00, 0x00, 0x00, 0x81, 0x61, 0x18, 0x00
};

#define ADDR_TATTOO_GET_POS             0x140ec3e10ULL
#define SIG_TATTOO_GET_POS_LEN          16
static const uint8_t SIG_TATTOO_GET_POS[SIG_TATTOO_GET_POS_LEN] = {
    0x48, 0x85, 0xC9, 0x74, 0x47, 0x0F, 0xB6, 0x41,
    0x10, 0x66, 0x0F, 0x6E, 0xC0, 0x0F, 0x5B, 0xC0
};

#define ADDR_TATTOO_GET_ROT_DEG         0x140ec3ea0ULL
#define SIG_TATTOO_GET_ROT_DEG_LEN      16
static const uint8_t SIG_TATTOO_GET_ROT_DEG[SIG_TATTOO_GET_ROT_DEG_LEN] = {
    0x48, 0x85, 0xC9, 0x74, 0x44, 0x0F, 0xB6, 0x41,
    0x14, 0x0F, 0x57, 0xC0, 0x66, 0x0F, 0x6E, 0xC8
};

#define ADDR_TATTOO_GET_SCALE           0x140ec3ef0ULL
#define SIG_TATTOO_GET_SCALE_LEN        16
static const uint8_t SIG_TATTOO_GET_SCALE[SIG_TATTOO_GET_SCALE_LEN] = {
    0x48, 0x85, 0xC9, 0x74, 0x3F, 0x0F, 0xB6, 0x41,
    0x12, 0x66, 0x0F, 0x6E, 0xC0, 0x0F, 0x5B, 0xC0
};

#define ADDR_TATTOO_SET_POS             0x140ec3f40ULL
#define SIG_TATTOO_SET_POS_LEN          16
static const uint8_t SIG_TATTOO_SET_POS[SIG_TATTOO_SET_POS_LEN] = {
    0x4C, 0x8B, 0xD1, 0x48, 0x85, 0xC9, 0x0F, 0x84,
    0x8C, 0x00, 0x00, 0x00, 0xF3, 0x0F, 0x5C, 0x0D
};

#define ADDR_TATTOO_SET_ROT_DEG         0x140ec4040ULL
#define SIG_TATTOO_SET_ROT_DEG_LEN      16
static const uint8_t SIG_TATTOO_SET_ROT_DEG[SIG_TATTOO_SET_ROT_DEG_LEN] = {
    0x4C, 0x8B, 0xD1, 0x48, 0x85, 0xC9, 0x74, 0x7A,
    0xF3, 0x0F, 0x59, 0x0D, 0x84, 0xB7, 0x40, 0x01
};

#define ADDR_TATTOO_SET_SCALE           0x140ec40d0ULL
#define SIG_TATTOO_SET_SCALE_LEN        16
static const uint8_t SIG_TATTOO_SET_SCALE[SIG_TATTOO_SET_SCALE_LEN] = {
    0x4C, 0x8B, 0xD1, 0x48, 0x85, 0xC9, 0x0F, 0x84,
    0x8C, 0x00, 0x00, 0x00, 0xF3, 0x0F, 0x5C, 0x0D
};

#define ADDR_MARK_USERDATA_DIRTY        0x140af0db0ULL
#define SIG_MARK_USERDATA_DIRTY_LEN     16
static const uint8_t SIG_MARK_USERDATA_DIRTY[SIG_MARK_USERDATA_DIRTY_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x20, 0x8B, 0xDA, 0x48, 0x8B, 0xF9, 0xE8
};

#define ADDR_MYPLAYER_ACTIVE_FLAG       0x1459a95d0ULL  /* int32_t: != -1 when active */
#define OFF_UD_SKINDATA_1               0x750U          /* 0x1455114b0 */
#define OFF_UD_SKINDATA_2               0xf68U          /* 0x145511cc8 */
#define OFF_SKINDATA_TATTOO_HEAD        0x600U          /* QWORD linked-list head */
#define OFF_UD_TATTOO_SLOTS             0x12da0U        /* 0x145523b00 (TattooSlot[100]) */
#define TATTOO_MAX_SLOTS                100
#define TATTOO_SLOT_STRIDE              0x20U
#define TATTOO_MAX_ID                   1163

#define ADDR_DEFAULT_PROVIDER_OBJ       0x143222aa8ULL  /* writable .data vtable ptr */
#define ADDR_DEFAULT_PROVIDER_VTABLE    0x1422ce460ULL  /* 17 QWORD slots [0..16] */
#define ADDR_GLOBAL_TATTOO_PROVIDER     0x1432247a0ULL
#define ADDR_PARLOR_ACTIVE_FLAG         0x143767a90ULL
#define ADDR_PARLOR_RT_HEADNECK         0x143767a98ULL
#define ADDR_PARLOR_RT_ARMS             0x143767aa8ULL
#define ADDR_PARLOR_RT_CHEST            0x143767ab8ULL
#define ADDR_PARLOR_RT_LEGS             0x143767ac8ULL
#define ADDR_PARLOR_USERDATA_OVERRIDE   0x143767ae0ULL

#define VTABLE_COMP_HEADNECK            0x1422cd260ULL  /* count@+0x350, ri@+0xfd8 */
#define VTABLE_COMP_ARMS                0x1422cdb18ULL  /* count@+0x104, ri@+0xe90 */
#define VTABLE_COMP_CHEST               0x1422cdec0ULL  /* count@+0x104, ri@+0xe90 */
#define VTABLE_COMP_LEGS                0x1422ce268ULL  /* count@+0x104, ri@+0xe90 */
#define OFF_PLAYER_RI_SKINDATA          0x98U
#define ADDR_TATTOO_DB_TABLE            0x146279790ULL  /* TattooDbEntry*[1164], populated by 0x140ffa8e0 */
#define ADDR_TATTOO_ARCHIVE_PTR         0x14627cac8ULL  /* cached player_tattoos archive ptr (0x140fe07b0) */
#define OFF_COMP_RT                     0xa0U
#define OFF_COMP_SCENE                  0xd8U
#define OFF_COMP_HEADNECK_SLOT_COUNT    0x350U
#define OFF_COMP_HEADNECK_SLOTS         0x358U
#define OFF_COMP_HEADNECK_RI            0xfd8U
#define OFF_COMP_HEADNECK_TEX_ARR       0x10c0U
#define OFF_COMP_HEADNECK_STATIC_BAKED  0x13e8U
#define OFF_COMP_BODY_SLOT_COUNT        0x104U
#define OFF_COMP_BODY_SLOTS             0x110U
#define OFF_COMP_BODY_RI                0xe90U
#define OFF_COMP_BODY_TEX_ARR           0xea0U
#define OFF_COMP_BODY_STATIC_BAKED      0x11c0U
#define OFF_BLTSRC_TEX_HASH             0x144U
#define OFF_BLTSRC_STATUS               0x148U  /* 2 = loaded/ready in BLT_SOURCE_TEXTURE::GetTex */
#define OFF_BLTSRC_PKG                  0x150U  /* pkg -> +0x28 res -> +0x30 state(1), +0x38 arc */
#define VA_USELIVE_ALLOC_LO             0x14034ced0ULL
#define VA_USELIVE_ALLOC_HI             0x14034d1bfULL
#define VA_USELIVE_VT138_LO             0x14034fe40ULL
#define VA_USELIVE_VT138_HI             0x140350079ULL
#define VA_USELIVE_POPULATE_LO          0x140350180ULL
#define VA_USELIVE_POPULATE_HI          0x140351de0ULL
#define VA_USELIVE_DRAW_LO              0x140351df0ULL
#define VA_USELIVE_DRAW_HI              0x1403529efULL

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

/* TK_WORLD & Offline Practice hooks, helpers, and diagnostics */
#define ADDR_GET_ARENA_NET_MODE         0x14167af00ULL
#define SIG_GET_ARENA_NET_MODE_LEN      16
static const uint8_t SIG_GET_ARENA_NET_MODE[SIG_GET_ARENA_NET_MODE_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81,
    0xEC, 0xE0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xDA
};

#define ADDR_TKWORLD_ACTIVATE_MENU      0x1417020f0ULL
#define SIG_TKWORLD_ACTIVATE_MENU_LEN   18
static const uint8_t SIG_TKWORLD_ACTIVATE_MENU[SIG_TKWORLD_ACTIVATE_MENU_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x60, 0x33, 0xFF, 0x89, 0x3D, 0x82, 0x88,
    0x87, 0x02
};

#define ADDR_PRELUDE_GO_TO_PRACTICE     0x1405c17c0ULL
#define SIG_PRELUDE_GO_TO_PRACTICE_LEN  17
static const uint8_t SIG_PRELUDE_GO_TO_PRACTICE[SIG_PRELUDE_GO_TO_PRACTICE_LEN] = {
    0x48, 0x83, 0xEC, 0x48, 0xE8, 0x17, 0x16, 0xC0,
    0x00, 0x48, 0x8B, 0xC8, 0xE8, 0xAF, 0x70, 0xC1,
    0x00
};

#define ADDR_STORY_GOTO_PRACTICE        0x140a4ac90ULL
#define SIG_STORY_GOTO_PRACTICE_LEN     15
static const uint8_t SIG_STORY_GOTO_PRACTICE[SIG_STORY_GOTO_PRACTICE_LEN] = {
    0x48, 0x83, 0xEC, 0x28, 0x33, 0xC9, 0xE8, 0x05,
    0xCF, 0xCB, 0x00, 0x85, 0xC0, 0x75, 0x30
};
#define ADDR_STORY_GOTO_PRACTICE_VSLOT  0x142581cd8ULL

#define ADDR_GET_STORY_DATA             0x1411c2de0ULL
#define ADDR_GET_STORY_PHASE            0x1411d8880ULL

#define ADDR_TKWORLD_DESIRED_LOC        0x143f7a4c0ULL  /* int32_t */
#define ADDR_TKWORLD_STATE              0x143f7a4d0ULL  /* int32_t: 3=loading/96%, 4=fade-out, 5=active */
#define ADDR_TKWORLD_ACTIVATED          0x143f7a4d4ULL  /* int32_t */
#define ADDR_TKWORLD_ONLINE_ERR         0x143f7a4e8ULL  /* int32_t */
#define ADDR_TKWORLD_LOAD_PROGRESS      0x143f7a5e8ULL  /* float 0.0..1.0 */
#define ADDR_TKWORLD_ARENA_ID           0x143f7a5ecULL  /* int32_t; 8 = TEAM_PRACTICE_FACILITY */
#define ADDR_TKWORLD_FLAG_984           0x143f7a984ULL  /* int32_t */
#define ADDR_TKWORLD_FORCE_LOC1_FLAG    0x14539e824ULL  /* int32_t read by 0x140850bb0 */
#define ADDR_TKWORLD_HAS_DESIRED_LOC    0x14676dcf0ULL  /* int32_t */
#define ADDR_PTR_TKWORLD                0x14676dd98ULL  /* WORLD_SESSION* */
#define ADDR_PTR_TKWORLD_MGR            0x14676dda0ULL  /* TKWORLD_MGR* */
#define ADDR_PTR_ONLINE_PROFILE         0x14625fc28ULL  /* ONLINE_PROFILE* */
#define ADDR_TKWORLD_GATE3_PTR          0x14527d518ULL  /* uint64_t */
#define ADDR_TKWORLD_GATE3_STATE        0x14527d520ULL  /* int32_t */
#define ADDR_TKWORLD_GATE4_VAL          0x143f592a0ULL  /* int32_t */

#define ARENA_ID_TEAM_PRACTICE          8
#define ARENA_ID_NEIGHBORHOOD           1
#define ARENA_ID_NEIGHBORHOOD_INTRO     17
#define STORY_EVENT_NEIGHBORHOOD        0x0fU
#define STORY_EVENT_OFFLINE_HUB         0x1eU
#define MENU_HASH_MYCAREER_HUB          0x354c1bb2U
#define CRC_TEAM_PRACTICE_FACILITY      0x34e39459U

#define ADDR_TKWORLD_DEACTIVATE             0x141703b30ULL
#define SIG_TKWORLD_DEACTIVATE_LEN          16
static const uint8_t SIG_TKWORLD_DEACTIVATE[SIG_TKWORLD_DEACTIVATE_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55
};

#define ADDR_DEFERRED_CLEAR_STACK_SWITCH    0x140ec49c0ULL
#define SIG_DEFERRED_CLEAR_STACK_SWITCH_LEN 16
static const uint8_t SIG_DEFERRED_CLEAR_STACK_SWITCH[SIG_DEFERRED_CLEAR_STACK_SWITCH_LEN] = {
    0x89, 0x54, 0x24, 0x10, 0x89, 0x4C, 0x24, 0x08,
    0x4C, 0x8B, 0xDC, 0x53, 0x48, 0x83, 0xEC, 0x70
};

/* ONLINE_STORE_ITEM extended layout (stride 0x1a0) */
#define OFF_STORE_ITEM_ASSET_PTR            0x10U   /* const char* */
#define OFF_STORE_ITEM_SHOE_CRC             0x58U   /* uint32_t */
#define OFF_STORE_ITEM_BODY_SLOT            0x100U  /* uint8_t (1..35) */
#define OFF_STORE_ITEM_CAT_STR              0x108U  /* char[0x40] */
#define OFF_STORE_ITEM_THUMB_PATH           0x148U  /* const char* ("store/thumbnails/...iff") */
#define OFF_STORE_ITEM_TYPE_FLAGS           0x198U  /* bits 5..10 = item_type (5=shoes -> &0x7e0==0xa0); bits 11..15 = grooming */
#define STORE_ITEM_TYPE_MASK                0x7e0U
#define STORE_ITEM_TYPE_SHOES               0xa0U

/* Embedded USERDATA_MYPLAYER body (ADDR_USERDATA_MYPLAYER_BODY = 0x145510e78, i.e., +0x118) EquipData & closets */
#define OFF_UD_EQUIP_DATA                   0x15f8U
#define OFF_UD_SHOE_HOME                    0x1748U /* char[0x100] */
#define OFF_UD_SHOE_AWAY                    0x1948U /* char[0x100] */
#define OFF_UD_SHOE_STREET                  0x1b48U /* char[0x100] */
#define OFF_UD_CLOSET_BASE                  0x1d48U /* 8 closets, stride 0x21e8 */
#define UD_CLOSET_COUNT                     8
#define UD_CLOSET_STRIDE                    0x21e8U
#define UD_CLOSET_MAX_SLOTS                 31
#define UD_ACC_ITEM_STRIDE                  0x118U
#define OFF_ACC_ITEM_ASSET                  0x008U  /* char[0x100] */
#define OFF_ACC_ITEM_CRC                    0x108U  /* uint32_t (ONLINE_STORE_ITEM+0x54) */
#define OFF_ACC_ITEM_SLOT_CRC               0x10cU  /* uint32_t (slot CRC from 0x142bf6250) */
#define OFF_ACC_ITEM_FLAGS                  0x110U  /* bit 31 (0x80000000) = active */

/* Native MyPLAYER Appearance wardrobe helpers */
#define ADDR_EQUIP_STORE_ITEM               0x1413c8310ULL
#define SIG_EQUIP_STORE_ITEM_LEN            16
static const uint8_t SIG_EQUIP_STORE_ITEM[SIG_EQUIP_STORE_ITEM_LEN] = {
    0x40, 0x55, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
    0x41, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8D
};

#define ADDR_UNEQUIP_ACCESSORY              0x140bb6cd0ULL
#define SIG_UNEQUIP_ACCESSORY_LEN           16
static const uint8_t SIG_UNEQUIP_ACCESSORY[SIG_UNEQUIP_ACCESSORY_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57
};

#define ADDR_SYNC_EQUIP_DATA                0x140b5d460ULL
#define SIG_SYNC_EQUIP_DATA_LEN             16
static const uint8_t SIG_SYNC_EQUIP_DATA[SIG_SYNC_EQUIP_DATA_LEN] = {
    0x48, 0x8D, 0x91, 0xF8, 0x15, 0x00, 0x00, 0x48,
    0x8B, 0x0D, 0x3A, 0xE0, 0x7C, 0x05, 0x48, 0x81
};

#define OFF_WS_ARENA_ID                 0x8U
#define OFF_WS_SUB38                    0x38U
#define OFF_WS_MSTATE                   0x1fd8U
#define OFF_TKMGR_SYNC_418              0x418U
#define OFF_PROFILE_SIGNIN_STATE        0x58U

#define OFF_SUB38_READY_1E0             0x1e0U
#define OFF_SUB38_LOAD_1E8              0x1e8U
#define OFF_SUB38_CHILD_COUNT           0x218U
#define OFF_SUB38_CHILD_ARR             0x220U
#define OFF_SUB38_START_CRC             0x26cU

#define OFF_ACT_CRC                     0x28U
#define OFF_ACT_NAME                    0x2cU
#define OFF_ACT_PRELOAD_FLAG            0x208U
#define OFF_TPF_STATE_298               0x298U
#define OFF_TPF_ENTER_310               0x310U
#define OFF_TPF_TYPE_488                0x488U

/* WORLD_SESSION::IsLoadFinished (m_state == 7) diagnostic hook & struct offsets */
#define ADDR_WS_IS_LOAD_FINISHED        0x1416a17c0ULL
#define SIG_WS_IS_LOAD_FINISHED_LEN     15
static const uint8_t SIG_WS_IS_LOAD_FINISHED[SIG_WS_IS_LOAD_FINISHED_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};

#define ADDR_PC_IS_LOADING              0x140c00f20ULL
#define SIG_PC_IS_LOADING_LEN           12
static const uint8_t SIG_PC_IS_LOADING[SIG_PC_IS_LOADING_LEN] = {
    0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x49, 0x10,
    0x48, 0x85, 0xC9, 0x74
};

#define ADDR_PLAYER_IS_READY            0x141674520ULL
#define SIG_PLAYER_IS_READY_LEN         12
static const uint8_t SIG_PLAYER_IS_READY[SIG_PLAYER_IS_READY_LEN] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
    0xD9, 0x48, 0x8B, 0x89
};

#define ADDR_SUB38_IS_LOADED            0x141691330ULL
#define SIG_SUB38_IS_LOADED_LEN         12
static const uint8_t SIG_SUB38_IS_LOADED[SIG_SUB38_IS_LOADED_LEN] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
    0xD9, 0x48, 0x8B, 0x89
};

#define OFF_WS_PLAYER_MGR               0x18U
#define OFF_WS_SUB60                    0x60U
#define OFF_PM_LOCAL_PLAYER             0xd8U
#define OFF_LP_PLAYER_CONTAINER         0x446c0U
#define OFF_LP_APPEARANCE_DIRTY         0x44b85U
#define OFF_PC_CHAR_INSTANCE            0x10U

#define OFF_LOADER_STATE                0x08U
#define OFF_LOADER_TOTAL                0x18U
#define OFF_LOADER_DONE                 0x1cU
#define OFF_LOADER_FAILED               0x20U
#define OFF_LOADER_CUR_ITEM             0x28U
#define OFF_LOADER_STATUS_64            0x64U
#define OFF_LOADER_STARTED_98           0x98U
#define OFF_LOADITEM_STATUS             0x14U

#define OFF_SUB38_LOADER_1C0            0x1c0U
#define OFF_SUB38_LOADER_258            0x258U

/* Content season clamp & ACTIVITY2 child probe offsets */
#define ADDR_GET_CONTENT_SEASON         0x14041f620ULL
#define ADDR_GET_TIME_SINGLETON         0x141e50a50ULL
#define ADDR_SEASON_TABLE               0x144f0b070ULL  /* 10 entries, stride 0x18 (int64 ts, int32 valid_flag) */
#define SIG_GET_CONTENT_SEASON_LEN      17
static const uint8_t SIG_GET_CONTENT_SEASON[SIG_GET_CONTENT_SEASON_LEN] = {
    0x48, 0x83, 0xEC, 0x28, 0xE8, 0x27, 0x14, 0xA3,
    0x01, 0x48, 0x8B, 0xC8, 0x48, 0x8D, 0x54, 0x24,
    0x30
};
#define OFFLINE_MAX_SAFE_SEASON         7
#define OFFLINE_SAFE_SEASON             1

#define VTABLE_ACTIVITY2_ARENA          0x142ca2b70ULL
#define VTABLE_ACTIVITY2_TPF            0x142ca3bb8ULL
#define OFF_ARENA_STAGE_NAME            0x29cU
#define OFF_ARENA_STAGE_STATE           0x3c0U
#define OFF_ARENA_STAGE_READY           0x5910U
#define OFF_TPF_NPC_COUNT_388           0x388U
#define OFF_TPF_NPC_COUNT_408           0x408U

/* MyPLAYER Progression, Attributes & 99 OVR native helpers/offsets */
#define OFF_CD_MYPLAYER_ROSTER_IDX      0x00U    /* uint16_t */
#define OFF_CD_PROG_ARCHETYPE           0x1795cU /* uint32_t */
#define OFF_CD_PROG_HEIGHT_TENTHS_MM    0x17964U /* uint16_t */
#define OFF_CD_PROG_WEIGHT              0x17968U /* float */
#define OFF_CD_ATTR_LEVELS              0x17974U /* uint8_t[24] */
#define OFF_CD_ATTR_CAP_PCTS            0x1798cU /* float[24] */
#define OFF_CD_PROG_CACHE_FLAGS         0x179fcU /* uint32_t */
#define OFF_CD_ENDGAME_PROGRESS         0x17b0cU /* float */

#define OFF_PD_MYPLAYER_DATA            0xe0U    /* MYPLAYER_DATA* */
#define OFF_PD_ARCHETYPE_BITS           0x368U   /* bits 7..11 = archetype (0..31) */
#define PLAYERDATA_ACCESSORY_MIN_SIZE   0x380U
#define PLAYERDATA_BADGE_MIN_SIZE       0x4f0U   /* PLAYERDATA badge bitfields span 0x4bb..0x4e2 */
#define OFF_MPD_ENDGAME_PROGRESS        0x54U    /* float */

#define ADDR_PTR_MODE_CTX               0x146327f58ULL
#define ADDR_PTR_ACTIVE_MYPLAYER_PD     0x14630f848ULL
#define ADDR_PTR_ROSTER_TABLE           0x146347720ULL /* +0x10 count, +0x18 entries, stride 0x4f0, +0x60 PLAYERDATA* */
#define ROSTER_ENTRY_STRIDE             0x4f0U
#define OFF_ROSTER_ENTRY_PD             0x60U
#define ADDR_ENDGAME_OVR_TABLE          0x14683b468ULL /* 5 * 0x28 table; entry 4 min at 0x14683b50c */
#define ADDR_ENDGAME_PROGRESS_MAX_I32   0x14683b530ULL /* int32 max EndGame progress */

#define ADDR_IS_MAIN_THREAD             0x140bacf90ULL
#define SIG_IS_MAIN_THREAD_LEN          16
static const uint8_t SIG_IS_MAIN_THREAD[SIG_IS_MAIN_THREAD_LEN] = {
    0x48, 0x83, 0xEC, 0x28, 0xE8, 0xA7, 0x6E, 0x2B,
    0x01, 0x33, 0xC9, 0x3B, 0x05, 0x8F, 0x9F, 0xE4
};

#define ADDR_ATTR_HAS_LEVELS            0x1419571e0ULL
#define SIG_ATTR_HAS_LEVELS_LEN         16
static const uint8_t SIG_ATTR_HAS_LEVELS[SIG_ATTR_HAS_LEVELS_LEN] = {
    0x48, 0x63, 0xC1, 0x48, 0x8D, 0x15, 0x16, 0x8E,
    0x6A, 0xFE, 0x48, 0x63, 0x8C, 0x82, 0xE0, 0xA5
};

#define ADDR_ATTR_GET_CAP_LEVEL         0x1411cdf80ULL
#define SIG_ATTR_GET_CAP_LEVEL_LEN      16
static const uint8_t SIG_ATTR_GET_CAP_LEVEL[SIG_ATTR_GET_CAP_LEVEL_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x30, 0x48, 0x8B, 0x05, 0x17, 0xD5, 0x15
};

#define ADDR_ATTR_SET_LEVEL             0x141222210ULL
#define SIG_ATTR_SET_LEVEL_LEN          16
static const uint8_t SIG_ATTR_SET_LEVEL[SIG_ATTR_SET_LEVEL_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x70, 0x48
};

#define ADDR_ATTR_SET_LEVEL_CAP_PCT     0x141222e60ULL
#define SIG_ATTR_SET_LEVEL_CAP_PCT_LEN  16
static const uint8_t SIG_ATTR_SET_LEVEL_CAP_PCT[SIG_ATTR_SET_LEVEL_CAP_PCT_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0xF3, 0x0F, 0x11,
    0x4C, 0x24, 0x10, 0x56, 0x57, 0x41, 0x54, 0x41
};

#define ADDR_GET_MAX_ENDGAME_PROGRESS   0x141954030ULL
#define SIG_GET_MAX_ENDGAME_PROGRESS_LEN 12
static const uint8_t SIG_GET_MAX_ENDGAME_PROGRESS[SIG_GET_MAX_ENDGAME_PROGRESS_LEN] = {
    0x66, 0x0F, 0x6E, 0x05, 0xF8, 0x74, 0xEE, 0x04,
    0x0F, 0x5B, 0xC0, 0xC3
};

#define ADDR_GET_OVERALL_DISPLAY        0x1411d2c90ULL
#define SIG_GET_OVERALL_DISPLAY_LEN     16
static const uint8_t SIG_GET_OVERALL_DISPLAY[SIG_GET_OVERALL_DISPLAY_LEN] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48,
    0x89, 0x70, 0x10, 0x48, 0x89, 0x78, 0x18, 0x55
};

#define ADDR_SYNC_PROG_ATTRS_TO_PD      0x141210260ULL
#define SIG_SYNC_PROG_ATTRS_TO_PD_LEN   16
static const uint8_t SIG_SYNC_PROG_ATTRS_TO_PD[SIG_SYNC_PROG_ATTRS_TO_PD_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57
};

#define ADDR_SYNC_PLAYERDATA_RATINGS    0x141171530ULL
#define SIG_SYNC_PLAYERDATA_RATINGS_LEN 16
static const uint8_t SIG_SYNC_PLAYERDATA_RATINGS[SIG_SYNC_PLAYERDATA_RATINGS_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x56, 0x48, 0x83,
    0xEC, 0x20, 0x48, 0x8B, 0xF1, 0x48, 0x89, 0x7C
};

#define ADDR_GET_MODE_MYPLAYER_PD       0x1411d5e00ULL
#define SIG_GET_MODE_MYPLAYER_PD_LEN    15
static const uint8_t SIG_GET_MODE_MYPLAYER_PD[SIG_GET_MODE_MYPLAYER_PD_LEN] = {
    0x48, 0x8B, 0x0D, 0x51, 0x21, 0x15, 0x05, 0x48,
    0x8B, 0x01, 0x48, 0xFF, 0xA0, 0xA0, 0x02
};

/* Badge category potential, max badge tier, and upgrade cost helpers */
#define ADDR_GET_MAX_BADGE_UPGRADE_PTS      0x1411cf9a0ULL
#define SIG_GET_MAX_BADGE_UPGRADE_PTS_LEN   16
static const uint8_t SIG_GET_MAX_BADGE_UPGRADE_PTS[SIG_GET_MAX_BADGE_UPGRADE_PTS_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81,
    0xEC, 0xA0, 0x00, 0x00, 0x00, 0x48, 0x63, 0xF9
};

#define ADDR_GET_MAX_BADGE_LEVEL            0x1419541c0ULL
#define SIG_GET_MAX_BADGE_LEVEL_LEN         16
static const uint8_t SIG_GET_MAX_BADGE_LEVEL[SIG_GET_MAX_BADGE_LEVEL_LEN] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x49, 0x63,
    0xD8, 0x4C, 0x8D, 0x0D, 0x30, 0xBE, 0x6A, 0xFE
};

#define ADDR_GET_BADGE_LEVEL_COST           0x141952280ULL
#define SIG_GET_BADGE_LEVEL_COST_LEN        16
static const uint8_t SIG_GET_BADGE_LEVEL_COST[SIG_GET_BADGE_LEVEL_COST_LEN] = {
    0x33, 0xC0, 0x44, 0x8D, 0x4A, 0x01, 0x41, 0x3A,
    0xD0, 0x7F, 0x45, 0x45, 0x3A, 0xC8, 0x7F, 0x7F
};

/* Badge commit & sync helpers (offline badge equip persistence) */
#define ADDR_BADGE_PROCESS_LEVEL_CHANGES    0x141212da0ULL
#define SIG_BADGE_PROCESS_LEVEL_CHANGES_LEN 15
static const uint8_t SIG_BADGE_PROCESS_LEVEL_CHANGES[SIG_BADGE_PROCESS_LEVEL_CHANGES_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18
};

#define ADDR_BADGE_SET_LEVEL                0x141222470ULL
#define SIG_BADGE_SET_LEVEL_LEN             16
static const uint8_t SIG_BADGE_SET_LEVEL[SIG_BADGE_SET_LEVEL_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18, 0x41
};

#define ADDR_BADGE_SET_PD_LEVEL             0x141222310ULL
#define SIG_BADGE_SET_PD_LEVEL_LEN          16
static const uint8_t SIG_BADGE_SET_PD_LEVEL[SIG_BADGE_SET_PD_LEVEL_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57
};

#define ADDR_PD_GET_BADGE_LEVEL             0x14097c0c0ULL
#define SIG_PD_GET_BADGE_LEVEL_LEN          16
static const uint8_t SIG_PD_GET_BADGE_LEVEL[SIG_PD_GET_BADGE_LEVEL_LEN] = {
    0x45, 0x32, 0xC9, 0x45, 0x33, 0xD2, 0x83, 0xFA,
    0x62, 0x0F, 0x87, 0x12, 0x06, 0x00, 0x00, 0x48
};

#define ADDR_SYNC_PROG_TO_PD                0x141210390ULL
#define SIG_SYNC_PROG_TO_PD_LEN             16
static const uint8_t SIG_SYNC_PROG_TO_PD[SIG_SYNC_PROG_TO_PD_LEN] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57
};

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
