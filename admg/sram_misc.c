#include "sram_misc.h"
#include "admg_native_save.h"
#include "admg_preferences.h"

#include "gba.h"
#include "dma.h"
#include "macros.h"

#include "constants/game_state.h"
#include "structs/game_state.h"
#include "structs/save_file.h"

// The ADMG-101 build's version of src/sram_misc.c, the only file through which the game saves and loads
//
// The game keeps a copy of its whole save chip in RAM (gSram). It changes the copy, then asks for a part of it to be
// written to the chip. Here each of those parts is a region of the native save instead
//
// A save that ADMG-101 can't read is never treated as an empty one, because the game erases a chip it can't make sense
// of. The game then runs as it does with a broken save chip (gSramCorruptFlag): nothing is saved, and the save stays as
// it is until it can be read again, or until the player erases it with L and R held at the start

// Data in ADMG-101's extended ROM, past the cartridge, and in the memory it adds to the console's
// The build needs something in .romx, because an .admgrom always has an extended ROM
#define EXTENDED_DATA __attribute__((section(".romx")))
#define NATIVE_DATA __attribute__((section(".native_bss")))

struct SaveRegionInfo {
    u32 section;
    u32 offset;
    u32 size;
    // Where the game keeps a second copy of the region, or 0. ADMG-101 keeps a backup of every save, so the second copy
    // isn't saved. It's filled when the save is loaded, because the game checks it
    u32 copyOffset;
};

#define REGION(section, member) { section, OFFSET_OF(struct Sram, member), sizeof(((struct Sram*)0)->member), 0 }
#define REGION_WITH_COPY(section, member, copy) \
    { section, OFFSET_OF(struct Sram, member), sizeof(((struct Sram*)0)->member), OFFSET_OF(struct Sram, copy) }

// The preferences aren't in gSram, which is as big as the save chip. They come after it here
struct SaveChip {
    struct Sram sram;
    struct Preferences preferences;
};

enum SaveRegionId {
    REGION_OPTIONS,
    REGION_FILE_A,
    REGION_FILE_B,
    REGION_FILE_C,
    REGION_MOST_RECENT_FILE,
    REGION_LANGUAGE,
    REGION_SOUND_MODE,
    REGION_TIME_ATTACK,
    REGION_DEMO_INPUT,
    REGION_DEMO_STATE,
    REGION_BOOT_DEBUG,
    REGION_PREFERENCES,
    REGION_COUNT
};

static const struct SaveRegionInfo sSaveRegions[REGION_COUNT] EXTENDED_DATA = {
    REGION_WITH_COPY(ADMG_SAVE_SECTION_OPTIONS, fileScreenOptions_fileA, fileScreenOptions_fileC),
    REGION_WITH_COPY(ADMG_SAVE_SECTION_FILE_A, files[0], filesCopy[0]),
    REGION_WITH_COPY(ADMG_SAVE_SECTION_FILE_B, files[1], filesCopy[1]),
    REGION_WITH_COPY(ADMG_SAVE_SECTION_FILE_C, files[2], filesCopy[2]),
    REGION(ADMG_SAVE_SECTION_MOST_RECENT_FILE, mostRecentFileSave),
    REGION_WITH_COPY(ADMG_SAVE_SECTION_LANGUAGE, languagesSave[0], languagesSave[1]),
    REGION(ADMG_SAVE_SECTION_SOUND_MODE, soundModeSave),
    REGION_WITH_COPY(ADMG_SAVE_SECTION_TIME_ATTACK, timeAttackSaves[0], timeAttackSaves[1]),
    // The recorded demo's buttons and how long each is held, one after the other
    { ADMG_SAVE_SECTION_DEMO_INPUT, OFFSET_OF(struct Sram, demoInputData), sizeof(u16) * DEMO_MAX_DURATION * 2, 0 },
    REGION(ADMG_SAVE_SECTION_DEMO_STATE, demoSave),
    REGION(ADMG_SAVE_SECTION_BOOT_DEBUG, bootDebugSave),
    { ADMG_SAVE_SECTION_PREFERENCES, OFFSET_OF(struct SaveChip, preferences), sizeof(struct Preferences), 0 }
};

