// KeyCmd_decls.h -- extra declarations needed by KeyCmd.cpp.
#ifndef SH3COMMANDS_KEYCMD_DECLS_H
#define SH3COMMANDS_KEYCMD_DECLS_H

#include <stdio.h>
#include <string.h>

// sInput (Kernel.h): prevKeys[] at +0x004 is the previous frame, keys[] at +0x404
// the current one (both float, indexed by VK_ code).
#define SINPUT_PREV(input) ((input)->prevKeys)

// Modifier flags of a key binding (KeyCommand::mods).
#define KEYMOD_SHIFT     0x01   // 's'
#define KEYMOD_CTRL      0x02   // 'c'
#define KEYMOD_MOUSE     0x10   // 'm': only while the mouse is enabled
#define KEYMOD_NOMOUSE   0x20   // 'n': only while the mouse is disabled
#define CMDF_REPEAT      0x10000 // 'R': the command repeats while the key is held
#define MAX_KEYS_PER_COMMAND 10  // Key0..Key9

// sInput key indices of the modifier keys polled by KeyCmd::Update.
#define SINPUT_SHIFT 0x10
#define SINPUT_CTRL  0x11

#endif
