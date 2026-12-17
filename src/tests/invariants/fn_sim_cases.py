r"""fn_sim_cases.py: the functions of run_fn_sim.py (the fn_sim slice of the functions list: SH3Sim, SH3Collisions,
SimData, Multiplayer, MissionEngine, MessageNet), one entry per decorated name of a functions_list.tsv entry.

C(name, id, symbol, original address, how the address was found, **options):
  how: 'name'    the re/progress report names the original function with our decorated name;
       'retyped' the report's name differs only in the parameter types (the reconstruction retyped SSimPos ->
                 CEarthCoords, CRigidBody -> CSimUnit, ...), one function of that class and name;
       'vtable'  a virtual the reports named vfNN / by another class: the original's address is the slot of our
                 build's vtable, the vtable found in the original's data by its other (named) slots;
       'manual'  the report's vfNN with NN = our vtable slot, or the renamed member at the same place
                 (cmdr_AIShip vf30-39, unit_Airplane vf35 / vf40, CArmorInfo::GetArmor, ComputeCenter); the run
                 itself confirms the pairing (an unrelated function would not compare equal).
options: args / ecx (emucheck value classes), cases, seed, ret, ftol, follow, pops, max_insns, overlays, bounds
(fn_bounds: set in fn_sim_bounds_*.py).
"""
import struct


IN = 'inlined in 1.4b (no function of its own there): runs, followed on our side, inside this caller'


def C(name, fid, sym, ova, how, **kw):
    d = {'name': name, 'id': fid, 'sym': sym, 'ova': ova, 'how': how,
         'image': {'SH3Sim': 'sh3sim', 'SH3Collisions': 'sh3collisions', 'SimData': 'simdata',
                   'Multiplayer': 'multiplayer', 'MissionEngine': 'missionengine',
                   'MessageNet': 'messagenet'}[fid.split('!')[0]]}
    d.update(kw)
    return d


