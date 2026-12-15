// DrawLib.h - public interface of DrawLib.dll (2D overlay drawing: layers of
// bitmaps, primitives, text and lines rendered through an sCamera).
//
// Original header name unknown.  DrawLib.dll is built from DrawingBase.cpp,
// DrawingLayer.cpp and DrawingObjects.cpp (their __FILE__ strings are in the DLL);
// see re/archive/docs/drawlib.md.
//
// Imported by sh3.exe with __declspec(dllimport); the thunks to CDrawing* virtuals
// come only from the vtables of sh3.exe classes derived from them.  The small
// members that the DLL defines inline (GetObjectType, GetLayerType, SetMaterial,
// SetScale(c, s), GetPoints) are inline only when building the DLL
// (DRAWLIB_EXPORTS): sh3.exe calls/thunks the exported copies.
//
// Model: a CDrawing owns layers (CDrawingLayer, sorted by priority); a layer owns a list of
// objects (bitmap, primitive, text, lines), each of which may own child objects drawn after
// it.  Render(cam, x, y) walks the tree and shifts everything by (x, y).
#ifndef DRAWLIB_DRAWLIB_H
#define DRAWLIB_DRAWLIB_H

#if _MSC_VER > 1000
#pragma once
#endif

#include "DrawingBase.h"
#include "DrawingObjects.h"

#endif // DRAWLIB_DRAWLIB_H
