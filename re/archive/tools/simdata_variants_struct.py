r"""Source variants of SimData.dll for simdata_variant_icf.py (docs/simdata.md, "Third pass").

APPLIED (2026-10-29, fourth pass): all five toggles are now in the sources, so they no longer
apply (kept as the record of the edits; docs/simdata.md "Fourth pass").

    python re/tools/simdata_variant_icf.py re/tools/simdata_variants_struct.py [name ...]

Each toggle is an evidence-backed structural change that brings an object's content or order
closer to the original, but none of them (nor any of the 32 combinations) lowers the whole-file
residue below 125,269: each one changes the cumulative code drift at the object boundaries and
reshuffles the /OPT:ICF survivors (see simdata.md).  Measured 2026-10-28.

  rand    MissionObjects.cpp: Random01/RandomTimes (static inline) defined between
          CMapZone::Save and CWaypoint::Load: the 2^-32/2^32 constants move to 0x1001a188 as in
          the original .rdata.
  void    CEvent::m_triggerNames/m_triggers and CWaypointList::m_waypoints are TVector<void *> in
          the DLL view: MissionObjects.obj then emits the exported TVector<void *> members
          ctor/dtor/[]/erase/clear/resize at the original place (after ??_ECTrigClassDestroyed)
          and push_back/insert after ~CEvent (original 0x10002240.., 0x10004260..).
  meo     CMissEngineObj's inline ctor/dtor only visible in RandomUnits.cpp (own copies) and
          Units.cpp: the copies (and ??_E) leave MissionObjects.obj for RandomUnits.obj.
  ordpos  COrdnanceUnit(COrdnanceUnit *) uses CMapPos(o) like every other copy ctor: OrdnanceUnit
          no longer emits the implicit CTypeID/CEarthCoords/CMapPos copy ctors.
  cwp     COrdnanceUnit::CopyWPFromUnit defined in Units.cpp after CUnit::CopyWPFromUnit (the ICF
          survivor is then in Units.obj whatever the sort order).
All five together: sh3match MissionObjects 184/189 (+1), nothing else changes.
"""
import re

def _mo_casts(s):
    L = s.split('\n')
    for i, l in enumerate(L):
        if re.search(r'strcmp\(m_triggerNames|, m_triggerNames\[i\], 0\)|StrDup\(o->m_triggerNames', l):
            L[i] = re.sub(r'((?:o->)?m_triggerNames\[[^\]]*\])', r'(char *)\1', l)
        elif 'm_waypoints[' in l:
            L[i] = re.sub(r'((?:o->)?m_waypoints\[[^\[\]]*(?:\[[^\]]*\])?[^\]]*\])', r'((CWaypoint *)\1)', l)
    return '\n'.join(L)


def _hdr(s):
    # header edit: under SIMDATA_EXPORTS the TVector<T *> members become TVector<void *>
    s = s.replace('''    TVector<char *> m_triggerNames; // +0x1C TriggersNo / Trigger<n>''', '''#ifdef SIMDATA_EXPORTS
    TVector<void *> m_triggerNames; // +0x1C TriggersNo / Trigger<n> (char *)
#else
    TVector<char *> m_triggerNames; // +0x1C TriggersNo / Trigger<n>
#endif''')
    s = s.replace('''    TVector<CTrigger *> m_triggers; // +0x30 resolved m_triggerNames''', '''#ifdef SIMDATA_EXPORTS
    TVector<void *> m_triggers;  // +0x30 resolved m_triggerNames (CTrigger *)
#else
    TVector<CTrigger *> m_triggers; // +0x30 resolved m_triggerNames
#endif''')
    s = s.replace('''    TVector<CWaypoint *> m_waypoints;   // +0x04 (m_grow +04, m_data +08, m_size +0C, m_capacity +10)''', '''#ifdef SIMDATA_EXPORTS
    TVector<void *> m_waypoints;        // +0x04 CWaypoint* (m_grow +04, m_data +08, m_size +0C, m_capacity +10)
#else
    TVector<CWaypoint *> m_waypoints;   // +0x04 (m_grow +04, m_data +08, m_size +0C, m_capacity +10)
#endif''')
    return s