CASES = [
    C('SimWrap', 'SH3Sim!SimWrap', '?SimWrap@@YAXPAMMM@Z', 0x10008420, 'name'),
    C('TransformPoint', 'SH3Collisions!TransformPoint', '?TransformPoint@@YAXPAM00@Z', 0x100016a0, 'name'),
    C('SimRandom', 'SH3Sim!SimRandom', '?SimRandom@@YAMMM@Z', 0x1000e8a0, 'name'),
    C('RandomRange', 'SH3Collisions!RandomRange', '?RandomRange@@YAMMM@Z', 0x10001160, 'name'),
    C('SimApproach', 'SH3Sim!SimApproach', '?SimApproach@@YA_NPAMMMM@Z', 0x100084c0, 'name'),
    C('SimClampAngle', 'SH3Sim!SimClampAngle', '?SimClampAngle@@YAMMMM@Z', 0x10015640, 'name'),
    C('CCellGrid::Locate', 'SH3Collisions!CCellGrid::Locate', '?Locate@CCellGrid@@QAEXPAMPAH1@Z', 0x10013540, 'name'),
    C('SimMulM3', 'SH3Sim!SimMulM3', '?SimMulM3@@YAXPAMAAUSSimMat3@@0@Z', 0x10006520, 'name'),
    C('SimNetDue', 'SH3Sim!SimNetDue', '?SimNetDue@@YG_NPAVCSimMsg@@M@Z', 0x1002cda0, 'name'),
    C('sAmmoDamageInfo::Randomize', 'SH3Collisions!sAmmoDamageInfo::Randomize', '?Randomize@sAmmoDamageInfo@@UAEXXZ', 0x10001390, 'name'),
    C('SphereObjectHit', 'SH3Collisions!SphereObjectHit', '?SphereObjectHit@@YAPAUsObject@@PAU1@PAMM111I@Z', 0x1000ad80, 'name'),
    C('CSimController::SimWrapPos', 'SH3Sim!CSimController::SimWrapPos', '?SimWrapPos@CSimController@@SAXPAVCEarthCoords@@@Z', 0x10002060, 'retyped'),
    C('obj_Turret::TurnPitch', 'SH3Sim!obj_Turret::TurnPitch', '?TurnPitch@obj_Turret@@QAEXM@Z', 0x10014ff0, 'name'),
    C('SAirWing::Act', 'SH3Sim!SAirWing::Act', '?Act@SAirWing@@QAEXPAVunit_Ship@@MM@Z', 0x10007a00, 'name'),
    C('CEarthCoords::NormalizeCoords', 'SimData!CEarthCoords::NormalizeCoords', '?NormalizeCoords@CEarthCoords@@QAEXXZ', 0x100018a0, 'name'),
    C('ME:CEarthCoords::NormalizeCoords', 'MissionEngine!CEarthCoords::NormalizeCoords', '?NormalizeCoords@CEarthCoords@@QAEXXZ', 0x10001110, 'name'),
    C('ColisionableObject::HitDamage', 'SH3Collisions!ColisionableObject::HitDamage', '?HitDamage@ColisionableObject@@QAEMPAUsRuntimeInstance@@0PAUSRayHit@@H@Z', 0x10003600, 'name'),
    C('RayHit', 'SH3Collisions!RayHit', '?RayHit@@YAHPAUsObject@@IPAPAUCZoneState@@PAM@Z', 0x1000ab20, 'name'),
    C('CSimController::FromScene', 'SH3Sim!CSimController::FromScene', '?FromScene@CSimController@@QAEXPAVCEarthCoords@@PAM@Z', 0x10001270, 'retyped'),
    C('obj_Turret::TurnYaw', 'SH3Sim!obj_Turret::TurnYaw', '?TurnYaw@obj_Turret@@QAEXM@Z', 0x10014fa0, 'name'),
    C('SimAIShipNearest', 'SH3Sim!SimAIShipNearest', '?SimAIShipNearest@@YAPAVcmdr_AIShip@@PAUSSimAutoList@@PAM1M@Z', 0x1001aa60, 'name', new_regs={'edx': 'eax'}),
    C('MsgNet::CMessenger::Dequeue', 'MessageNet!MsgNet::CMessenger::Dequeue', '?Dequeue@CMessenger@MsgNet@@IAE?AViterator@?$list@PAVIMessage@MsgNet@@V?$allocator@PAVIMessage@MsgNet@@@std@@@std@@V345@@Z', 0x10003e60, 'name'),
    C('ColisionableObject::ApplyDamage', 'SH3Collisions!ColisionableObject::ApplyDamage', '?ApplyDamage@ColisionableObject@@QAEHPAUsRuntimeInstance@@0PAUSRayHit@@_N@Z', 0x10003d60, 'name',
      fields=[('ecx', 0x180, struct.pack('<I', 0x31000000)),
              ('abs', 0x31000008, struct.pack('<II', 0x31000100, 0x31000104))],
      note='one hit listener (this+0x180: the vector at +4)'),
    C('ColisionableObject::GetArmor', 'SH3Collisions!ColisionableObject::GetArmor', '?GetArmor@ColisionableObject@@QAEMPAVCZone@@PAVCZoneType@@@Z', 0x100018f0, 'manual'),
    C('ColisionableObject::ZoneDamage', 'SH3Collisions!ColisionableObject::ZoneDamage', '?ZoneDamage@ColisionableObject@@QAEMPAUsRuntimeInstance@@PAUSRayHit@@PAUsObject@@H@Z', 0x10002bd0, 'name'),
    C('CZonesCtrl::FindNearest', 'SH3Collisions!CZonesCtrl::FindNearest', '?FindNearest@CZonesCtrl@@QAEPAV1@PAMM0PAHIPAUsObject@@@Z', 0x1000ff30, 'name'),
    C('DamageEffects::StartEffect', 'SH3Collisions!DamageEffects::StartEffect', '?StartEffect@DamageEffects@@QAEXPAUCZoneState@@PAM@Z', 0x10006480, 'name'),
    C('IsSubmerged', 'SH3Collisions!IsSubmerged', '?IsSubmerged@@YA_NPAUsObject@@I@Z', 0x10015910, 'name'),
    C('SweptSphere', 'SH3Collisions!SweptSphere', '?SweptSphere@@YAMPAM0000@Z', 0x100157b0, 'name'),
    C('amun_Torpedo::Explode', 'SH3Sim!amun_Torpedo::Explode', '?Explode@amun_Torpedo@@QAEXPAM@Z', 0x10021ab0, 'name', new_regs={'eax': 'arg1'}, new_args=[0], ignore_esp=True),
    C('cmdr_AIFight::Engage', 'SH3Sim!cmdr_AIFight::Engage', '?Engage@cmdr_AIFight@@QAE_NPAMMM@Z', 0x10018af0, 'name'),
    C('CSimUnit::GetWetArea', 'SH3Sim!CSimUnit::GetWetArea', '?GetWetArea@CSimUnit@@UAEMPAMMM@Z', 0x100313f0, 'name'),
    C('CSimUnitBase::Message', 'SH3Sim!CSimUnitBase::Message', '?Message@CSimUnitBase@@UAEHHII@Z', 0x10031170, 'name'),
    C('SAirWing::Attach', 'SH3Sim!SAirWing::Attach', '?Attach@SAirWing@@QAEXPAVunit_Ship@@HH@Z', 0x10006f40, 'name', new_args_prepend=('edi',), ignore_esp=True, follow=[(0x1002e570, '??0CSimAttached@@QAE@PAUsObject@@PAPAV0@0H@Z')]),
    C('SimAIShipDir', 'SH3Sim!SimAIShipDir', '?SimAIShipDir@@YAXPAVcmdr_AIShip@@PAM@Z', 0x1001be30, 'name'),
    C('SimLightSweep', 'SH3Sim!SimLightSweep', '?SimLightSweep@@YGXPAVwpn_Searchlight@@PAMMM@Z', 0x10011160, 'name'),
    C('SimMadV', 'SH3Sim!SimMadV', '?SimMadV@@YAXPAMPBM1M@Z', 0x10004300, 'name'),
    C('SimPosIn', 'SH3Sim!SimPosIn', '?SimPosIn@@YAXPAMPAUsObject@@10@Z', 0x10002b60, 'name'),
    C('SSub41C::Blow', 'SH3Sim!SSub41C::Blow', '?Blow@SSub41C@@QAE_NPAVunit_Submarine@@MMM@Z', 0x1000a690, 'name', new_regs={'ecx': 'edx', 'edx': 'ecx'}),
    C('wpn_SubTorpedoSys::LoadTube', 'SH3Sim!wpn_SubTorpedoSys::LoadTube', '?LoadTube@wpn_SubTorpedoSys@@QAEXPAUSTorpTube@@PAVamun_Torpedo@@@Z', 0x10012830, 'name'),
    C('CUnitGroup::PivotAroundLeader', 'SimData!CUnitGroup::PivotAroundLeader', '?PivotAroundLeader@CUnitGroup@@QAEXM@Z', 0x100186e0, 'name'),
    C('ME:CEarthCoords::OffsetWithMeters', 'MissionEngine!CEarthCoords::OffsetWithMeters', '?OffsetWithMeters@CEarthCoords@@QAEXNNM@Z', 0x10001190, 'name'),
    C('CMissionEngine::EvolveRandomGroup', 'MissionEngine!CMissionEngine::EvolveRandomGroup', '?EvolveRandomGroup@CMissionEngine@@AAEXPAVCRandomUnitGroup@@N@Z', 0x10001a90, 'name'),
    C('CCollisionFx::Launch', 'SH3Collisions!CCollisionFx::Launch', '?Launch@CCollisionFx@@QAEPAUsObject@@HPAY02M@Z', 0x10009950, 'name',
      args='i:0:4', note='effect 0-4 (its callers pass 0-2; a negative one indexes s_pEffects backwards on both)'),
    C('CExplossive::Explode', 'SH3Collisions!CExplossive::Explode', '?Explode@CExplossive@@QAE_NPAUsObject@@@Z', 0x10008290, 'name'),
    C('DamageEffects::Explode', 'SH3Collisions!DamageEffects::Explode', '?Explode@DamageEffects@@QAEXPAVCZone@@@Z', 0x100054b0, 'retyped'),
    C('DamageEffects::Sink', 'SH3Collisions!DamageEffects::Sink', '?Sink@DamageEffects@@QAE_NPAMPAVCZonesCtrl@@@Z', 0x10005780, 'retyped'),
    C('RestrictMovement::Push', 'SH3Collisions!RestrictMovement::Push', '?Push@RestrictMovement@@QAEXPAM@Z', 0x10008c40, 'name'),
    C('SphereOverlap', 'SH3Collisions!SphereOverlap', '?SphereOverlap@@YAMPAM00000@Z', 0x1000a550, 'name'),
    C('amun_DepthCharge::Update', 'SH3Sim!amun_DepthCharge::Update', '?Update@amun_DepthCharge@@UAEXM@Z', 0x1001f970, 'name'),
    C('amun_Torpedo::Init', 'SH3Sim!amun_Torpedo::Init', '?Init@amun_Torpedo@@UAEHXZ', 0x10021d80, 'name'),
    C('cmdr_AIUnit::NextWaypoint', 'SH3Sim!cmdr_AIUnit::NextWaypoint', '?NextWaypoint@cmdr_AIUnit@@QAEXXZ', 0x1001e4a0, 'name'),
    C('cmdr_AIUnit::Update', 'SH3Sim!cmdr_AIUnit::Update', '?Update@cmdr_AIUnit@@UAEXM@Z', 0x1001e5a0, 'name'),
    C('CSimController::FromSceneScaled', 'SH3Sim!CSimController::FromSceneScaled', '?FromSceneScaled@CSimController@@QAEXPAVCEarthCoords@@PAM@Z', 0x10001300, 'retyped'),
    C('CSimHydroNet::Action', 'SH3Sim!CSimHydroNet::Action', '?Action@CSimHydroNet@@UAEXM@Z', 0x10027720, 'name'),
    C('CSimUnit::Init', 'SH3Sim!CSimUnit::Init', '?Init@CSimUnit@@UAEHXZ', 0x10031270, 'name'),
    C('CSimUnit::SetBox', 'SH3Sim!CSimUnit::SetBox', '?SetBox@CSimUnit@@QAEXPAM@Z', 0x100312f0, 'name'),
    C('obj_Hydro::ComputeForces', 'SH3Sim!obj_Hydro::ComputeForces', '?ComputeForces@obj_Hydro@@UAEXM@Z', 0x10005b00, 'vtable',
      fields=[('ecx', 0x294, struct.pack('<I', 2)), ('ecx', 0x29c, struct.pack('<I', 2))],
      note='2 hydro points (m_nPoints), 2 flooding parts (m_nWet)'),
    C('obj_Hydro::Init', 'SH3Sim!obj_Hydro::Init', '?Init@obj_Hydro@@UAEHXZ', 0x100051e0, 'name'),
    C('obj_Turret::Init', 'SH3Sim!obj_Turret::Init', '?Init@obj_Turret@@UAEHXZ', 0x100144b0, 'name'),
    C('obj_Turret::Update', 'SH3Sim!obj_Turret::Update', '?Update@obj_Turret@@UAEXM@Z', 0x100152c0, 'name'),
    C('SimAIShipCenter', 'SH3Sim!SimAIShipCenter', '?SimAIShipCenter@@YAXPAVcmdr_AIShip@@PAM@Z', 0x1001bd40, 'name'),
    C('SimAIShipKeep', 'SH3Sim!SimAIShipKeep', '?SimAIShipKeep@@YGMPAVcmdr_AIShip@@0PAM11@Z', 0x1001c6b0, 'name'),
    C('SimRound', 'SH3Sim!SimRound', '?SimRound@@YAMM@Z', 0x10001f90, 'name'),
    C('SimSerPos', 'SH3Sim!SimSerPos', '?SimSerPos@@YAXPAUCMsgStream@MsgNet@@PAVCSimNetCtl@@PAM_N@Z', 0x1002ce60, 'name'),
    C('SimTdcIntercept', 'SH3Sim!SimTdcIntercept', '?SimTdcIntercept@@YAMPAMMMMMM@Z', 0x10013050, 'name'),
    C('SShip300::Init', 'SH3Sim!SShip300::Init', '?Init@SShip300@@QAEXPAVunit_Ship@@@Z', 0x100070b0, 'name'),
    C('SSub41C::Flood', 'SH3Sim!SSub41C::Flood', '?Flood@SSub41C@@QAE_NPAVunit_Submarine@@MM@Z', 0x1000a7d0, 'name'),
    C('SSub41C::Pump', 'SH3Sim!SSub41C::Pump', '?Pump@SSub41C@@QAE_NPAVunit_Submarine@@MM@Z', 0x1000a770, 'name'),
    C('unit_Ship::DrawDebugText', 'SH3Sim!unit_Ship::DrawDebugText', '?DrawDebugText@unit_Ship@@UAEXPAUsCamera@@HHPAD@Z', 0x100081a0, 'vtable'),
    C('unit_Ship::Init', 'SH3Sim!unit_Ship::Init', '?Init@unit_Ship@@UAEHXZ', 0x10007450, 'name'),
    C('wpn_Cannon::Shoot', 'SH3Sim!wpn_Cannon::Shoot', '?Shoot@wpn_Cannon@@QAEPAVCSimAmmo@@HHPAMM_N@Z', 0x1000dd10, 'name', new_args_prepend=('edi',), ignore_esp=True),
    C('CMission::AddUnitsToGroupFromRandomEntry', 'SimData!CMission::AddUnitsToGroupFromRandomEntry', '?AddUnitsToGroupFromRandomEntry@CMission@@AAEHPAVCRandomUnitGroup@@PAVCRandomUnit@@PAVCUnitGroup@@JJPAVCUnitNamesList@@3_N4@Z', 0x1000a1b0, 'name'),
    C('CUnitGroup::ArrangeGroupUnits', 'SimData!CUnitGroup::ArrangeGroupUnits', '?ArrangeGroupUnits@CUnitGroup@@QAEXAAVCUnitNamesList@@0HH@Z', 0x10018ed0, 'name',
      args='p,p,i:1:3,i:20:200',
      fields=[('ecx', 0x1c, struct.pack('<I', 0)), ('ecx', 0x2c, struct.pack('<I', 3)),     # m_nCategory, m_units: 3
              ('arg0', 0x10, struct.pack('<I', 2)), ('arg1', 0x10, struct.pack('<I', 3))],      # special 2, convoy 3
      note='category %d, 3 units, 2 special and 3 convoy names, 1-3 columns' % 0),
    C('ME:CEarthCoords::AngleTo', 'MissionEngine!CEarthCoords::AngleTo', '?AngleTo@CEarthCoords@@QAEMAAV1@@Z', 0x100011c0, 'name'),
    C('CMissionEngine::AdvanceTime', 'MissionEngine!CMissionEngine::AdvanceTime', '?AdvanceTime@CMissionEngine@@AAEXN@Z', 0x10001240, 'name'),
    C('CMissionEngine::DoInitialEvolve', 'MissionEngine!CMissionEngine::DoInitialEvolve', '?DoInitialEvolve@CMissionEngine@@QAEXXZ', 0x10001db0, 'name',
      fields=[('ecx', 8, struct.pack('<I', 0x31000000)),                  # m_pMission
              ('abs', 0x310027a4, struct.pack('<I', 1)),                   # m_groups: 1
              ('abs', 0x310027b4, struct.pack('<I', 2)),                   # m_units: 2
              ('abs', 0x310027c4, struct.pack('<I', 1))],                  # m_randomGroups: 1
      note='a mission of 2 units, 1 group, 1 random group (generated elements)'),
    C('HeadingDiff', 'MissionEngine!HeadingDiff', '?HeadingDiff@@YAMMM@Z', 0x100010e0, 'name'),
    C('RandomInt', 'MissionEngine!RandomInt', '?RandomInt@@YAHH@Z', 0x100010b0, 'name'),
    C('CGSLinkHandler::GetName', 'Multiplayer!CGSLinkHandler::GetName', '?GetName@CGSLinkHandler@@QAEPBDG@Z', 0x10043be0, 'name'),
    C('CPageNetSession::Poll', 'Multiplayer!CPageNetSession::Poll', '?Poll@CPageNetSession@@UAEXH@Z', 0x1000ed30, 'name'),
    C('CCellGrid::CCellGrid', 'SH3Collisions!CCellGrid::CCellGrid', '??0CCellGrid@@QAE@PAUsObject@@M@Z', 0x100143a0, 'name'),
    C('CCollisionFx::Update', 'SH3Collisions!CCollisionFx::Update', '?Update@CCollisionFx@@QAEXM@Z', 0x100098f0, 'name'),
    C('ColisionableObject::AddBreak', 'SH3Collisions!ColisionableObject::AddBreak', '?AddBreak@ColisionableObject@@QAEXPAM@Z', 0x10003230, 'name'),
    C('ColisionableObject::Break', 'SH3Collisions!ColisionableObject::Break', '?Break@ColisionableObject@@QAEXPAM@Z', 0x10001e70, 'name'),
    C('ColisionableObject::CanBreak', 'SH3Collisions!ColisionableObject::CanBreak', '?CanBreak@ColisionableObject@@QAE_NPAUsRuntimeInstance@@PAMM@Z', 0x10001c80, 'name'),
    C('ColisionableObject::CrashDamage', 'SH3Collisions!ColisionableObject::CrashDamage', '?CrashDamage@ColisionableObject@@QAEMPAUsObject@@M@Z', 0x10002e70, 'name'),
    C('ColisionableObject::Start', 'SH3Collisions!ColisionableObject::Start', '?Start@ColisionableObject@@QAE_NXZ', 0x10002730, 'name'),
    C('CollidePair', 'SH3Collisions!CollidePair', '?CollidePair@@YA_NPAVColisionableObject@@0PAUSColPair@@@Z', 0x1000b630, 'name'),
    C('CSphereZone::Contains', 'SH3Collisions!CSphereZone::Contains', '?Contains@CSphereZone@@QAE_NPAM@Z', 0x100022f0, 'name'),
    C('CStaticObject::BuildGrid', 'SH3Collisions!CStaticObject::BuildGrid', '?BuildGrid@CStaticObject@@QAEXXZ', 0x10014830, 'name'),
    C('CTerrainCollider::Collide', 'SH3Collisions!CTerrainCollider::Collide', '?Collide@CTerrainCollider@@QAE_NXZ', 0x10014bf0, 'name'),
    C('CZonesPropsData::CZonesPropsData', 'SH3Collisions!CZonesPropsData::CZonesPropsData', '??0CZonesPropsData@@QAE@PAPAUsRuntimeInstance@@I@Z', 0x100115c0, 'name'),
    C('CZonesPropsData::SaveConfig', 'SH3Collisions!CZonesPropsData::SaveConfig', '?SaveConfig@CZonesPropsData@@QAEXXZ', 0x10010b80, 'name',
      fields=[('ecx', 0x1c, struct.pack('<I', 0x31000000)),
              ('abs', 0x3100002c, struct.pack('<HHI', 1, 0, 0x31000100)),     # m_nTypes 1, m_pTypes
              ('abs', 0x3100003c, struct.pack('<I', 2)),                       # m_nCargo 2
              ('abs', 0x3100012c, struct.pack('<iiiI', -1, 0, -1, 0x31000200)),  # no category, cargo 0, effects
              ('abs', 0x31000204, struct.pack('<II', 0x31000300, 0x31000300))],  # (no effects)
      note='one zone type (no category, no effects), two cargo types'),
    C('CZoneState::Update', 'SH3Collisions!CZoneState::Update', '?Update@CZoneState@@QAEXMPAM@Z', 0x10007610, 'name'),
    C('DamageEffects::Flood', 'SH3Collisions!DamageEffects::Flood', '?Flood@DamageEffects@@QAEHM@Z', 0x10006870, 'name'),
    C('Debris::Start', 'SH3Collisions!Debris::Start', '?Start@Debris@@QAEXXZ', 0x10007b40, 'name'),
    C('ImpulseBetween', 'SH3Collisions!ImpulseBetween', '?ImpulseBetween@@YAXPAVCSimUnit@@0MPAM1PAUSColPair@@@Z', 0x1000b400, 'retyped'),
    C('ImpulseOnSurface', 'SH3Collisions!ImpulseOnSurface', '?ImpulseOnSurface@@YAXPAVCSimUnit@@MPAM1@Z', 0x1000b250, 'retyped'),
    C('LinePlane', 'SH3Collisions!LinePlane', '?LinePlane@@YAMPAM000@Z', 0x1000a6b0, 'name'),
    C('RayBoxExit', 'SH3Collisions!RayBoxExit', '?RayBoxExit@@YAMPAM00M0@Z', 0x10013360, 'name'),
    C('RotateVector', 'SH3Collisions!RotateVector', '?RotateVector@@YAXPAM00@Z', 0x10008aa0, 'name'),
    C('ScaleVector', 'SH3Collisions!ScaleVector', '?ScaleVector@@YAXPAM0M@Z', 0x10001700, 'name'),
    C('SphereHit', 'SH3Collisions!SphereHit', '?SphereHit@@YAPAUsObject@@PAVColisionableObject@@PAVCStaticObject@@PAM22@Z', 0x1000a260, 'retyped'),
    C('SZoneNet::Apply', 'SH3Collisions!SZoneNet::Apply', '?Apply@SZoneNet@@QAEXPAUCZoneState@@@Z', 0x10005380, 'name'),
    C('TerrainCell', 'SH3Collisions!TerrainCell', '?TerrainCell@@YAXNNPAH0PAI1PAM2@Z', 0x1000a8d0, 'name'),
    C('TerrainLocate', 'SH3Collisions!TerrainLocate', '?TerrainLocate@@YAIMMMMPAH0PAI100PAM2@Z', 0x1000aa00, 'name'),
    C('VectorLerp', 'SH3Collisions!VectorLerp', '?VectorLerp@@YAXAAY02M00M@Z', 0x100092a0, 'name'),
    C('amun_DepthCharge::Init', 'SH3Sim!amun_DepthCharge::Init', '?Init@amun_DepthCharge@@UAEHXZ', 0x1001f7f0, 'name'),
    C('CAIShipGroup::Merge', 'SH3Sim!CAIShipGroup::Merge', '?Merge@CAIShipGroup@@QAEXPAVCAIPoint@@@Z', 0x10019130, 'name'),
    C('CAIShipGroup::Update', 'SH3Sim!CAIShipGroup::Update', '?Update@CAIShipGroup@@QAE_NM@Z', 0x10019210, 'name'),
    C('cmdr_AIFight::Message', 'SH3Sim!cmdr_AIFight::Message', '?Message@cmdr_AIFight@@UAEHHII@Z', 0x10016ca0, 'name'),
    C('cmdr_AIFight::Scan', 'SH3Sim!cmdr_AIFight::Scan', '?Scan@cmdr_AIFight@@UAEXM@Z', 0x10017a30, 'vtable'),
    C('cmdr_AIShip::Init', 'SH3Sim!cmdr_AIShip::Init', '?Init@cmdr_AIShip@@UAEHXZ', 0x10019740, 'name'),
    C('CSimController::ToScene', 'SH3Sim!CSimController::ToScene', '?ToScene@CSimController@@QAEXPAMPAVCEarthCoords@@@Z', 0x10001230, 'retyped', new_regs={'ecx': 'edx', 'edx': 'ecx'}),
    C('CSimController::ToSceneScaled', 'SH3Sim!CSimController::ToSceneScaled', '?ToSceneScaled@CSimController@@QAEXPAMPAVCEarthCoords@@@Z', 0x100012c0, 'retyped', new_regs={'ecx': 'edx', 'edx': 'ecx'}),
    C('CSimShipNet::Action', 'SH3Sim!CSimShipNet::Action', '?Action@CSimShipNet@@UAEXM@Z', 0x100278c0, 'name'),
    C('CSimUnit::GetLight', 'SH3Sim!CSimUnit::GetLight', '?GetLight@CSimUnit@@UAEMPAM@Z', 0x100314c0, 'name'),
    C('CSimUnitBase::Init', 'SH3Sim!CSimUnitBase::Init', '?Init@CSimUnitBase@@UAEHXZ', 0x10030ae0, 'name'),
    C('CSimUnitBase::Update', 'SH3Sim!CSimUnitBase::Update', '?Update@CSimUnitBase@@UAEXM@Z', 0x10030b50, 'name'),
    C('CSimUnitNet::Action', 'SH3Sim!CSimUnitNet::Action', '?Action@CSimUnitNet@@UAEXM@Z', 0x100271e0, 'name'),
    C('CSimUnitNet::OnNetMessage', 'SH3Sim!CSimUnitNet::OnNetMessage', '?OnNetMessage@CSimUnitNet@@UAEHPAVCSimMsg@@@Z', 0x10027400, 'name'),
    C('obj_Hydro::DrawDebugText', 'SH3Sim!obj_Hydro::DrawDebugText', '?DrawDebugText@obj_Hydro@@UAEXPAUsCamera@@HHPAD@Z', 0x100063c0, 'vtable'),
    C('obj_Hydro::Update', 'SH3Sim!obj_Hydro::Update', '?Update@obj_Hydro@@UAEXM@Z', 0x10005a50, 'name'),
    C('SimAIShipAttack', 'SH3Sim!SimAIShipAttack', '?SimAIShipAttack@@YGXPAVcmdr_AIShip@@PAVCAIPoint@@PAM22M@Z', 0x1001bfa0, 'name'),
    C('SimAIShipFollow', 'SH3Sim!SimAIShipFollow', '?SimAIShipFollow@@YAXPAVcmdr_AIShip@@PAM1@Z', 0x1001c930, 'name', new_regs={'edx': 'ecx', 'ecx': 'edx'}),
    C('SimAIShipStation', 'SH3Sim!SimAIShipStation', '?SimAIShipStation@@YGXPAVcmdr_AIShip@@PAVCAIPoint@@PAM2M@Z', 0x1001bea0, 'name'),
    C('SimAngDist2', 'SH3Sim!SimAngDist2', '?SimAngDist2@@YAMMM@Z', 0x1000e8f0, 'name'),
    C('SimRsqrt', 'SH3Sim!SimRsqrt', '?SimRsqrt@@YAMM@Z', 0x10004330, 'name'),
    C('SimTdcSolve', 'SH3Sim!SimTdcSolve', '?SimTdcSolve@@YAXPAMPAVwpn_SubTorpedoSys@@00@Z', 0x10013180, 'name'),
    C('SimXformPt', 'SH3Sim!SimXformPt', '?SimXformPt@@YAXPAUTransform3D@@PAM1@Z', 0x10002c10, 'name'),
    C('SSimCfgLoader::SSimCfgLoader', 'SH3Sim!SSimCfgLoader::SSimCfgLoader', '??0SSimCfgLoader@@QAE@XZ', 0x10002210, 'name'),
    C('STorpSteer::STorpSteer', 'SH3Sim!STorpSteer::STorpSteer', '??0STorpSteer@@QAE@H@Z', 0x10021010, 'name'),
    C('unit_Ship::ComputeForces', 'SH3Sim!unit_Ship::ComputeForces', '?ComputeForces@unit_Ship@@UAEXM@Z', 0x10008070, 'vtable'),
    C('unit_Ship::GetNoise', 'SH3Sim!unit_Ship::GetNoise', '?GetNoise@unit_Ship@@UAEMXZ', 0x100072f0, 'vtable'),
    C('unit_Submarine::DepthCtl', 'SH3Sim!unit_Submarine::DepthCtl', '?DepthCtl@unit_Submarine@@QAEXM@Z', 0x1000a8d0, 'name'),
    C('unit_Submarine::Vent', 'SH3Sim!unit_Submarine::Vent', '?Vent@unit_Submarine@@QAEMPAUSSub41C@@MM@Z', 0x1000a830, 'name', new_regs={'esi': 'edx'}),
    C('wpn_SubTorpedoSys::Launch', 'SH3Sim!wpn_SubTorpedoSys::Launch', '?Launch@wpn_SubTorpedoSys@@QAEXM@Z', 0x10013690, 'name',
      new_args_prepend=('ebx',), ignore_esp=True, fields=[('ebx', 0xb0, struct.pack('<I', 2))],
      note='this in ebx in 1.4b (LTCG), on the stack in ours; m_nTubes (+0xb0) 2'),
    C('wpn_SubTorpedoSys::Reload', 'SH3Sim!wpn_SubTorpedoSys::Reload', '?Reload@wpn_SubTorpedoSys@@QAEXM@Z', 0x10013360, 'name'),
    C('AddHeading', 'SimData!AddHeading', '?AddHeading@@YAMMM@Z', 0x10018280, 'name'),
    C('CUnitGroup::OffsetGroupUnitsPos', 'SimData!CUnitGroup::OffsetGroupUnitsPos', '?OffsetGroupUnitsPos@CUnitGroup@@QAEXNNM@Z', 0x10018780, 'name'),
    C('MsgNet::CIDManager::RegisterObject', 'MessageNet!MsgNet::CIDManager::RegisterObject', '?RegisterObject@CIDManager@MsgNet@@UAE?AUSIDNet@2@PAVIBaseObject@2@@Z', 0x10002aa0, 'name'),
    C('MsgNet::CMessenger::Post', 'MessageNet!MsgNet::CMessenger::Post', '?Post@CMessenger@MsgNet@@UAE_NPAVIMessage@2@MI@Z', 0x10004a90, 'name'),
    C('CMissionEngine::GetInGameTime', 'MissionEngine!CMissionEngine::GetInGameTime', '?GetInGameTime@CMissionEngine@@AAENJJJJNAA_N00@Z', 0x10001320, 'name'),
    C('CClient::GetTime', 'Multiplayer!CClient::GetTime', '?GetTime@CClient@@UAEMXZ', 0x10001400, 'name'),
    C('CLobbyRemote::Action', 'Multiplayer!CLobbyRemote::Action', '?Action@CLobbyRemote@@UAEXM@Z', 0x10005eb0, 'name'),
    C('CPageNetSession::OnMessage', 'Multiplayer!CPageNetSession::OnMessage', '?OnMessage@CPageNetSession@@UAE_NHH@Z', 0x1000eb40, 'name'),
    C('CReplayReader::Advance', 'Multiplayer!CReplayReader::Advance', '?Advance@CReplayReader@@UAEXM@Z', 0x1000b0b0, 'name'),
    C('CReplayReader::GetTime', 'Multiplayer!CReplayReader::GetTime', '?GetTime@CReplayReader@@UAEMXZ', 0x1000b140, 'name'),
    C('CReplayWriter::Advance', 'Multiplayer!CReplayWriter::Advance', '?Advance@CReplayWriter@@UAEXM@Z', 0x1000b840, 'name'),
    C('Master::Action', 'Multiplayer!Master::Action', '?Action@Master@@UAEXM@Z', 0x10007ee0, 'name'),
    C('NetworkMonitor::DrawBar', 'Multiplayer!NetworkMonitor::DrawBar', '?DrawBar@NetworkMonitor@@UAEXPAUsCamera@@HHIII@Z', 0x100090a0, 'name'),
    C('NetworkMonitor::DrawGraph', 'Multiplayer!NetworkMonitor::DrawGraph', '?DrawGraph@NetworkMonitor@@UAEXPAUsCamera@@PAIPAMHHIPADH_N@Z', 0x10008d90, 'name'),
    C('NetworkTester::Action', 'Multiplayer!NetworkTester::Action', '?Action@NetworkTester@@UAEXM@Z', 0x10009300, 'name'),
    C('NetworkTester::BeforeRender', 'Multiplayer!NetworkTester::BeforeRender', '?BeforeRender@NetworkTester@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', 0x1000a010, 'name'),
    C('NetworkTester::DrawBar', 'Multiplayer!NetworkTester::DrawBar', '?DrawBar@NetworkTester@@UAEXPAUsCamera@@HHIII@Z', 0x10009a50, 'name'),
    C('NetworkTester::DrawLevel', 'Multiplayer!NetworkTester::DrawLevel', '?DrawLevel@NetworkTester@@UAEXPAUsCamera@@MHI@Z', 0x100097c0, 'name'),
    C('NetworkTester::LerpColor', 'Multiplayer!NetworkTester::LerpColor', '?LerpColor@NetworkTester@@UAEIIIM@Z', 0x10009af0, 'name'),
    C('CBoxZone::Distance2', 'SH3Collisions!CBoxZone::Distance2', '?Distance2@CBoxZone@@UAEMPAM0@Z', 0x1000e910, 'name'),
    C('CBoxZone::GetCenter', 'SH3Collisions!CBoxZone::GetCenter', '?GetCenter@CBoxZone@@UAEPAMXZ', 0x1000e850, 'name'),
    C('CBoxZone::GetHalfSize', 'SH3Collisions!CBoxZone::GetHalfSize', '?GetHalfSize@CBoxZone@@UAEMH@Z', 0x1000e8b0, 'name'),
    C('CBoxZone::GetSize', 'SH3Collisions!CBoxZone::GetSize', '?GetSize@CBoxZone@@UAEXPAM@Z', 0x1000e8e0, 'name'),
    C('CBoxZone::Grow', 'SH3Collisions!CBoxZone::Grow', '?Grow@CBoxZone@@UAEXPAM@Z', 0x1000e700, 'name'),
    C('CBoxZone::SetCenter', 'SH3Collisions!CBoxZone::SetCenter', '?SetCenter@CBoxZone@@UAEXPAM@Z', 0x1000e690, 'name'),
    C('CBoxZone::SetExtents', 'SH3Collisions!CBoxZone::SetExtents', '?SetExtents@CBoxZone@@UAEXPAM@Z', 0x1000e7b0, 'name'),
    C('CBoxZone::SetHalfSize', 'SH3Collisions!CBoxZone::SetHalfSize', '?SetHalfSize@CBoxZone@@UAEXMH@Z', 0x1000e820, 'name'),
    C('CBoxZone::Translate', 'SH3Collisions!CBoxZone::Translate', '?Translate@CBoxZone@@UAEXPAM@Z', 0x1000e650, 'name'),
    C('CMoveConstraint::Clear', 'SH3Collisions!CMoveConstraint::Clear', '?Clear@CMoveConstraint@@UAEXPAM@Z', 0x100051f0, 'name'),
    C('CMoveConstraint::Constrain', 'SH3Collisions!CMoveConstraint::Constrain', '?Constrain@CMoveConstraint@@UAEXAAY02M0@Z', 0x100050b0, 'name',
      note='exact: the d < 0 branch rounds t[1], t[2] to float before to = from - t as 1.4b (FNSIM-2, restored '
           '2026-12-16, TEST_DECISIONS item 16)'),
    C('ColisionableObject::Action', 'SH3Collisions!ColisionableObject::Action', '?Action@ColisionableObject@@UAEXM@Z', 0x10003a40, 'name'),
    C('ColisionableObject::Message', 'SH3Collisions!ColisionableObject::Message', '?Message@ColisionableObject@@UAEHHII@Z', 0x10002a60, 'name'),
    C('ColisionableObject::Sink', 'SH3Collisions!ColisionableObject::Sink', '?Sink@ColisionableObject@@UAEXXZ', 0x10003100, 'name'),
    C('CShipDamageState::Action', 'SH3Collisions!CShipDamageState::Action', '?Action@CShipDamageState@@UAEXM@Z', 0x10012130, 'name', own_members=[(0x74, 4)], note='m_fCollCool (+0x74, COL-13, ours only) zero as constructed'),
    C('CShipDamageState::OnCollision', 'SH3Collisions!CShipDamageState::OnCollision', '?OnCollision@CShipDamageState@@UAE_NPAUSColPair@@@Z', 0x10012d40, 'retyped'),
    C('CSinkingEffects::Action', 'SH3Collisions!CSinkingEffects::Action', '?Action@CSinkingEffects@@UAEXM@Z', 0x10012fc0, 'name'),
    C('CSinkSweep::Message', 'SH3Collisions!CSinkSweep::Message', '?Message@CSinkSweep@@UAEHHII@Z', 0x10001ad0, 'name'),
    C('CSphereZone::Distance2', 'SH3Collisions!CSphereZone::Distance2', '?Distance2@CSphereZone@@UAEMPAM0@Z', 0x1000eb70, 'name'),
    C('CSphereZone::GetSize', 'SH3Collisions!CSphereZone::GetSize', '?GetSize@CSphereZone@@UAEXPAM@Z', 0x1000eb50, 'name'),
    C('CSphereZone::Grow', 'SH3Collisions!CSphereZone::Grow', '?Grow@CSphereZone@@UAEXPAM@Z', 0x1000ea70, 'name'),
    C('CSphereZone::Translate', 'SH3Collisions!CSphereZone::Translate', '?Translate@CSphereZone@@UAEXPAM@Z', 0x1000ea20, 'name'),
    C('CStaticObject::BeforeRender', 'SH3Collisions!CStaticObject::BeforeRender', '?BeforeRender@CStaticObject@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', 0x10013f60, 'name'),
    C('CStaticObject::Collide', 'SH3Collisions!CStaticObject::Collide', '?Collide@CStaticObject@@UAEPAUsObject@@PAM0@Z', 0x10013b00, 'name'),
    C('CStaticObject::Collide2', 'SH3Collisions!CStaticObject::Collide2', '?Collide2@CStaticObject@@UAEPAUsObject@@PAUsRayTracingParams@@@Z', 0x10013cd0, 'name'),
    C('CTerrainCollider::Action', 'SH3Collisions!CTerrainCollider::Action', '?Action@CTerrainCollider@@UAEXM@Z', 0x100153a0, 'name'),
    C('CTerrainCollider::Message', 'SH3Collisions!CTerrainCollider::Message', '?Message@CTerrainCollider@@UAEHHII@Z', 0x10015560, 'name'),
    C('CZonesMesh::RayIntersect', 'SH3Collisions!CZonesMesh::RayIntersect', '?RayIntersect@CZonesMesh@@UAEPAVCZone@@PAM0000P6A_NPAV2@@Z@Z', 0x1000efa0, 'name'),
    C('CZonesMesh::SplitBox', 'SH3Collisions!CZonesMesh::SplitBox', '?SplitBox@CZonesMesh@@UAEPAVCBoxZone@@HH@Z', 0x1000edf0, 'name'),
    C('CZonesMesh::SplitSphere', 'SH3Collisions!CZonesMesh::SplitSphere', '?SplitSphere@CZonesMesh@@UAEPAVCSphereZone@@HH@Z', 0x1000e100, 'name'),
    C('CZoneState::GetTimeToSink', 'SH3Collisions!CZoneState::GetTimeToSink', '?GetTimeToSink@CZoneState@@UAEMXZ', 0x100072d0, 'name'),
    C('CZoneState::SetDamage', 'SH3Collisions!CZoneState::SetDamage', '?SetDamage@CZoneState@@UAEMM_NHM@Z', 0x10007120, 'name'),
    C('DamageEffects::Action', 'SH3Collisions!DamageEffects::Action', '?Action@DamageEffects@@UAEXM@Z', 0x10006b30, 'name'),
    C('Debris::Action', 'SH3Collisions!Debris::Action', '?Action@Debris@@UAEXM@Z', 0x10007d40, 'name'),
    C('RestrictMovement::Action', 'SH3Collisions!RestrictMovement::Action', '?Action@RestrictMovement@@UAEXM@Z', 0x10008d90, 'name'),
    C('sAmmoDamageInfo::GetDamage', 'SH3Collisions!sAmmoDamageInfo::GetDamage', '?GetDamage@sAmmoDamageInfo@@UAEMMMH@Z', 0x10001460, 'name'),
    C('sAmmoDamageInfo::GetData', 'SH3Collisions!sAmmoDamageInfo::GetData', '?GetData@sAmmoDamageInfo@@UAEPADHPAH@Z', 0x10001100, 'name'),
    C('sAmmoDamageInfo::Load', 'SH3Collisions!sAmmoDamageInfo::Load', '?Load@sAmmoDamageInfo@@UAEHPADH@Z', 0x100010c0, 'name'),
    C('sAmmoDamageInfo::Penetrates', 'SH3Collisions!sAmmoDamageInfo::Penetrates', '?Penetrates@sAmmoDamageInfo@@UAEHPAUsObject@@PAUSRayHit@@@Z', 0x10001060, 'retyped'),
    C('ScalableParticleEffect::Action', 'SH3Collisions!ScalableParticleEffect::Action', '?Action@ScalableParticleEffect@@UAEXM@Z', 0x10009630, 'name'),
    C('SH3CollisionEffects::OnCollision', 'SH3Collisions!SH3CollisionEffects::OnCollision', '?OnCollision@SH3CollisionEffects@@UAE_NPAUSColPair@@@Z', 0x10009c60, 'retyped'),
    C('SH3CollisionEffects::OnImpact', 'SH3Collisions!SH3CollisionEffects::OnImpact', '?OnImpact@SH3CollisionEffects@@UAE_NPAUSTerrainHit@@@Z', 0x10009eb0, 'retyped'),
    C('SH3ColManager::Action', 'SH3Collisions!SH3ColManager::Action', '?Action@SH3ColManager@@UAEXM@Z', 0x1000d5a0, 'name'),
    C('SH3ColManager::Explode', 'SH3Collisions!SH3ColManager::Explode', '?Explode@SH3ColManager@@UAEXPAMMPAUsRuntimeInstance@@PAUSRayHit@@@Z', 0x1000d2a0, 'name'),
    C('SH3ColManager::RayCollide', 'SH3Collisions!SH3ColManager::RayCollide', '?RayCollide@SH3ColManager@@UAEPAUSRayHit@@PAM0MPAX@Z', 0x1000c8b0, 'name'),
    C('SH3ColManager::TerrainCollide', 'SH3Collisions!SH3ColManager::TerrainCollide', '?TerrainCollide@SH3ColManager@@UAEPAUSTerrainHit@@PAMMPAUsRayTracingParams@@@Z', 0x1000bf20, 'name'),
    C('_SimMan::Update', 'SH3Sim!_SimMan::Update', '?Update@_SimMan@@UAEXM@Z', 0x10001a10, 'name',
      fields=[('ecx', 0x60, bytes([3, 0, 0, 0])), ('ecx', 0x48, struct.pack('<I', 0x31000000))],
      max_insns=100000,
      # (pair_skip: 1.4b's loop is unrolled 4 times and compares against s_aWavesPrev's end - 0x10, ours against its
      # end: the operand alignment would pair that address with our s_fWavesTime; it is an offset into the array)
      pair_skip=(0x10040768,),
      note='m_nLights (+0x60) 3, m_pGame (+0x48) a pointer; dt generated: 1/dt rounded to float as 1.4b (0x10001bf6; FNSIM-4, restored 2026-12-16, TEST_DECISIONS item 16)'),
    C('amun_AcousticTorpedo::Init', 'SH3Sim!amun_AcousticTorpedo::Init', '?Init@amun_AcousticTorpedo@@UAEHXZ', 0x10023630, 'name'),
    C('amun_AcousticTorpedo::Steer', 'SH3Sim!amun_AcousticTorpedo::Steer', '?Steer@amun_AcousticTorpedo@@UAEXM@Z', 0x100236b0, 'vtable'),
    C('amun_Bold::Init', 'SH3Sim!amun_Bold::Init', '?Init@amun_Bold@@UAEHXZ', 0x1001ecc0, 'name'),
    C('amun_Bold::Update', 'SH3Sim!amun_Bold::Update', '?Update@amun_Bold@@UAEXM@Z', 0x1001edb0, 'name'),
    C('amun_Bomb::Update', 'SH3Sim!amun_Bomb::Update', '?Update@amun_Bomb@@UAEXM@Z', 0x1001f210, 'name'),
    C('amun_DepthCharge::Hit', 'SH3Sim!amun_DepthCharge::Hit', '?Hit@amun_DepthCharge@@UAEXPAUSRayHit@@@Z', 0x10020080, 'retyped'),
    C('amun_FaTorpedo::Set128', 'SH3Sim!amun_FaTorpedo::Set128', '?Set128@amun_FaTorpedo@@UAEXM@Z', 0x10020dc0, 'name'),
    C('amun_FaTorpedo::Set12C', 'SH3Sim!amun_FaTorpedo::Set12C', '?Set12C@amun_FaTorpedo@@UAEXM@Z', 0x100234d0, 'name'),
    C('amun_LuTorpedo::Init', 'SH3Sim!amun_LuTorpedo::Init', '?Init@amun_LuTorpedo@@UAEHXZ', 0x10023040, 'name'),
    C('amun_LuTorpedo::Steer', 'SH3Sim!amun_LuTorpedo::Steer', '?Steer@amun_LuTorpedo@@UAEXM@Z', 0x100231a0, 'vtable'),
    C('amun_Shell::Init', 'SH3Sim!amun_Shell::Init', '?Init@amun_Shell@@UAEHXZ', 0x10020670, 'name'),
    C('amun_Shell::Update', 'SH3Sim!amun_Shell::Update', '?Update@amun_Shell@@UAEXM@Z', 0x100206f0, 'name'),
    C('amun_Torpedo::Hit', 'SH3Sim!amun_Torpedo::Hit', '?Hit@amun_Torpedo@@UAEXPAUSRayHit@@@Z', 0x10022d80, 'retyped'),
    C('amun_Torpedo::Update', 'SH3Sim!amun_Torpedo::Update', '?Update@amun_Torpedo@@UAEXM@Z', 0x10021fc0, 'name'),
    C('cmdr_AIAirplane::CheckDamage', 'SH3Sim!cmdr_AIAirplane::CheckDamage', '?CheckDamage@cmdr_AIAirplane@@UAEXXZ', 0x10016170, 'vtable'),
    C('cmdr_AIAirplane::Navigate', 'SH3Sim!cmdr_AIAirplane::Navigate', '?Navigate@cmdr_AIAirplane@@UAEXM@Z', 0x10015a00, 'vtable'),
    C('cmdr_AIFight::CountDownTimer', 'SH3Sim!cmdr_AIFight::CountDownTimer', '?CountDownTimer@cmdr_AIFight@@UAEXM@Z', 0x10018d00, 'vtable'),
    C('cmdr_AIFight::FireControl', 'SH3Sim!cmdr_AIFight::FireControl', '?FireControl@cmdr_AIFight@@UAEXXZ', 0x10018170, 'vtable',
      fields=[('ecx', 0xf0, struct.pack('<I', 0)),                         # m_pUnits: none
              ('ecx', 0xd8, struct.pack('<I', 0x31000000)),                # m_pArmament
              ('ecx', 0xe8, struct.pack('<I', 0x31000200)),                # m_pContacts: one point
              ('abs', 0x31000004, struct.pack('<I', 0x31000100)),          # m_pWeapons: one weapon
              ('abs', 0x31000104, struct.pack('<I', 0)),
              ('abs', 0x31000204, struct.pack('<I', 0))],
      note='no units, one weapon, one aim point (generated lists run endless)'),
    C('cmdr_AIFight::ShareContact', 'SH3Sim!cmdr_AIFight::ShareContact', '?ShareContact@cmdr_AIFight@@UAEXXZ', 0x10017e80, 'vtable'),
    C('cmdr_AIHumanSub::Init', 'SH3Sim!cmdr_AIHumanSub::Init', '?Init@cmdr_AIHumanSub@@UAEHXZ', 0x10018ea0, 'name'),
    C('cmdr_AIShip::AvoidCollisions', 'SH3Sim!cmdr_AIShip::AvoidCollisions', '?AvoidCollisions@cmdr_AIShip@@UAEXXZ', 0x1001d110, 'manual',
      timeout_ok='the list of nearby units (the scene\'s vf 0x44, a stub returning generated memory) can be cyclic: '
                 'its loop (1.4b 0x1001d7f0-0x1001d830) then never ends, on both sides alike',
      note='the terrain probe point px, pz rounded to float as 1.4b (0x1001d88e / 0x1001d8b5 / 0x1001d8d0; FNSIM-3, '
           'restored 2026-12-16, TEST_DECISIONS item 15)'),
    C('cmdr_AIShip::CheckDamage', 'SH3Sim!cmdr_AIShip::CheckDamage', '?CheckDamage@cmdr_AIShip@@UAEXXZ', 0x1001da20, 'manual',
      fields=[('ecx', 0xf8, struct.pack('<I', 0x31000000)),                # m_nShip
              ('abs', 0x31000324, struct.pack('<I', 2)),                   # its m_nRecs 2
              ('abs', 0x3100029c, struct.pack('<I', 2)),                   # its m_nWet 2
              ('ecx', 0x14c, bytes(4)), ('ecx', 0x160, bytes(4))],          # m_pOrders, m_pLedGroups: none
      note='a ship of 2 propeller records and 2 wet compartments; no orders / led groups (their delete loops '
           'end only when the stubbed destructor unlinks the head)'),
    C('cmdr_AIShip::ChooseTarget', 'SH3Sim!cmdr_AIShip::ChooseTarget', '?ChooseTarget@cmdr_AIShip@@UAEXXZ', 0x1001a2b0, 'vtable',
      fields=[('ecx', 0xa8, struct.pack('<I', 2)), ('ecx', 0xe8, struct.pack('<I', 0x31000000)),
              ('abs', 0x31000004, bytes(4)), ('abs', 0x3100001c, struct.pack('<I', 3)),
              ('abs', 0x3100004c, bytes(4)), ('abs', 0x31000098, struct.pack('<f', 1.0))],
      note='one contact, its priority class and ours in g_aAIShipPrio\'s range'),
    C('cmdr_AIShip::LeaveFormation', 'SH3Sim!cmdr_AIShip::LeaveFormation', '?LeaveFormation@cmdr_AIShip@@UAEXXZ', 0x10019df0, 'name'),
    C('cmdr_AIShip::Message', 'SH3Sim!cmdr_AIShip::Message', '?Message@cmdr_AIShip@@UAEHHII@Z', 0x10019ad0, 'name'),
    C('cmdr_AIShip::Navigate', 'SH3Sim!cmdr_AIShip::Navigate', '?Navigate@cmdr_AIShip@@UAEXM@Z', 0x1001cab0, 'manual'),
    C('cmdr_AIShip::ReportContact', 'SH3Sim!cmdr_AIShip::ReportContact', '?ReportContact@cmdr_AIShip@@UAE_NH@Z', 0x1001aae0, 'manual'),
    C('cmdr_AIShip::RunGroups', 'SH3Sim!cmdr_AIShip::RunGroups', '?RunGroups@cmdr_AIShip@@UAEXM@Z', 0x1001a830, 'vtable'),
    C('cmdr_AIShip::Scan', 'SH3Sim!cmdr_AIShip::Scan', '?Scan@cmdr_AIShip@@UAEXM@Z', 0x1001a490, 'vtable'),
    C('cmdr_AIShip::Update', 'SH3Sim!cmdr_AIShip::Update', '?Update@cmdr_AIShip@@UAEXM@Z', 0x100199d0, 'name'),
    C('CSimAirplaneNet::Action', 'SH3Sim!CSimAirplaneNet::Action', '?Action@CSimAirplaneNet@@UAEXM@Z', 0x10027d30, 'name'),
    C('CSimAirplaneNet::OnNetMessage', 'SH3Sim!CSimAirplaneNet::OnNetMessage', '?OnNetMessage@CSimAirplaneNet@@UAEHPAVCSimMsg@@@Z', 0x10027e70, 'name'),
    C('CSimBombNet::OnNetMessage', 'SH3Sim!CSimBombNet::OnNetMessage', '?OnNetMessage@CSimBombNet@@UAEHPAVCSimMsg@@@Z', 0x10023aa0, 'name'),
    C('CSimBombNet::SendNetMessage', 'SH3Sim!CSimBombNet::SendNetMessage', '?SendNetMessage@CSimBombNet@@UAEHHII@Z', 0x10023990, 'name'),
    C('CSimCannonNet::OnNetMessage', 'SH3Sim!CSimCannonNet::OnNetMessage', '?OnNetMessage@CSimCannonNet@@UAEHPAVCSimMsg@@@Z', 0x10029f00, 'name'),
    C('CSimCannonNet::SerializeState', 'SH3Sim!CSimCannonNet::SerializeState', '?SerializeState@CSimCannonNet@@UAEXPAUCMsgStream@MsgNet@@@Z', 0x10029fe0, 'name'),
    C('CSimImpulse::Action', 'SH3Sim!CSimImpulse::Action', '?Action@CSimImpulse@@UAEXM@Z', 0x100301d0, 'name'),
    C('CSimKGunNet::OnNetMessage', 'SH3Sim!CSimKGunNet::OnNetMessage', '?OnNetMessage@CSimKGunNet@@UAEHPAVCSimMsg@@@Z', 0x1002ae40, 'name'),
    C('CSimSubNet::Action', 'SH3Sim!CSimSubNet::Action', '?Action@CSimSubNet@@UAEXM@Z', 0x100287e0, 'name'),
    C('CSimSubTorpedoNet::OnNetMessage', 'SH3Sim!CSimSubTorpedoNet::OnNetMessage', '?OnNetMessage@CSimSubTorpedoNet@@UAEHPAVCSimMsg@@@Z', 0x1002b8f0, 'name'),
    C('CSimTorpedoNet::Action', 'SH3Sim!CSimTorpedoNet::Action', '?Action@CSimTorpedoNet@@UAEXM@Z', 0x10023d60, 'name'),
    C('CSimTorpedoNet::OnNetMessage', 'SH3Sim!CSimTorpedoNet::OnNetMessage', '?OnNetMessage@CSimTorpedoNet@@UAEHPAVCSimMsg@@@Z', 0x10024090, 'name'),
    C('CSimTorpedoNet::SendNetMessage', 'SH3Sim!CSimTorpedoNet::SendNetMessage', '?SendNetMessage@CSimTorpedoNet@@UAEHHII@Z', 0x10023fb0, 'name'),
    C('CSimUnitBase::AddForce', 'SH3Sim!CSimUnitBase::AddForce', '?AddForce@CSimUnitBase@@UAEXPAM0@Z', 0x10030a10, 'name'),
    C('CSimUnitBase::ApplyImpulse', 'SH3Sim!CSimUnitBase::ApplyImpulse', '?ApplyImpulse@CSimUnitBase@@UAEXPAM0@Z', 0x10030920, 'name'),
    C('CSimUnitBase::GetEnergy', 'SH3Sim!CSimUnitBase::GetEnergy', '?GetEnergy@CSimUnitBase@@UAEMXZ', 0x100305b0, 'name'),
    C('CSimUnitBase::GetImpulseFactor', 'SH3Sim!CSimUnitBase::GetImpulseFactor', '?GetImpulseFactor@CSimUnitBase@@UAEMPAM0@Z', 0x100306c0, 'name'),
    C('CSimUnitBase::GetPairImpulseFactor', 'SH3Sim!CSimUnitBase::GetPairImpulseFactor', '?GetPairImpulseFactor@CSimUnitBase@@UAEMPAM000@Z', 0x10030780, 'vtable'),
    C('CSimUnitBase::GetPointVelocity', 'SH3Sim!CSimUnitBase::GetPointVelocity', '?GetPointVelocity@CSimUnitBase@@UAEXPAM0@Z', 0x10030610, 'name'),
    C('CSimUnitBase::MoveTo', 'SH3Sim!CSimUnitBase::MoveTo', '?MoveTo@CSimUnitBase@@UAEXPAMH@Z', 0x10031060, 'name'),
    C('CSimUnitBase::ToTarget', 'SH3Sim!CSimUnitBase::ToTarget', '?ToTarget@CSimUnitBase@@UAEX_N@Z', 0x10030f50, 'name'),
    C('obj_Extensible::GetHeight', 'SH3Sim!obj_Extensible::GetHeight', '?GetHeight@obj_Extensible@@UAEM_N@Z', 0x1002eb10, 'name'),
    C('obj_Extensible::Init', 'SH3Sim!obj_Extensible::Init', '?Init@obj_Extensible@@UAEHXZ', 0x1002e960, 'name'),
    C('obj_Extensible::SetHeight', 'SH3Sim!obj_Extensible::SetHeight', '?SetHeight@obj_Extensible@@UAEXM_N@Z', 0x1002eb50, 'name'),
    C('obj_Extensible::Update', 'SH3Sim!obj_Extensible::Update', '?Update@obj_Extensible@@UAEXM@Z', 0x1002ec10, 'name'),
    C('obj_Funnel::DeleteMe', 'SH3Sim!obj_Funnel::DeleteMe', '?DeleteMe@obj_Funnel@@UAEXXZ', 0x1002f870, 'name'),
    C('obj_Funnel::Init', 'SH3Sim!obj_Funnel::Init', '?Init@obj_Funnel@@UAEHXZ', 0x1002f980, 'name'),
    C('obj_Hydro::BreakUp', 'SH3Sim!obj_Hydro::BreakUp', '?BreakUp@obj_Hydro@@UAEXPAPAUsObject@@H@Z', 0x100061a0, 'vtable'),
    C('obj_Pendulum::Init', 'SH3Sim!obj_Pendulum::Init', '?Init@obj_Pendulum@@UAEHXZ', 0x1002f1b0, 'name'),
    C('obj_Pendulum::Update', 'SH3Sim!obj_Pendulum::Update', '?Update@obj_Pendulum@@UAEXM@Z', 0x1002f2f0, 'name'),
    C('obj_Sensor::Init', 'SH3Sim!obj_Sensor::Init', '?Init@obj_Sensor@@UAEHXZ', 0x1002ff40, 'name'),
    C('obj_Snorkel::Init', 'SH3Sim!obj_Snorkel::Init', '?Init@obj_Snorkel@@UAEHXZ', 0x1002ecd0, 'name'),
    C('obj_Snorkel::Update', 'SH3Sim!obj_Snorkel::Update', '?Update@obj_Snorkel@@UAEXM@Z', 0x1002ef10, 'name'),
    C('unit_Airplane::ComputeForces', 'SH3Sim!unit_Airplane::ComputeForces', '?ComputeForces@unit_Airplane@@UAEXM@Z', 0x10003990, 'manual'),
    C('unit_Airplane::DrawDebugText', 'SH3Sim!unit_Airplane::DrawDebugText', '?DrawDebugText@unit_Airplane@@UAEXPAUsCamera@@HHPAD@Z', 0x100040a0, 'manual'),
    C('unit_Airplane::Init', 'SH3Sim!unit_Airplane::Init', '?Init@unit_Airplane@@UAEHXZ', 0x10003600, 'name'),
    C('unit_Airplane::Message', 'SH3Sim!unit_Airplane::Message', '?Message@unit_Airplane@@UAEHHII@Z', 0x10003f80, 'name'),
    C('unit_Ship::GetLight', 'SH3Sim!unit_Ship::GetLight', '?GetLight@unit_Ship@@UAEMPAM@Z', 0x100071b0, 'name'),
    C('unit_Ship::GetWetArea', 'SH3Sim!unit_Ship::GetWetArea', '?GetWetArea@unit_Ship@@UAEMPAMMM@Z', 0x100071d0, 'name'),
    C('unit_Ship::OrderPropeller', 'SH3Sim!unit_Ship::OrderPropeller', '?OrderPropeller@unit_Ship@@UAEHMH@Z', 0x10007c10, 'vtable'),
    C('unit_Ship::UpdateEngines', 'SH3Sim!unit_Ship::UpdateEngines', '?UpdateEngines@unit_Ship@@UAEXM@Z', 0x10007d80, 'vtable'),
    C('unit_Submarine::ComputeForces', 'SH3Sim!unit_Submarine::ComputeForces', '?ComputeForces@unit_Submarine@@UAEXM@Z', 0x1000ad20, 'vtable',
      stub=('?Act@SAirWing@@QAEXPAVunit_Ship@@MM@Z',),
      note='SAirWing::Act stubbed (its own case runs it): it indexes a local float[3] with the wings\' axis numbers, generated memory here, and the two frames lie 4 bytes apart'),
    C('unit_Submarine::DrawDebugText', 'SH3Sim!unit_Submarine::DrawDebugText', '?DrawDebugText@unit_Submarine@@UAEXPAUsCamera@@HHPAD@Z', 0x1000b450, 'vtable'),
    C('unit_Submarine::GetNoise', 'SH3Sim!unit_Submarine::GetNoise', '?GetNoise@unit_Submarine@@UAEMXZ', 0x10009d50, 'vtable'),
    C('unit_Submarine::GetWetArea', 'SH3Sim!unit_Submarine::GetWetArea', '?GetWetArea@unit_Submarine@@UAEMPAMMM@Z', 0x10009b20, 'name'),
    C('unit_Submarine::Init', 'SH3Sim!unit_Submarine::Init', '?Init@unit_Submarine@@UAEHXZ', 0x10009230, 'name'),
    C('unit_Submarine::OrderDepth', 'SH3Sim!unit_Submarine::OrderDepth', '?OrderDepth@unit_Submarine@@UAEXM_N@Z', 0x1000abb0, 'vtable'),
    C('unit_Submarine::UpdateEngines', 'SH3Sim!unit_Submarine::UpdateEngines', '?UpdateEngines@unit_Submarine@@UAEXM@Z', 0x10009f20, 'vtable'),
    C('wpn_BoldsLauncher::Fire', 'SH3Sim!wpn_BoldsLauncher::Fire', '?Fire@wpn_BoldsLauncher@@UAEHXZ', 0x1000bdc0, 'name'),
    C('wpn_Cannon::ElevationFor', 'SH3Sim!wpn_Cannon::ElevationFor', '?ElevationFor@wpn_Cannon@@UAEMMM@Z', 0x1000d6c0, 'vtable'),
    C('wpn_Cannon::Init', 'SH3Sim!wpn_Cannon::Init', '?Init@wpn_Cannon@@UAEHXZ', 0x1000d100, 'name'),
    C('wpn_Cannon::Message', 'SH3Sim!wpn_Cannon::Message', '?Message@wpn_Cannon@@UAEHHII@Z', 0x1000e750, 'name'),
    C('wpn_Cannon::RangeAt', 'SH3Sim!wpn_Cannon::RangeAt', '?RangeAt@wpn_Cannon@@UAEMM@Z', 0x1000d9b0, 'vtable'),
    C('wpn_Cannon::Update', 'SH3Sim!wpn_Cannon::Update', '?Update@wpn_Cannon@@UAEXM@Z', 0x1000df30, 'name'),
    C('wpn_DCRack::Init', 'SH3Sim!wpn_DCRack::Init', '?Init@wpn_DCRack@@UAEHXZ', 0x1000ee20, 'name'),
    C('wpn_DCRack::Update', 'SH3Sim!wpn_DCRack::Update', '?Update@wpn_DCRack@@UAEXM@Z', 0x1000f1d0, 'name'),
    C('wpn_Hedgehog::Init', 'SH3Sim!wpn_Hedgehog::Init', '?Init@wpn_Hedgehog@@UAEHXZ', 0x1000f970, 'name'),
    C('wpn_Hedgehog::LoadSpigots', 'SH3Sim!wpn_Hedgehog::LoadSpigots', '?LoadSpigots@wpn_Hedgehog@@UAE_NXZ', 0x1000fab0, 'vtable'),
    C('wpn_Hedgehog::Update', 'SH3Sim!wpn_Hedgehog::Update', '?Update@wpn_Hedgehog@@UAEXM@Z', 0x1000fe20, 'name'),
    C('wpn_KGun::Fire', 'SH3Sim!wpn_KGun::Fire', '?Fire@wpn_KGun@@UAEXHHMM@Z', 0x100108f0, 'name'),
    C('wpn_KGun::Update', 'SH3Sim!wpn_KGun::Update', '?Update@wpn_KGun@@UAEXM@Z', 0x10010a60, 'name'),
    C('wpn_Searchlight::Update', 'SH3Sim!wpn_Searchlight::Update', '?Update@wpn_Searchlight@@UAEXM@Z', 0x10011280, 'name'),
    C('wpn_SubTorpedoSys::FireTube', 'SH3Sim!wpn_SubTorpedoSys::FireTube', '?FireTube@wpn_SubTorpedoSys@@UAEHH_N@Z', 0x10012e10, 'vtable'),
    C('wpn_SubTorpedoSys::Init', 'SH3Sim!wpn_SubTorpedoSys::Init', '?Init@wpn_SubTorpedoSys@@UAEHXZ', 0x100120e0, 'name'),
    C('wpn_SubTorpedoSys::ReloadTube', 'SH3Sim!wpn_SubTorpedoSys::ReloadTube', '?ReloadTube@wpn_SubTorpedoSys@@UAEHHH@Z', 0x10012b10, 'vtable'),
    C('wpn_SubTorpedoSys::UnloadTube', 'SH3Sim!wpn_SubTorpedoSys::UnloadTube', '?UnloadTube@wpn_SubTorpedoSys@@UAEHH@Z', 0x10012c40, 'vtable'),
    C('wpn_SubTorpedoSys::Update', 'SH3Sim!wpn_SubTorpedoSys::Update', '?Update@wpn_SubTorpedoSys@@UAEXM@Z', 0x10013a00, 'name'),
    C('CEarthCoords::AngleTo', 'SimData!CEarthCoords::AngleTo', '?AngleTo@CEarthCoords@@QAEMAAV1@@Z', 0x10014a90, 'name'),
    C('CEarthCoords::DistanceTo', 'SimData!CEarthCoords::DistanceTo', '?DistanceTo@CEarthCoords@@QAENAAV1@@Z', 0x10001950, 'name'),
    C('CEarthCoords::FastDistanceTo', 'SimData!CEarthCoords::FastDistanceTo', '?FastDistanceTo@CEarthCoords@@QAEMAAV1@@Z', 0x10014a40, 'name'),
    C('CEarthCoords::OffsetWithKM', 'SimData!CEarthCoords::OffsetWithKM', '?OffsetWithKM@CEarthCoords@@QAEXNN@Z', 0x10014a10, 'name'),
    C('CEarthCoords::OffsetWithMeters', 'SimData!CEarthCoords::OffsetWithMeters', '?OffsetWithMeters@CEarthCoords@@QAEXNNM@Z', 0x10001920, 'name'),
    C('CEarthCoords::VertAngleTo', 'SimData!CEarthCoords::VertAngleTo', '?VertAngleTo@CEarthCoords@@QAEMAAV1@@Z', 0x10014ac0, 'name'),
    C('CMission::CreateGroupFromRndGroupInst', 'SimData!CMission::CreateGroupFromRndGroupInst', '?CreateGroupFromRndGroupInst@CMission@@QAEPAVCUnitGroup@@PAVCRandomUnitGroup@@PAVCRandomUnitGroupInst@@@Z', 0x1000a8f0, 'name'),
    C('CMission::UpdateUnitsConfiguration', 'SimData!CMission::UpdateUnitsConfiguration', '?UpdateUnitsConfiguration@CMission@@QAEXXZ', 0x100083c0, 'name'),
    C('CUnitGroup::AutoArrangeGroupUnits', 'SimData!CUnitGroup::AutoArrangeGroupUnits', '?AutoArrangeGroupUnits@CUnitGroup@@QAEXXZ', 0x100193a0, 'name'),
    C('CUnitGroup::ComputeCenterPoint', 'SimData!CUnitGroup::ComputeCenterPoint', '?ComputeCenterPoint@CUnitGroup@@QAEXAAVCEarthCoords@@AAN@Z', 0x100188e0, 'name'),
    C('CWaypointList::ComputeTravelTimeToLastWP', 'SimData!CWaypointList::ComputeTravelTimeToLastWP', '?ComputeTravelTimeToLastWP@CWaypointList@@QAENPAVCMapPos@@M@Z', 0x10002bf0, 'name'),
    C('PseudoRandom', 'SimData!PseudoRandom', '?PseudoRandom@@YAIPADI@Z', 0x10013840, 'name'),
    # VC7.1 folded / kept these copies of ours; 1.4b has the same function under its own name (same code, by the
    # first 32 bytes of the callers' call targets): KGunNetRandom / SimRandomI = SimRandom (COMDAT-folded),
    # KGunNetMul = SimMulM3, TransformPointInline = TransformPoint
    C('KGunNetRandom', 'SH3Sim!KGunNetRandom', '?KGunNetRandom@@YAMMM@Z', 0x1000e8a0, 'manual',
      note="the same code as 1.4b's SimRandom (VC7.1 folded the two copies)"),
    C('SimRandomI', 'SH3Sim!SimRandomI', '?SimRandomI@@YAMMM@Z', 0x1000e8a0, 'manual',
      note="the same code as 1.4b's SimRandom (VC7.1 folded the two copies)"),
    C('KGunNetMul', 'SH3Sim!KGunNetMul', '?KGunNetMul@@YAXPAMAAUSSimMat3@@0@Z', 0x10006520, 'manual',
      note="the same code as 1.4b's SimMulM3"),
    C('TransformPointInline', 'SH3Collisions!TransformPointInline', '?TransformPointInline@@YAXPAM00@Z', 0x100016a0,
      'manual', note="the same code as 1.4b's TransformPoint"),
    # callers outside the functions list that run an inline helper of the list (1.4b: inlined; ours: followed)
    C('caller:CSimAIFightNet::SerializeState', 'SH3Sim!SimSerPosD',
      '?SerializeState@CSimAIFightNet@@UAEXPAUCMsgStream@MsgNet@@@Z', 0x10024760, 'name', reach='?SimSerPosD@@YAXPAUCMsgStream@MsgNet@@PAVCSimController@@PAM@Z', note=IN),
    C('caller:CSimAirplaneNet::SerializeState', 'SH3Sim!SimSerPosI',
      '?SerializeState@CSimAirplaneNet@@UAEXPAUCMsgStream@MsgNet@@@Z', 0x10027f30, 'name', reach='?SimSerPosI@@YAXPAUCMsgStream@MsgNet@@PAVCSimController@@PAM@Z', note=IN),
    C('caller:CCellGrid::GetRange', 'SH3Collisions!Extreme', '?GetRange@CCellGrid@@QAEXPAUsObject@@PAH111@Z',
      0x100135c0, 'name', reach='?Extreme@@YAXPAUsObject@@PAM1@Z', note=IN),
    C('caller:SH3ColManager::Action', 'SH3Collisions!ColisionableObject::UpdateCenter', '?Action@SH3ColManager@@UAEXM@Z',
      0x1000d5a0, 'name', reach='?UpdateCenter@ColisionableObject@@QAEXXZ',
      data=[(0x100202d4, '?g_ColisionableObjects@@3PAUsAutoList@@A', struct.pack('<I', 0x31000000))],
      fields=[('abs', 0x31000000, struct.pack('<IIII', 0, 0, 0, 0x3f400000)), ('abs', 0x3f4001bc, bytes(1)),
              ('abs', 0x3f4000c8, bytes(4))],
      note=IN + ' (g_ColisionableObjects: one object, its centre not valid, no body)'),
    C('caller:cmdr_AIAirplane::Navigate', 'SH3Sim!SimRandExp', '?Navigate@cmdr_AIAirplane@@UAEXM@Z', 0x10015a00, 'manual',
      reach='?SimRandExp@@YAMXZ', args='f:0:4',
      fields=[('ecx', 0xfc, struct.pack('<I', 0x31000000)),           # m_nTargetPoint
              ('ecx', 0xf8, struct.pack('<I', 0x31001000)),           # m_nShip
              ('ecx', 0xbc, struct.pack('<f', 0.5)),                  # m_fSkill
              ('ecx', 0x19c, bytes(1)),                               # m_bLevelBomber: no (the dive run)
              ('abs', 0x31000014, struct.pack('<I', 1)),
              ('abs', 0x31000074, struct.pack('<3f', 0, 0, 200)),     # the point 200 ahead, at sea level
              ('abs', 0x310013d4, struct.pack('<I', 0x31002000)),     # m_pBombs
              ('abs', 0x3100108c, struct.pack('<12f', 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 100, 0)),   # m_Frame: level, 100 up
              ('abs', 0x310010f4, struct.pack('<3f', 0, 0, 10))],     # m_vV: 10 forward
      note=IN + ' (a dive bomber 200 behind its target point at 100 up, 10 forward: the release window)'),
    C('caller:amun_Torpedo::Update', 'SH3Sim!SimDampStep', '?Update@amun_Torpedo@@UAEXM@Z', 0x10021fc0, 'name', reach='?SimDampStep@@YAMMM@Z', note=IN),
    C('caller:cmdr_AIShip::ReportContact', 'SH3Sim!SimAIShipTurnAway', '?ReportContact@cmdr_AIShip@@UAE_NH@Z', 0x1001aae0,
      'manual', reach='?SimAIShipTurnAway@@YAXPAVcmdr_AIShip@@0@Z',
      intrinsics=('imp:kernel.dll!?Link@sAutoList@@QAEXPAPAU1@@Z', 'imp:kernel.dll!?Remove@sAutoList@@QAEXXZ',
                  'imp:kernel.dll!??0sAutoList@@QAE@PAPAU0@@Z', 'imp:kernel.dll!??1sAutoList@@UAE@XZ'),
      follow=[(0x10019320, '??_GSSimAutoList@@UAEPAXI@Z')],      # (the roles lists' nodes deleted)
      fields=[('ecx', 0xa4, struct.pack('<I', 0x31000000)), ('abs', 0x31000074, bytes(4)),   # m_pRecord: no group
              ('arg0', 0x1c, struct.pack('<I', 1)), ('arg0', 0xc, struct.pack('<I', 2)),     # a sub contact, confirmed
              ('ecx', 0x14c, struct.pack('<I', 0x31000300)),                               # m_pOrders: some
              ('ecx', 0x160, bytes(4)), ('ecx', 0x164, bytes(4)),                          # no led / follow group
              ('ecx', 0xa8, struct.pack('<I', 2)),                                         # m_nKind 2 (an escort)
              ('ecx', 0xf8, struct.pack('<I', 0x31001000)),                                # m_nShip
              ('abs', 0x31001130, struct.pack('<I', 0x31002000)), ('abs', 0x31002074, bytes(4)),   # its unit: no group
              ('ecx', 0x15c, struct.pack('<I', 0x31001800)),       # m_List2's commander (itself: another of the ship)
              ('abs', 0x310018f8, struct.pack('<I', 0x31001000)), ('abs', 0x3100194c, bytes(4))],  # no orders
      note=IN + ' (a lone escort gets a confirmed sub contact: the hunt role turns it away; sAutoList constructor, Link, Remove run)'),
]
BY_NAME = {c['name']: c for c in CASES}
assert len(BY_NAME) == len(CASES)

