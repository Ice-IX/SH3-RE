// CPGwxSceneAction.cpp -- TEMPORARY (GWX-DLL compatibility): CGameSim::Action's m_818->Action(dt) through
// the instruction build_cp.py keeps at 0x4d741c (KEPT_SITES), at the original's stack depth, for GWX's
// patched SH3Collisions.act (H.sie "Collision Damages Fix", docs/community-patches/INVENTORY.md
// hsie.collision_damage).  Remove the file, KEPT_SITES and CP_SCENE_COLMGR_ACTION when our own SH3Collisions
// applies CollisionDamageFactor in ColisionableObject::HitDamage; see docs/community-patches/PLAN.md and
// docs/dll-rebuild/KERNEL_ASSESSMENT.md section 12.  Tested by src/tests/CommunityPatches/
// test_cp_gwx_sceneaction.cpp; check_cp_compat.py checks the built code.
#ifdef CP_ENABLED
#include "CPHooks.h"

#ifdef CP_GWX_COMPAT
namespace cp
{
// the kept filler in CGameSim::Action's old place: `call [eax+0x24]` at 0x4d741c, then
// `jmp cp_gwx_SceneActionBack`
extern "C" void cp_gwx_SceneActionCall();

// the return address into CGameSim::Action while SH3ColManager::Action runs (CGameSim::Action is not
// re-entered meanwhile: one slot suffices)
static void* s_sceneActionRet;

namespace gwx
{
// mgr->Action(dt) (virtual slot 9, thiscall) through the kept call, entered at EXACTLY the stack depth of
// the original call.
//
// GWX's SH3Collisions.act tests two slots relative to SH3ColManager::Action's entry esp E (cave
// [esp+0x1c0] and [esp+0x1ac], three frames further down): [E] == 0x4d741f (its return address) and
// [E-0x14] & 0xffff == 0xe8a0.  [E-0x14] is an uninitialised local of SH3ColManager::Action; it still holds
// the return address that the scene loop's last o->Action(step) (sObject::Action, entered at the same
// esp in the original) left there.  So E must equal the entry esp of the loop's calls.  The original:
// `push ebp; call [reg+24h]` at the same esp L for both: E = L-8.
//
// Stack contract.  CGameSim::Action calls this cdecl function as `push dt; push mgr; call` at esp L (the
// esp of the loop's `push dt; call`), so on entry [esp] = return (L-0xc), [esp+4] = mgr (L-8), [esp+8] =
// dt (L-4).  We pop the return address (kept in s_sceneActionRet) and mgr, leaving esp = L-4 at dt, set
// ecx = mgr, eax = its vtable (the registers of the original site) and JUMP to the kept `call [eax+24h]`:
// it pushes 0x4d741f at L-8, so E = L-8 as in the original.  The thiscall Action pops its return
// address and dt (ret 4): esp = L, and the filler's `jmp` brings us to cp_gwx_SceneActionBack, which
// restores esp = L-8 (the two argument slots the caller removes with its `add esp, 8`) and returns
// through s_sceneActionRet.  Preserved: ebx, esi, edi, ebp (Action preserves them; nothing here touches
// them); eax, ecx, edx are clobbered (cdecl allows it).  Nothing is written below L-8 on the way in.
// (The previous version jumped with a return address and dt pushed BELOW the caller's frame: E = L-0x1c,
// 0x14 deeper than the loop's, so [E-0x14] was the grandchild level's slot, not GWX's.  The version before
// that called the kept code: a crash at address 0 on the first game frame.)
__declspec(naked) void SceneActionCall(void* /*mgr*/, float /*dt*/)
{
    __asm {
        pop edx                                 // return into CGameSim::Action; esp = L-8 (mgr)
        pop ecx                                 // ecx = mgr; esp = L-4 (dt)
        mov s_sceneActionRet, edx
        mov eax, [ecx]                          // eax = the vtable, as at 0x4d7419
        jmp cp_gwx_SceneActionCall              // call [eax+24h] -> Action entered at esp L-8, [L-8] = 0x4d741f
    }
}
} // namespace gwx

// the kept filler's `jmp` after `call [eax+24h]` (Action has popped its return address and dt: esp = L)
extern "C" __declspec(naked) void cp_gwx_SceneActionBack()
{
    __asm {
        sub esp, 8                              // the caller's two argument slots (it removes them itself)
        jmp dword ptr [s_sceneActionRet]
    }
}
} // namespace cp
#endif
#endif
