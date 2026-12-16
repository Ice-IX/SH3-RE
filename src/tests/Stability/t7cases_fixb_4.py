"""t7cases_fixb_4.py: round 2 slice fix_b, the round-1 switch reasons re-evaluated (category B switches whose
status row was a group reason: "menu page handler", "simulation code of a running mission", "career bookkeeping
over the save files").  Run with run_t7_fixb.py (FIXB_PART=4 for this part alone); the helpers are
t7cases_fixb.py's and the other parts'."""
import struct
from t7cases_fixb import *  # noqa: F401,F403
from t7cases_fixb import (acase, trig, run2, no_obj_writes, name_func, name_static, ours, own_global_reads, crt_real,
                          M, P, regs, obj, fake_vtable, slot, returned, wint, written, f32_, SUBWEAPON, G_PGAME, CASES)

MOD = 't7cases_fixb_4'


def bcase(name, image, ova, sym, ret, switch, entry, off, on, spec, **kw):
    """a category B switch case: off (Enabled=0 and the switch off) = 1.4b on the inputs, teeth with the switch on,
    the switch reached, and the on checks (the GAMEPLAY_FIXES.md text)."""
    c = {'name': name, 'image': image, 'ova': ova, 'sym': sym, 'ret': ret,
         'switches': [switch] if isinstance(switch, str) else list(switch), 'entry': entry, 'off': off, 'on': on,
         'spec': spec, 'module': MOD}
    c.update(kw)
    CASES.append(c)


def on_runs(pair, f, inputs, switches):
    """our runs (Enabled=1, the switches on) of inputs (regs, args, ov[, rets[, data]])."""
    out = []
    for inp in inputs:
        out.append(run2(pair, f, inp, switches))
    return out


# --------------------------------------------------------------------------- sh3.exe: CPageCampaign::Message (FixLateWarQuit, A3-SIDE-06)
import t7cases_fixb_3 as P3  # noqa: E402


def _lwq_off(pair):
    P3.name_callees3(pair, 0x0046cd10, P3.PC_MSG)
    return [P3._pcm(1943, 3, 1, 2), P3._pcm(1945, 6, 10, 0), P3._pcm(1945, 6, 10, 3), P3._pcm(1945, 5, 8, 1)]


bcase('CPageCampaign::Message (FixLateWarQuit)', 'sh3exe', 0x0046cd10, P3.PC_MSG, 'int', 'FixLateWarQuit',
      'A3-SIDE-06', _lwq_off, P3._pcm_on,
      'a career in port past the war\'s end is closed on "Start patrol": the last patrol saved as finished with the '
      'war over, then the career summary (1.4b shows only the message box)',
      partial='CPageCampaign::Message only; the WAR_OVER() test of CPageFinal is the same switch, not run')