# realistic bounds on the generated inputs (round 3: fn_bounds; each with its evidence from the original), by image
import fn_sim_bounds_sim       # noqa: E402  (SH3Sim)
import fn_sim_bounds_sim2      # noqa: E402  (SH3Sim, the rest)
import fn_sim_bounds_col       # noqa: E402  (SH3Collisions)
import fn_sim_bounds_data      # noqa: E402  (SimData, MissionEngine, Multiplayer)
for _m in (fn_sim_bounds_sim, fn_sim_bounds_sim2, fn_sim_bounds_col, fn_sim_bounds_data):
    for _n, _kw in _m.BOUNDS.items():
        BY_NAME[_n].update(_kw)


# ------------------------------------------------------------------ functions of ours only (no 1.4b counterpart)
# Run on our VC7.1 build only (t7emu.Pair.run_new) and checked against their specification; OWN[name] =
# (id, symbol, image, check(pair, f) -> [(description, ok)]).


OBJ = 0x31000000
ZERO = {'eax': 0, 'ecx': 0, 'edx': 0, 'ebx': 0, 'esi': 0, 'edi': 0, 'ebp': 0}


def _f(v):
    return struct.pack('<f', v)


def _u(v):
    return struct.pack('<I', v & 0xffffffff)


def _wfloat(res, a):
    w = res['writes']
    if not all(a + i in w for i in range(4)):
        return None
    return struct.unpack('<f', bytes(w[a + i] for i in range(4)))[0]


