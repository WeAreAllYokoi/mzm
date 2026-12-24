#include "admg_native_save.h"

// What the game runs without ADMG-101: nothing is saved
// They have a file of their own so that the compiler can't build them into their callers, where ADMG-101 couldn't
// replace them

u8 ADMG_NativeSaveWrite(const struct ADMG_SaveRegion* regions, u32 count, u32 mode)
{
    return ADMG_SAVE_STATUS_ERROR;
}

u8 ADMG_NativeSaveRead(const struct ADMG_SaveRegion* regions, u32 count)
{
    return ADMG_SAVE_STATUS_EMPTY;
}

void ADMG_NativeSaveErase(void)
{
}