// What the save chip would hold. A write that changes nothing isn't made: the game writes its empty files at every
// start, and ADMG-101 keeps a backup for each write
static struct SaveChip gChip NATIVE_DATA = {0};
// The regions of gChip that ADMG-101 couldn't save yet. They go with the next write
static u8 gIsUnsaved[REGION_COUNT] NATIVE_DATA = {0};

// Where a part of the chip is in the game's memory, and in gChip
#define RAM_AT(offset) \
    ((offset) >= sizeof(struct Sram) ? (u8*)&gPreferences + ((offset) - sizeof(struct Sram)) : (u8*)&gSram + (offset))
#define CHIP_AT(offset) ((u8*)&gChip + (offset))

static u32 IsSame(const u8* a, const u8* b, u32 size)
{
    while (size-- != 0)
    {
        if (*a++ != *b++)
            return FALSE;
    }

    return TRUE;
}

static void GetRegion(u32 id, struct ADMG_SaveRegion* region)
{
    region->section = sSaveRegions[id].section;
    region->data = CHIP_AT(sSaveRegions[id].offset);
    region->size = sSaveRegions[id].size;
}

/**
 * @brief Saves a region, together with any that couldn't be saved before
 *
 * @param id Region
 * @return u8* NULL, or the region's data when it couldn't be saved
 */
static u8* SaveRegion(u32 id)
{
    const struct SaveRegionInfo* info;
    struct ADMG_SaveRegion regions[REGION_COUNT];
    u32 count;
    u32 i;

    if (gSramCorruptFlag)
        return NULL;

    info = &sSaveRegions[id];
    if (!IsSame(RAM_AT(info->offset), CHIP_AT(info->offset), info->size))
    {
        DmaTransfer(3, RAM_AT(info->offset), CHIP_AT(info->offset), info->size, 16);
        gIsUnsaved[id] = TRUE;
    }

    count = 0;
    for (i = 0; i < REGION_COUNT; i++)
    {
        if (gIsUnsaved[i])
            GetRegion(i, &regions[count++]);
    }

    if (count == 0)
        return NULL;

    if (ADMG_NativeSaveWrite(regions, count, ADMG_SAVE_KEEP_OTHER_SECTIONS) != ADMG_SAVE_STATUS_OK)
        return gIsUnsaved[id] ? RAM_AT(info->offset) : NULL;

    for (i = 0; i < REGION_COUNT; i++)
        gIsUnsaved[i] = FALSE;

    return NULL;
}

/**
 * @brief Saves the preferences, if they changed
 */
void SavePreferences(void)
{
    SaveRegion(REGION_PREFERENCES);
}

/**
 * @brief Gives the game a region as it was last written, and fills its second copy. It comes from gChip, because reading
 * the save itself tells mods that the game is back at its last save, and they drop what they changed since
 *
 * @param id Region
 */
static void CopyRegionToRam(u32 id)
{
    const struct SaveRegionInfo* info;

    info = &sSaveRegions[id];
    DmaTransfer(3, CHIP_AT(info->offset), RAM_AT(info->offset), info->size, 16);
    if (info->copyOffset != 0)
        DmaTransfer(3, CHIP_AT(info->offset), RAM_AT(info->copyOffset), info->size, 16);
}

/**
 * @brief Loads a region. One that was never saved becomes 0xFF, as an empty chip is
 *
 * @param id Region
 * @return u32 Whether it could be loaded
 */
static u32 LoadRegion(u32 id)
{
    struct ADMG_SaveRegion region;
    u32 status;

    status = ADMG_SAVE_STATUS_OK;
    // One that couldn't be saved is newer here than in the save
    if (!gIsUnsaved[id])
    {
        GetRegion(id, &region);
        status = ADMG_NativeSaveRead(&region, 1);
        if (status == ADMG_SAVE_STATUS_EMPTY)
            BitFill(3, USHORT_MAX, region.data, region.size, 16);
    }

    CopyRegionToRam(id);
    return status == ADMG_SAVE_STATUS_OK || status == ADMG_SAVE_STATUS_EMPTY;
}