def _wbyte(res, a):
    return res['writes'].get(a)


def report_collision(pair, f):
    """CShipDamageState::ReportCollision(energy) (COL-13): only energy * 10 > 1e5 counts, at most once per 3 s:
    m_fCollision (+0x58) = max(m_fCollision, energy), m_fCollCool (+0x74) = 3; below the energy or while the cool
    down runs nothing is written."""
    out = []
    for energy, coll, cool, want in ((20000.0, 5.0, 0.0, (20000.0, 3.0)), (50000.0, 90000.0, 0.0, (90000.0, 3.0)),
                                     (9999.0, 0.0, 0.0, None), (10000.0, 0.0, 0.0, None),
                                     (20000.0, 0.0, 1.0, None), (20000.0, 0.0, 0.001, None),
                                     (float('nan'), 0.0, 0.0, None)):
        ov = {OBJ: bytes(0x58) + _f(coll) + bytes(0x18) + _f(cool) + bytes(8)}
        r = pair.run_new(f, dict(ZERO, ecx=OBJ), [struct.unpack('<I', _f(energy))[0]] + [0] * 11, ov)
        got_c, got_t = _wfloat(r, OBJ + 0x58), _wfloat(r, OBJ + 0x74)
        if want is None:
            ok = r['outcome'] == 'return' and got_c is None and got_t is None
            out.append(('ReportCollision(%g), collision %g, cool %g: nothing reported' % (energy, coll, cool), ok))
        else:
            ok = r['outcome'] == 'return' and got_t == want[1] and (got_c == want[0] or (got_c is None and coll == want[0]))
            out.append(('ReportCollision(%g), collision %g, cool %g: collision %s, cool %s' % (
                energy, coll, cool, got_c, got_t), ok))
    return out