def _wp(s):
    s = s.replace('new CWaypoint(rg->m_waypoints[i])', 'new CWaypoint((CWaypoint *)rg->m_waypoints[i])')
    return s.replace('new CWaypoint(o->m_waypoints[i])', 'new CWaypoint((CWaypoint *)o->m_waypoints[i])')


RBLK = '''static inline double Random01()
{
    return Random32() * (1.0 / 4294967296.0);
}

// A separate local keeps cl from folding 2^-32 into the scale factor.
static inline double RandomTimes(double k)
{
    double r = Random01();
    return r * k;
}

'''


def _rand(s):
    assert s.count(RBLK) == 1
    s = s.replace(RBLK, '')
    a = '// FUNCTION: SIMDATA 0x10001190\n'
    return s.replace(a, RBLK + a, 1)


CWPTEXT = '// Byte-identical to CUnit::CopyWPFromUnit (Units.cpp, 0x10017f40); /OPT:ICF keeps that copy\n// (both names are exported at 0x10017f40), so this one has no address of its own.\nvoid COrdnanceUnit::CopyWPFromUnit(COrdnanceUnit *o)\n{\n    ClearWaypoints();\n    for (int i = 0; i < o->m_waypoints.size(); i++)\n    {\n        CWaypoint *wp = new CWaypoint(o->m_waypoints[i]);\n        wp->m_pParent = this;\n        ((TVector<void *> &)m_waypoints).push_back((void *&)wp);\n    }\n    m_nCurWaypoint = o->m_nCurWaypoint;\n}\n\n'


def _cwp_out(s):
    t = s.replace(CWPTEXT, '')
    if t == s:
        t = s.replace(CWPTEXT.replace('o->m_waypoints[i]', '(CWaypoint *)o->m_waypoints[i]'), '')
    assert t != s
    return t


def _cwp_in(s):
    a = '// FUNCTION: SIMDATA 0x10017fe0\n'
    return s.replace(a, CWPTEXT.replace('o->m_waypoints[i]', '(CWaypoint *)o->m_waypoints[i]') + a, 1)


def _meo_hdr(s):
    old = '#ifndef SIMDATA_MISSENGINEOBJ_INLINE_IN_TU   // RandomUnits.cpp defines these in place\ninline CMissEngineObj'
    assert old in s
    return s.replace(old, '''// CMissEngineObj's: a dllexport inline member is emitted by every TU that sees its body, and the
// original has the only copies in RandomUnits.obj (0x10010360..), so only the TUs linked after
// it (Units.cpp: the CUnit/CUnitGroup ctors and dtors inline them) ask for them.
#if defined(SIMDATA_MISSENGINEOBJ_INLINE) && !defined(SIMDATA_MISSENGINEOBJ_INLINE_IN_TU)
inline CMissEngineObj''')


def _meo_units(s):
    return s.replace('#include "../Kernel/EngOperators.h"\n#include "SimExternalData.h"', '#include "../Kernel/EngOperators.h"\n#define SIMDATA_MISSENGINEOBJ_INLINE   // CMissEngineObj\'s inline ctor/dtor (SimExternalData.h)\n#include "SimExternalData.h"', 1)


TOGGLES = {
    'rand': [('MissionObjects.cpp', _rand)],
    'void': [('SimData.h', _hdr), ('MissionObjects.cpp', _mo_casts), ('Mission.cpp', _wp), ('OrdnanceUnit.cpp', _wp),
             ('RandomUnits.cpp', _wp), ('Units.cpp', _wp)],
    'meo': [('SimExternalData.h', _meo_hdr), ('Units.cpp', _meo_units)],
    'ordpos': [('OrdnanceUnit.cpp', ': CMapPos(*o)\n{\n    Init();', ': CMapPos(o)\n{\n    Init();')],
    'cwp': [('OrdnanceUnit.cpp', _cwp_out), ('Units.cpp', _cwp_in)],
}
