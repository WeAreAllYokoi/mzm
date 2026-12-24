#ifndef ADMG_PREFERENCES_H
#define ADMG_PREFERENCES_H

#include "types.h"

// Never make it smaller. Adding a field needs no new version: ADMG-101 fills what an older save doesn't have with zeros
struct Preferences {
    u8 version;
    u8 lastDifficulty;
    u8 padding[2];
};

extern struct Preferences gPreferences;

u8 GetLastDifficulty(u32 canChooseHard);
void SetLastDifficulty(u8 difficulty);

// In admg/sram_misc.c, which loads and saves them with the rest
void SavePreferences(void);

#endif /* ADMG_PREFERENCES_H */