def _cp_data(pair, opts, live):
    """g_cpSim -> a CPInterface at OBJ (options at OBJ + 0x1000, live at OBJ + 0x2000)."""
    pair.data = [(None, '?g_cpSim@@3PBUCPInterface@@B', _u(OBJ))]
    o = bytearray(0x40)
    for off, b in opts.items():
        o[off:off + len(b)] = b
    lv = bytearray(0x1100)
    for off, b in live.items():
        lv[off:off + len(b)] = b
    return {OBJ: _u(1) + _u(16) + _u(OBJ + 0x1000) + _u(OBJ + 0x2000), OBJ + 0x1000: bytes(o),
            OBJ + 0x2000: bytes(lv)}


def ship_speed(pair, f):
    """CPSimShipSpeed(v) (stiebler.ship_speed_wind, CPSim.cpp): off -> v; on: not the player's order, 1.5 <= v <=
    40 m/s: x0.85 from a 10 m/s wind, x0.70 from 14 m/s; else v (options +0x1c shipSpeedWind; live +0x104
    windSpeed, +0x1082 playerSpeedOrder)."""
    out = []
    for on, wind, player, v, k in ((0, 20, 0, 10.0, 1), (1, 9, 0, 10.0, 1), (1, 10, 0, 10.0, 0.85),
                                   (1, 13, 0, 10.0, 0.85), (1, 14, 0, 10.0, 0.70), (1, 30, 0, 40.0, 0.70),
                                   (1, 30, 0, 40.5, 1), (1, 30, 0, 1.4, 1), (1, 30, 0, 1.5, 0.70), (1, 30, 1, 10.0, 1),
                                   (1, -5, 0, 10.0, 0.70)):
        ov = _cp_data(pair, {0x1c: bytes([on])}, {0x104: struct.pack('<i', wind), 0x1082: bytes([player])})
        lo, hi = struct.unpack('<II', struct.pack('<d', v))
        try:
            r = pair.run_new(f, dict(ZERO), [lo, hi] + [0] * 10, ov)
        finally:
            pair.data = ()
        want32 = v if k == 1 else v * struct.unpack('<f', struct.pack('<f', k))[0]   # (double v * float k)
        ok = r['outcome'] == 'return' and abs(r['st0'] - want32) <= 1e-12 * max(1.0, abs(want32))
        out.append(('CPSimShipSpeed(%g), on %d, wind %d, player order %d: %r (want %r)' % (v, on, wind, player,
                                                                                         r['st0'], want32), ok))
    return out


