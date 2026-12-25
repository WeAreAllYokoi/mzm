// SPDX-License-Identifier: 0BSD
// Copyright (C) 2026 by WeAreAllYokoi
#ifndef ADMG_NATIVE_SAVE_H
#define ADMG_NATIVE_SAVE_H

#include "types.h"

// ADMG-101's native save: the game hands over regions of its memory, and ADMG-101 keeps them in one file
// ADMG-101 replaces the three functions below when the game starts. The names, arguments and results are fixed

// The game's regions. A number belongs to its region for good, because players' saves are matched by it.
// Never reuse or renumber one; add new regions at the end. A game's own numbers go from 8 to 64: ADMG-101 treats 1 to 7
// as a Pokémon game's save blocks, which can't be missing from a save. It refuses a write that has a number above 64, and
// with it every part that's waiting to be saved
enum AdmgSaveSection {
    ADMG_SAVE_SECTION_OPTIONS = 8,
    ADMG_SAVE_SECTION_FILE_A = 9,
    ADMG_SAVE_SECTION_FILE_B = 10,
    ADMG_SAVE_SECTION_FILE_C = 11,
    ADMG_SAVE_SECTION_MOST_RECENT_FILE = 12,
    ADMG_SAVE_SECTION_LANGUAGE = 13,
    ADMG_SAVE_SECTION_SOUND_MODE = 14,
    ADMG_SAVE_SECTION_TIME_ATTACK = 15,
    ADMG_SAVE_SECTION_DEMO_INPUT = 16,
    ADMG_SAVE_SECTION_DEMO_STATE = 17,
    ADMG_SAVE_SECTION_BOOT_DEBUG = 18,
    ADMG_SAVE_SECTION_PREFERENCES = 19 // Since build 2
};

struct ADMG_SaveRegion {
    u32 section;
    void* data;
    u32 size;
};

// None of the listed regions was ever saved
#define ADMG_SAVE_STATUS_EMPTY 0
#define ADMG_SAVE_STATUS_OK 1
// There is a save, but the regions can't be read from it. Don't treat it as an empty one
#define ADMG_SAVE_STATUS_CORRUPT 2
#define ADMG_SAVE_STATUS_ERROR 0xFF

#define ADMG_SAVE_KEEP_OTHER_SECTIONS 0

// Saves the listed regions in one step and keeps the others as they were saved
u8 ADMG_NativeSaveWrite(const struct ADMG_SaveRegion* regions, u32 count, u32 mode);
// Fills the listed regions from the save. When it doesn't return ADMG_SAVE_STATUS_OK, it has changed none of them
u8 ADMG_NativeSaveRead(const struct ADMG_SaveRegion* regions, u32 count);
// Deletes everything the game saved
void ADMG_NativeSaveErase(void);

#endif /* ADMG_NATIVE_SAVE_H */
