/* The in-race chat (drive_chat.h) */
#include "game/viewer/drive_chat.h"

#include "game/platform/platform.h"

#include <stdbool.h>

void drive_chat(void (*screen)(void))
{
    const bool was = platform_text_input_active();
    platform_text_input(true);
    screen();
    platform_text_input(was);
}
