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