def int_reload_paused(pair, f):
    """CPSimIntReloadPaused(sys) (hsie.internal_reload, CPSim.cpp): weather not blocking -> state 1, false;
    blocking: depth = the player's gauge (*guiDials + 0x10) or, with FixReloadDepthOwnBoat or no gauge, the boat's
    keel depth (target +0x180 gc_height - +0xb4 y); depth >= InternalReloadMinDepth -> state 1, false; else state 2,
    true (options +0x20 min depth, +0x3d FixReloadDepthOwnBoat; live +0x8 guiDials, +0x114 blocked, +0x158
    state)."""
    out = []
    SYS, BOAT, GD, DIALS = OBJ + 0x4000, OBJ + 0x5000, OBJ + 0x6000, OBJ + 0x7000
    for blocked, own, gauge, keel, have_gd, want in (
            (0, 0, 5.0, 5.0, 1, (1, False)), (1, 0, 25.0, 5.0, 1, (1, False)), (1, 0, 5.0, 25.0, 1, (2, True)),
            (1, 1, 5.0, 25.0, 1, (1, False)), (1, 1, 25.0, 5.0, 1, (2, True)), (1, 0, 20.0, 5.0, 1, (1, False)),
            (1, 0, 5.0, 25.0, 0, (1, False)), (1, 0, 25.0, 5.0, 0, (2, True)), (1, 0, float('nan'), 25.0, 1, (2, True))):
        ov = _cp_data(pair, {0x20: _f(20.0), 0x3d: bytes([own])},
                      {0x8: _u(GD if have_gd else 0), 0x114: _u(blocked), 0x158: _u(0)})
        ov[SYS] = bytes(0x84) + _u(BOAT)
        ov[BOAT] = bytes(0xb4) + _f(-keel / 2) + bytes(0x180 - 0xb8) + _f(keel / 2)
        ov[GD] = _u(DIALS)
        ov[DIALS] = bytes(0x10) + _f(gauge)
        try:
            r = pair.run_new(f, dict(ZERO), [SYS] + [0] * 11, ov)
        finally:
            pair.data = ()
        st = struct.unpack('<I', bytes(r['writes'].get(OBJ + 0x2158 + i, 0) for i in range(4)))[0]
        ok = r['outcome'] == 'return' and st == want[0] and bool(r['regs']['eax'] & 0xff) == want[1]
        out.append(('CPSimIntReloadPaused: blocked %d, own boat %d, gauge %g, keel %g, gauge present %d: state %d, '
                    'paused %d' % (blocked, own, gauge, keel, have_gd, st, r['regs']['eax'] & 0xff), ok))
    return out


