#include "admg_preferences.h"

#include "macros.h"

#include "constants/game_state.h"

// Build 2's addition to the save: a region of its own. A save from build 1 doesn't have it, and nothing else in that
// save changes, so a player who updates keeps everything

#define NATIVE_DATA __attribute__((section(".native_bss")))

// Which form the preferences have. Raise it when a field's meaning changes, and convert the older form when it's used
#define PREFERENCES_VERSION 1

// All 0xFF when none were saved, as the rest of an empty chip is
struct Preferences gPreferences NATIVE_DATA = {0};

/**
 * @brief The difficulty the player last chose
 *
 * @param canChooseHard Whether the menu offers Hard
 * @return u8 Difficulty
 */
u8 GetLastDifficulty(u32 canChooseHard)
{
    if (gPreferences.version != PREFERENCES_VERSION)
        return DIFF_NORMAL;

    if (gPreferences.lastDifficulty > (canChooseHard ? DIFF_HARD : DIFF_NORMAL))
        return DIFF_NORMAL;

    return gPreferences.lastDifficulty;
}

/**
 * @brief Remembers the difficulty the player chose
 *
 * @param difficulty Difficulty
 */
void SetLastDifficulty(u8 difficulty)
{
    // Every field starts at zero, so that one a later build adds is zero in this build's saves too
    if (gPreferences.version != PREFERENCES_VERSION)
        gPreferences = (struct Preferences){ .version = PREFERENCES_VERSION };

    gPreferences.lastDifficulty = difficulty;
    SavePreferences();
}
