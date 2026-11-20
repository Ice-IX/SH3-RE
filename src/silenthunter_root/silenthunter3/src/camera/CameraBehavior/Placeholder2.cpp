// Placeholder2.cpp - FITTED (not recovered source), for the from-source link only
// (re/layouts/camerabehavior_src.py); see Placeholder1.cpp.  The discarded caller of the one
// CameraManager.act phantom import (the hint/name table keeps the DLL name "CameraManager.act"
// although no import of it is left).  The callee is the hybrid's fitted phantom name.

class __declspec(dllimport) CCameraManager
{
public:
    virtual ~CCameraManager();
};

void CBPhantomCameraManager(CCameraManager *p)
{
    p->CCameraManager::~CCameraManager();
}