def _wdouble(res, a):
    w = res['writes']
    if not all(a + i in w for i in range(8)):
        return None
    return struct.unpack('<d', bytes(w[a + i] for i in range(8)))[0]


def reshift_waypoints(pair, f):
    """cmdr_AIShip::ReshiftWaypoints() (AI-01 FixAIAfterLoad, AIShip.cpp): a follower's waypoints get Init's
    sideways shift once more: waypoint i moves by m_fStationSide (+0x16C) perpendicular to its leg from the
    previous (unshifted) waypoint, the first leg starting at the leader's position (record +0x74 group, +0x34
    leader, its +8 / +0x10 m_dX / m_dZ, x0.1 minus the world origin m_pGame +0xC4 loader +0x2240 world, +0x5C /
    +0x64, x10); the length comes from the fast inverse square root (magic 0x5F3485BD) with one Newton step (within 0.5 %; 0.3 % seen).
    Nothing moves without a group, without a leader or for the leader itself."""
    out = []
    me, rec, grp, lead, game, ldr, world, ship, unit, arr = (OBJ + k * 0x1000 for k in range(10))
    wps = [(100.0, 50.0), (400.0, 50.0), (400.0, -250.0), (100.0, 150.0)]
    W = [OBJ + 0x10000 + 0x40 * i for i in range(len(wps))]

    def objs(side, has_group=True, has_leader=True, leader_is_me=False):
        ov = {me: bytes(0x48) + _u(game) + bytes(0xa4 - 0x4c) + _u(rec) + bytes(0xf8 - 0xa8) + _u(ship) +
              bytes(0x16c - 0xfc) + _f(side)}
        ov[rec] = bytes(0x74) + _u(grp if has_group else 0)
        ov[grp] = bytes(0x34) + _u(rec if leader_is_me else (lead if has_leader else 0))
        ov[lead] = bytes(8) + struct.pack('<dd', 2000.0, 900.0)        # x0.1 - origin (190, 95): (10, -5) x10
        ov[game] = bytes(0xc4) + _u(ldr)
        ov[ldr] = bytes(0x2240) + _u(world)
        ov[world] = bytes(0x5c) + _f(190.0) + _f(0.0) + _f(95.0)
        ov[ship] = bytes(0x130) + _u(unit)
        ov[unit] = bytes(0x28) + _u(arr) + _u(len(wps))
        ov[arr] = b''.join(_u(w) for w in W)
        for w, (x, z) in zip(W, wps):
            ov[w] = bytes(8) + struct.pack('<dd', x, z)
        return ov
    for side in (30.0, -45.0):
        r = pair.run_new(f, dict(ZERO, ecx=me), [0] * 12, objs(side))
        px, pz = 100.0, -50.0
        for i, (w, (x, z)) in enumerate(zip(W, wps)):
            nx, nz = _wdouble(r, w + 8), _wdouble(r, w + 0x10)
            dx, dz = x - px, z - pz
            ln = (dx * dx + dz * dz) ** 0.5
            sx, sz = (nx - x, nz - z) if nx is not None and nz is not None else (0.0, 0.0)
            want = (side * dz / ln, -side * dx / ln)
            ok = r['outcome'] == 'return' and nx is not None and \
                abs(sx - want[0]) <= 0.005 * abs(side) and abs(sz - want[1]) <= 0.005 * abs(side)
            out.append(('ReshiftWaypoints, station side %g: waypoint %d (%g, %g) moved by (%.3f, %.3f), want (%.3f, %.3f)'
                        % (side, i, x, z, sx, sz, want[0], want[1]), ok))
            px, pz = x, z
    for what, kw in (('no group', dict(has_group=False)), ('no leader', dict(has_leader=False)),
                     ('the leader itself', dict(leader_is_me=True))):
        r = pair.run_new(f, dict(ZERO, ecx=me), [0] * 12, objs(30.0, **kw))
        moved = [w for w in W if any(w + k in r['writes'] for k in range(8, 0x18))]
        out.append(('ReshiftWaypoints, %s: no waypoint written' % what, r['outcome'] == 'return' and not moved))
    return out


OWN = {
    'own:CShipDamageState::ReportCollision': ('SH3Collisions!CShipDamageState::ReportCollision',
                                              '?ReportCollision@CShipDamageState@@QAEXM@Z', 'sh3collisions',
                                              report_collision),
    'own:CPSimShipSpeed': ('SH3Sim!CPSimShipSpeed', '?CPSimShipSpeed@@YANN@Z', 'sh3sim', ship_speed),
    'own:cmdr_AIShip::ReshiftWaypoints': ('SH3Sim!cmdr_AIShip::ReshiftWaypoints', '?ReshiftWaypoints@cmdr_AIShip@@QAEXXZ',
                                          'sh3sim', reshift_waypoints),
    'own:CPSimIntReloadPaused': ('SH3Sim!CPSimIntReloadPaused', '?CPSimIntReloadPaused@@YA_NPBX@Z', 'sh3sim',
                                 int_reload_paused),
}
