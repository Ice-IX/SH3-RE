r"""record_p3.py: writes the P3 FUNC-EQ entries (re/tools/data/func_eq/{utils,effectmanagers,simdata}.json, same
format as kernel.json: {orig address: {symbol, evidence: [...]}}).  The symbol is the report's.  One review line
and one emulation line per function (the runs: ev_*.sh in this directory, documented in docs/dll-rebuild/P3.md)."""
import glob
import json
import os

D = '2026-11-21'
EMU = ('p3 %s: re/tools/emucheck.py (frozen version of %s: memory reads, call arguments, string literals by content, '
       '--fpx x87 value multiset) through the P3 harness (hand-made inputs, branch coverage), fpcw 0x027f%s: %s; '
       'all runs 0 different' % ('%s', D, '%s', '%s'))
V = {
    'utils': {
        '10001090': ('register choice of the two hoisted members (m_pData / m_nSize, commutative add)', 1,
                     'hand-made CDatRead (data with / without NUL, cur in range, max 0..30) 400 cases + generic 200; '
                     '5/6 jcc both ways, the 6th (count above max at the end test) unreachable'),
        '10001990': ('a zero constant in ebx vs eax, the string push scheduled before the member stores', 0,
                     'fopen succeeding / failing, 50 cases each; the jcc both ways'),
        '10004150': ('len2 (d0^2+d1^2) vs (d1^2+d0^2) and the d.p sum: commutative swaps only, the same association', 1,
                     'gen_seg (a quarter degenerate segments, dir null / set) 400 + generic 4 x 300; 4/4 jcc both ways'),
        '10004290': ('FIXED (Geometry.cpp): the plane distance summed ((z p2 + y p1) + x p0) + w, the original '
                     '((x p0 + y p1) + z p2) + w: 3 of 100 cases differed at 24-bit; now statement-ordered. Rest: '
                     'stack slots, the |dist| copy', 1,
                     'gen_tri (real triangles, plane or null, every region; Normalize / ComputeFaceNormal as code) 400 + '
                     'generic 2 x 500; 9/10 jcc both ways (region > 6 impossible)'),
        '10004850': ('FIXED (Geometry.cpp): 15 three-term dot products associated differently (old build: --fpx '
                     'FAILs ~50 % of cases at 24-bit); DotOrd(i, j, k) gives the original order of each; the 2-term '
                     'cross-axis sums are exact either way', 1,
                     'gen_bb (rotations, a third with a parallel axis pair, boxes around touching distance; GetColumn '
                     'as code) 500 + generic 200; 19/26 jcc both ways, 7 cross-axis early exits only fall through'),
        '100050d0': ('the same compares and (dz^2+dy^2)+dx^2; the original reloads out[2], ours keeps the loaded float', 1,
                     'gen_sph (centre below / inside / above on each axis) 400; 7/7 jcc both ways'),
        '100051a0': ('register choice and the unnamed s_x / s_y / s_z statics', 1,
                     'gen_mesh (small meshes, empty, > 1024 vertices) 300, FaceOutside followed, statics paired; '
                     '9/9 jcc both ways'),
        '10001ac0': ('sh3match pairing artefact: the same instructions (add ecx, 0xc; jmp [__imp_c_str])', 0, None),
        '10002d20': ('statics unnamed in the original, paired from SetLanguage\'s operands; same code', 0,
                     'each slot set, which 0..4, 150 cases; 3/3 jcc both ways'),
        '10002d50': ('the s_nLanguage1 store scheduled before FindByID\'s argument pushes; same calls / order', 0,
                     'reload flag x engine loader x FindByID null / set, 8 x 60 cases; 9/9 jcc both ways'),
        '10002ea0': ('returns the address of s_szVoicePath (unnamed in the original, paired)', 0, '20 cases'),
        '10002f30': ('the report binds ??1 to the ??_G address; the original ??_G inlines the dtor, ours calls the '
                     'out-of-line ??1; compared ??_G on both sides with our ??1 followed', 0,
                     'flag 0 / 1 / random, 3 x 100 cases'),
        '10003000': ('identical instructions (only data addresses differ before linking)', 0,
                     'WM_INITDIALOG / WM_COMMAND (ids 1, 2, 3, 0x10001) / other, 12 x 30 cases'),
        '100032d0': ('register rotation, literal / static names, one sprintf argument push order (same arguments)', 0,
                     'LoadLibrary / GetProcAddress failing or not, MessageBox / DialogBox answers, 16 x 15 cases; '
                     'the MAPI mail path only partly reached (review)'),
        '10003830': ('identical instructions (static placement only)', 0,
                     'names of 0..63 characters or null, already set or not, 2 x 100 cases; 3/3 jcc both ways. A name '
                     'of 64+ characters overflows s_szAppName on both sides (original bug, kept)'),
    },
    'effectmanagers': {
        '10001070': ('the same three row sums; the stores in another order, all loads before any store', 1,
                     'generic mixed / floats 2 x 400'),
        '100012f0': ('our call to TransformPoint relies on cl knowing the callee keeps edx (same TU); with the callee '
                     'run for real both sides agree', 1,
                     'gen_el_action (target / object null, started 0 / 1, delay, the 0.2 rise test; Clone null) '
                     '2 x 300 + 200 with TransformPoint followed; 6/6 jcc both ways'),
        '10001420': ('the vptr / member stores in another order after the base ctor', 0,
                     '100 cases + EngAlloc failing'),
        '10003730': ('the owner\'s vptr load hoisted; same calls', 0,
                     'hand-made owner / manager, FindByID found / null, owner getter null, 230 cases; 2/2 jcc'),
        '10001b70': ('FIXED (InteriorEffectsManager.cpp): ISoundCtl lacked the [14] Create virtual, so the sound '
                     'controller\'s Play (slot 15, +0x3c) was called through slot 14 (+0x38, Create(name, reset)); '
                     'the rest: loop alignment, a reload of this', 0,
                     'gen_ctl_list (render-controller and controller chains 0..3, IsKindOf answers, parent null / set, '
                     'mode 0..3, s_pPlaying 0 / set) 6 x 25 cases'),
        '100029a0': ('the original also stores the CInteriorTimers vptr before ~CTimers (dead store, ~CTimers sets its '
                     'own); the map erase by name', 0, 'gen_mgr_dtor (30 slots, 0..3 categories) 200 cases'),
        '10003410': ('the vptr store after vs before the CTimers ctor call', 0, '100 cases'),
        '10003540': ('as the constructor; the copy copies only TotalToPlay (original behaviour)', 0, '100 cases'),
        '10001a20': ('report misbinding (the annotation is logic_error::what): the original bytes are our what\'s '
                     '(add ecx, 0xc; jmp [__imp_c_str]), referenced by the same three exception vftable slots', 0, None),
        '10003a90': ('register allocation, the parent walk rotated (same result: the first class-9 ancestor or the '
                     'submarine)', 0,
                     'gen_proxy (target / owner null, done flag, submarine and parent chain, the two statics 0 / set, '
                     'FindCtl / Create failing) 4 x 150 + 2 x 60 cases'),
        '10003c50': ('the same compare (value >= hull ratio); null path clears al vs eax (bool)', 1,
                     'hand-made damage state, args null / numbers, 2 x 2 x 100 cases'),
        '10003cd0': ('register allocation, label placement', 0, 'as HullIntegrity, 4 x 100 cases'),
        '10003d30': ('register allocation, label placement', 0, 'as HullIntegrity, 4 x 100 cases'),
        '10003db0': ('register allocation; calls slot +0x44 (HasDamageOn) like the original: NoFloodIn tests the '
                     'damage, an original bug kept', 0, 'as HullIntegrity, 4 x 100 cases'),
        '10003e70': ('one register', 0, 'as HullIntegrity + FindByID null, 4 x 100 + 60 cases'),
        '10004480': ('the null-sets branch laid out first; the same allocation, ??_H with the folded SLightStep / '
                     'SLightSet ctor, element copies', 0, 'gen_lecopy (0..4 sets, null) 200 + EngAlloc failing 40'),
        '10004e20': ('the two 0.5 stores in another order, vptr store order', 0, '100 cases + EngAlloc failing'),
    },
    'simdata': {
        '10008280': ('register allocation', 0,
                     'mission with 0..4 units / groups / random groups / ordnance, commander 0..3, Delete* as code that '
                     'shrink the vector, 200 cases; 14/14 jcc both ways'),
        '100083c0': ('the 259200.0 constant loaded by name, register / slot allocation', 1,
                     'small mission (inner vectors), SubstractMinutesFromDateAndTime followed, 2 x 150 cases'),
        '1000a1b0': ('register allocation (ebp / esi swapped), a 4-byte frame shift', 0,
                     'small objects, bump-allocator EngAlloc, 100 cases (most loops time out alike); review'),
        '1000ac90': ('register allocation, the map iterator ++ call unnamed in the original', 0,
                     'a real std::map of 0..5 entries, the iterator followed, 100 cases; 2/2 jcc both ways'),
        '1000b000': ('the switch cases laid out in another order; the same calls per layer', 0,
                     'mission with vectors (elements with type ids / ordnance types), fake CIniFile pops, layer 0..5, '
                     '200 cases, the "EditorParams" literal paired by --name (it follows a double, emucheck\'s '
                     'content translation misses it); 50/50 jcc both ways'),
        '10003770': ('store order only', 0, '100 cases'),
        '10003950': ('store order only', 0, '100 cases'),
        '10003b00': ('store order only', 0, '100 cases'),
        '10004360': ('register allocation, literal names', 0, 'fake CIniFile, 2 x 100 cases'),
        '10004b50': ('the original\'s extent includes the adjustor thunk; same code', 0, 'flags 0..3, 4 x 30 cases'),
        '1000e350': ('the rank tables at other addresses (contents equal), IsOrdnanceType\'s copy unnamed in the '
                     'original', 0, 'every type category, same / other type, names; 400 cases; 17/18 jcc both ways'),
        '10013610': ('as ComparePlatforms', 0, 'as ComparePlatforms, 400 cases'),
        '10010980': ('register allocation, literal names', 0, 'small-int objects, 100 + EngAlloc failing 30'),
        '10010d40': ('register allocation', 0,
                     'fake CIniFile (counts 2, strings), bump-allocator EngAlloc, CRandomUnit / ...Inst ctors followed, '
                     '100 cases'),
        '10014350': ('was a STUB; complete source, the 0 argument of I_CreateIDManager pushed before the inlined '
                     'CDisplayNames zero stores (the original after): scheduling only; annotation now FUNCTION', 0,
                     'a fake ID manager, 100 cases'),
        '100158a0': ('report binds TVector<CEquipment *>::operator= (an ICF twin) to TVector<void *>::operator=; '
                     'register allocation', 0, 'hand-made vectors 100 cases'),
        '10015bf0': ('report misbinding (??_ECMissObjID): the annotation is ??4CCountry; compared with our ??4CCountry: '
                     'register allocation', 0, 'hand-made CCountry vectors 100 cases'),
        '100162a0': ('report misbinding (??_ECUnitNamesList): the annotation is ??4CMission; compared with ours: '
                     'register / store order', 0, 'mission-sized objects, 11 vectors, 40 cases'),
        '10016b50': ('report misbinding (??_ECEvent): the annotation is ??0CCountry(const&); compared with ours', 0,
                     'hand-made CCountry vectors 100 cases'),
        '100188e0': ('the count converted from a stack copy vs directly; same x87 sequence', 1,
                     '0..9 units around a leader, 2 x 300 cases; 7/7 jcc both ways'),
    },
}


def main():
    for img, funcs in V.items():
        reports = {}
        for rp in glob.glob(r'E:\SH3\re\progress\%s\**\*.json' % img, recursive=True):
            for f in json.load(open(rp))['functions']:
                reports[f['address']] = f
        path = r'E:\SH3\re\tools\data\func_eq\%s.json' % img
        data = json.load(open(path)) if os.path.exists(path) else {}
        for a, (review, x87, emu) in funcs.items():
            r = reports.get(a)
            assert r is not None and r['status'] != 'MATCH', (img, a)
            ev = ['review %s P3: %s' % (D, review)]
            if emu:
                ev.append(EMU % (D, ' and 0x007f' if x87 else '', emu))
            data[a] = {'symbol': r['symbol'], 'evidence': ev}
        with open(path, 'w', newline='\n') as fo:
            json.dump(data, fo, indent=1, sort_keys=True)
            fo.write('\n')
        print(img, len(funcs), 'entries ->', path)


if __name__ == '__main__':
    main()
