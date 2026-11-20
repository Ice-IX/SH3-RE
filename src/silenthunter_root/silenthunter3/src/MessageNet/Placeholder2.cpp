// Placeholder2.cpp - stands for a C++ object of the original link that left no trace in
// MessageNet.dll except its Rich header entry.  The Rich header counts 9 objects of
// cl 13.10.3077 C++ (96/3077): MessageNet.obj, IDManager.obj, Message.obj,
// DefaultIDManager.obj, StdAfx.obj, three CRT objects (msvcrt.lib's EH helpers) and this
// one (MissionEngine.dll and DrawLib.dll have one such extra object each).
//
// It does supply one thing: the type descriptor of type_info (.data 0x1000a0a4, 4-byte
// aligned).  The CRT's copy (msvcrt.lib ti_inst.obj) is 16-byte aligned; a project object
// must have emitted the COMDAT first.  typeid(type_info) here emits it; the function itself
// is discarded by /OPT:REF.
#include <typeinfo>
const char *Placeholder2TypeInfoName() { return typeid(type_info).name(); }