/**
 * @brief Loads the whole save. If any of it can't be read, the game gets an empty chip that it can't write to
 */
static void LoadSave(void)
{
    u32 i;

    BitFill(3, USHORT_MAX, &gSram, SRAM_SIZE, 16);
    for (i = 0; i < REGION_COUNT; i++)
    {
        if (!LoadRegion(i))
            gSramCorruptFlag = TRUE;
    }

    if (gSramCorruptFlag)
        BitFill(3, USHORT_MAX, &gSram, SRAM_SIZE, 16);
}

/**
 * @brief Erases the save
 */
void EraseSram(void)
{
    u32 i;

    // The game also comes here by itself, when it can't make sense of the chip
    if (gSramCorruptFlag && gMainGameMode != GM_ERASE_SRAM)
    {
        BitFill(3, USHORT_MAX, &gSram, SRAM_SIZE, 16);
        return;
    }

    for (i = 0; i < REGION_COUNT; i++)
        gIsUnsaved[i] = FALSE;

    // It doesn't say whether it worked, so what's saved now is read back
    ADMG_NativeSaveErase();
    LoadSave();
}

/**
 * @brief Performs an sram operation
 *
 * @param operation Operation to perform
 * @return u8* NULL, or the data that couldn't be saved
 */
u8* DoSramOperation(SramOperation operation)
{
    switch (operation)
    {
        case SRAM_OPERATION_WRITE_FILE_SCREEN_OPTIONS:
            DmaTransfer(3, &gSram.fileScreenOptions_fileA, &gSram.fileScreenOptions_fileC, sizeof(struct SaveFileScreenOptions), 16);
            return SaveRegion(REGION_OPTIONS);

        case 3: // The current file
            return SaveRegion(REGION_FILE_A + gMostRecentSaveFile);

        case SRAM_OPERATION_SAVE_MOST_RECENT_FILE:
            return SaveRegion(REGION_MOST_RECENT_FILE);

        case SRAM_OPERATION_SAVE_LANGUAGE:
            return SaveRegion(REGION_LANGUAGE);

        case SRAM_OPERATION_SAVE_SOUND_MODE:
            return SaveRegion(REGION_SOUND_MODE);

        case SRAM_OPERATION_SAVE_TIME_ATTACK:
            return SaveRegion(REGION_TIME_ATTACK);

        case SRAM_OPERATION_SAVE_RECORDED_DEMO:
            return SaveRegion(REGION_DEMO_INPUT);

        case SRAM_OPERATION_SAVE_BOOT_DEBUG_RAM:
            return SaveRegion(REGION_BOOT_DEBUG);

        case SRAM_OPERATION_SAVE_DEMO_RAM:
            return SaveRegion(REGION_DEMO_STATE);

        case SRAM_OPERATION_READ_ALL_FLASH:
            LoadSave();
            DmaTransfer(3, &gSram.fileScreenOptions_fileA, &gSram.fileScreenOptions_fileB, sizeof(struct SaveFileScreenOptions), 16);
            break;

        case SRAM_OPERATION_READ_RECENT_FILE_UNCHECKED:
            if (gSramCorruptFlag)
                BitFill(3, USHORT_MAX, &gSram.files[gMostRecentSaveFile], sizeof(struct SaveFile), 16);
            else
                CopyRegionToRam(REGION_FILE_A + gMostRecentSaveFile);
            break;

        // Writes of the second copies, which aren't saved, and a check of the chip against the copy in RAM
        default:
            break;
    }

    return NULL;
}

/**
 * @brief Saves or loads the current file. On the chip this took several frames, a part in each; here it's done at once
 *
 * @param operation 0 to save the file, 1 to save its second copy, 2 to load the file, any other to wait
 * @return u32 Whether it's done
 */
u32 unk_fbc(u8 operation)
{
    if (operation == 0)
        SaveRegion(REGION_FILE_A + gMostRecentSaveFile);
    else if (operation == 2 && !gSramCorruptFlag)
        CopyRegionToRam(REGION_FILE_A + gMostRecentSaveFile);

    gUnk_3000C20 = 0;
    return TRUE;
}
