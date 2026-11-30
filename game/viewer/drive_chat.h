/* port: the in-race menu's chat (a link race's). A race is driven with the window's text input off (drive_run.c: a held horn key would
 * open macOS's accent chooser), and the chat is typed: on while its screen is up, then as it was. */
#ifndef TNFS_DRIVE_CHAT_H
#define TNFS_DRIVE_CHAT_H

void drive_chat(void (*screen)(void));

#endif
