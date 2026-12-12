// ListNode.h - the list node by which other TUs find an SH3Collisions object (the collision controllers,
// the zones, the static objects; vftable 0x100197f4, as Debris.cpp's).   // FITTED
#ifndef SH3COL_LISTNODE_H
#define SH3COL_LISTNODE_H

#include "../Kernel/Kernel.h"

template <class T> struct TListNode : public sAutoList     // our name
{
    T *owner;                       // +0x0C
    TListNode() : sAutoList(0) { owner = 0; }
};

#endif
