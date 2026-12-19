/* port: the text of the first start's message boxes (profile, CD or ISO, unexpected folder). Windows' message box does not wrap: a line as long as the text is, and one
 * very long line makes the window as wide as the screen; its buttons have a fixed width, so a long label is cut. So no line is longer than DIALOG_LINE_MAX characters
 * and no button label longer than DIALOG_BUTTON_MAX. No SDL: first_run_sdl3.c shows them, tests pin them. */
#ifndef TNFS_DIALOG_TEXT_H
#define TNFS_DIALOG_TEXT_H

#include <stddef.h>

enum { DIALOG_LINE_MAX = 60, DIALOG_BUTTON_MAX = 14 };

/* `text` into `out` (NUL ended, cut to `size`) with a newline where a line would pass `width` characters: at a space when there is one, inside a word (or a path) when there is not.
 * The newlines the text has stay. UTF-8 sequences are never split. Returns the length without the NUL. */
int dialog_wrap(const char *text, int width, char *out, size_t size);

/* the characters (not bytes) of a UTF-8 string */
int dialog_chars(const char *text);

/* The box text for a fatal problem with NFS_WIN.EXE (exe_tables_install's message): its first sentence (the file and where; the sizes and digests in brackets stay in the log)
 * and what to do. Cut to `size`, always ended. */
void dialog_exe_problem(const char *err, char *out, size_t size);

/* the labels (a Windows button is DIALOG_BUTTON_MAX characters at the most: the ellipsis is one) and the start window's text. Linux writes the ellipsis as three dots:
 * SDL's own X11 box, the one without zenity, has none in its font */
#define FIRST_RUN_BUTTON_CD_LINUX "CD or folder..."
#define FIRST_RUN_BUTTON_ISO_LINUX "ISO image..."
#ifdef __linux__
#define FIRST_RUN_BUTTON_CD FIRST_RUN_BUTTON_CD_LINUX
#define FIRST_RUN_BUTTON_ISO FIRST_RUN_BUTTON_ISO_LINUX
#else
#define FIRST_RUN_BUTTON_CD "CD or folder\xe2\x80\xa6"
#define FIRST_RUN_BUTTON_ISO "ISO image\xe2\x80\xa6"
#endif
#define FIRST_RUN_BUTTON_QUIT "Quit"
#define FIRST_RUN_BUTTON_AGAIN "Choose again"
#define FIRST_RUN_BUTTON_OTHER_FOLDER "Other folder"
#define FIRST_RUN_BUTTON_OTHER_IMAGE "Other image"
#define FIRST_RUN_BUTTON_ANYWAY "Use anyway"
/* usage statistics v2's question, a new install's only (port_usage_new_install), asked once the game is installed: two buttons of the same weight,
 * neither marked beforehand */
#define FIRST_RUN_USAGE_TITLE "Ready to drive!"
#define FIRST_RUN_USAGE_TEXT                                                                                          \
    "Your game is installed. Want to help make it better?\n\n"                                                       \
    "With your OK it sends usage data, linked only by a random ID: sessions, races and their settings, which "        \
    "screens and options you use, network games (never who you play with) and whether the game closed "              \
    "unexpectedly. No IP address is stored.\n\n"                                                                     \
    "You can change this in Customize Spirited Drive, Miscellaneous, Updates and statistics."
/* the box of a first start with no wizard and no Manager (Easy Setup): the line the wizard's start box carries, before the question */
#define FIRST_PLAY_COUNTS_TEXT                                                                                       \
    "The game checks for updates and sends anonymous counts\n"                                                   \
    "(version and system only). To turn this off:\n"                                                             \
    "Customize Spirited Drive, Miscellaneous, Updates and statistics.\n\n"
#define FIRST_RUN_BUTTON_YES "Yes"
#define FIRST_RUN_BUTTON_NO "No"
/* shown when no file chooser could be opened at all (what SDL said goes in the log only) */
#define FIRST_RUN_NO_CHOOSER_TEXT_LINUX                                  \
    "Your system has no file chooser this game can open.\n\n"            \
    "Install zenity with your package manager, then start again:\n"      \
    "sudo apt install zenity (Ubuntu, Mint, Zorin, elementary)\n"        \
    "sudo dnf install zenity (Fedora)\n\n"                               \
    "Or start the game from a terminal with --data and the folder that has the game's files."
#ifdef __linux__
#define FIRST_RUN_NO_CHOOSER_TEXT FIRST_RUN_NO_CHOOSER_TEXT_LINUX
#else
#define FIRST_RUN_NO_CHOOSER_TEXT "The window to choose the files could not be opened. Start the game from a terminal with --data and the folder that has the game's files."
#endif
#define FIRST_RUN_START_TEXT                                                                                         \
    "This game needs the files of your own copy of The Need for Speed Special Edition (PC, 1996).\n\n"              \
    "Choose where they are:\n"                                                                                         \
    "CD or folder: the CD, or a copy of it on your disk.\n"                                                           \
    "ISO image: an ISO image of it.\n\n"                                                                              \
    "They are copied once into this game's own folder, which takes a minute.\n\n"                              \
    "The game checks for updates and sends anonymous counts\n"                                                   \
    "(version and system only). To turn this off:\n"                                                             \
    "Customize Spirited Drive, Miscellaneous, Updates and statistics."

#endif
