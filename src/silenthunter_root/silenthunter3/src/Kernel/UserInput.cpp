// UserInput.cpp - Kernel.dll's sInput object (real file name unknown; chosen name).
//
// 0x10005cd0-0x10005e3f, between the first object (Kernel.cpp) and the lights object.  It is
// an object of its own, not the tail of the first one: sInput::Init needs the class definition,
// and the first object never saw it (its header inlines, 0x100010b0-0x10004580, contain no
// sInput member, while every other dllexport class it saw has its implicit members there).
// No data, no dynamic initializer.  EnableMouse returns false and was folded by ICF into
// sSector::InSector's slot (0x100026b0); the implicit members follow the defined ones.
#define KERNEL_NO_LIGHTS
#define KERNEL_NO_ANSWER
#include <string.h>
#include "KernelImpl.h"

// sInput::Input: OTLENG_dx.CPP (.bss 0x1007750c, inside that object's zero block)

// The engine's input state: the key table (keys[], the current and previous frame) and the
// mouse position; filled by the game, read by controllers (e.g. EnvSim's Flash debug key).  The
// mouse functions are empty in this build.
// FUNCTION: KERNEL 0x10005cd0
void sInput::Init()
{
    memset(keys, 0, sizeof(keys));
    memset(prevKeys, 0, sizeof(prevKeys));
    mouseY = 0;
    mouseX = 0;
}

bool sInput::EnableMouse(bool enable)
{
    return false;
}

// FUNCTION: KERNEL 0x10005d00
bool sInput::IsMouseEnabled()
{
    return false;
}

// FUNCTION: KERNEL 0x10005d10
void sInput::SetMouseSenzitivity(float x, float y)
{
}

// FUNCTION: KERNEL 0x10005d20 sInput::sInput
// FUNCTION: KERNEL 0x10005d30 sInput::sInput(const sInput &)
// FUNCTION: KERNEL 0x10005d80 sInput::operator=
