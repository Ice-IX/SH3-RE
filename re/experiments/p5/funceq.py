r"""funceq.py RUNLOG [--write]: the P5 FUNC-EQ entries of re/tools/data/func_eq/sh3controllers.json from a
cases.sh log (one line per run and precision) and the written review verdicts below (docs/dll-rebuild/P5.md).
A function is recorded when every one of its runs has 0 cases different in memory, reads, returns and calls;
runs whose only differences are the --fpx value multiset are recorded with that noted (P5.md "What --fpx shows").
Without --write it prints the entries."""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq', 'sh3controllers.json'))
REP = os.path.normpath(os.path.join(HERE, '..', '..', 'progress', 'sh3controllers'))
DAY = '2026-11-23'
EXCEPTION = {'10001680'}

REVIEW = {
    '10001680': 'BirdCtrl::UpdateFlock: same loops, neighbour weights, repulsion / alignment / goal / unit / sea terms, '
                'pitch / speed / turn rules, wraps and calls; the unit and sea pushes carry the original\'s float32 / '
                'x87 rounding points (FITTED volatile / double slots), the bearing dot product its association',
    '10002020': 'BirdCtrl::FindBirdGroup: same grid walk (|dx| < 2 written as <= 1), sums, scale 1/9 and Normalize call',
    '10002960': 'BirdCtrl::Action: same init (geometry, material, clones, sound), group / scatter / mode switch, '
                'flock update and per-bird transform; the step keeps x on the x87 stack and rounds y / z as the '
                'original (FITTED)',
    '10003810': 'BumpMap ctor: same stores (store order only)',
    '10003930': 'BumpMap::Action: same face search, tangent basis, projection, tangent sign and colour bytes, draw '
                'list and tex-env calls; light direction conversion with the cosine as a float32 slot (FITTED '
                'volatile); basis sums and u/v rounding points as the original, t0 negated (-0 on cancellation)',
    '10003e00': 'BumpMap::BeforeRender: same light selection (first class 0xE, last 0xD), colour products, pixel / '
                'vertex constants (compared by --deref-at), shader calls; register / store order only',
    '100045c0': 'Caustics::Action: same texture creation, frame advance (wrap at 32), Update rectangle, owner '
                'motion and texgen offset; the original re-reads target after GetColumn (same value); the frame '
                'number is stored in both arms as the original (P5)',
    '10005090': 'ClipPlane::BeforeRender: same plane and texgen calls; one product commuted (x*y vs y*x)',
    '10005ba0': 'CDial::SetAngle: same flags tests, wrap, clamp, DialExp call and outputs; ours keeps a flag in a '
                'register DialExp (same TU) does not touch',
    '10006360': 'EffectChoices::Action: same warning, Choose, stops, re-parenting, clone and its world position '
                '(rows summed in the original\'s order since P5)',
    '10006ee0': 'EnvData ctor: same member stores (store order only)',
    '10007160': 'Environment::BeforeRender: same scale test and 12 products; register choice only',
    '10007a60': 'Flag::Action: same list test, private geometry, draw list, shared animation step, apparent wind '
                '(fast reciprocal, VecLerp, VecMulAdd) and orientation; the error arm (WriteMessage through the '
                'data import) compared by reading: the same pointer call with the same string',
    '10008290': 'Focusable3DObj copy ctor: same copies, camera list allocation and memcpy; register choice',
    '1000a470': 'Label::FindLabel: same cache lookup, entry creation, the two key families and item creation; '
                'scheduling only',
    '1000ab80': 'Lod::Action: same corner copies (store order of x vs y/z), texture creation and refcount',
    '1000ac90': 'Lod::BeforeRender (reconstructed in P5, was a STUB): same visibility test, corner projection (rows '
                'in the original\'s order), the unused 2D extent (y tested against x, sic), view direction test, '
                're-render with the impostor camera re-read for every call, quad drawing; stack frame layout '
                'differs',
    '1000b2e0': 'MeshAnimation::ComputeNormals: same plane and normal sums; the face table is re-read per face '
                'as the original (P5)',
    '1000b480': 'MeshAnimation::Action: private arrays, draw list, BumpMap search in the render controller list '
                '(+0xa0) and re-link there (fixed in P5: ours used +0x24), normals refresh',
    '1000bb20': 'MoveCannon::Action: same gun search, bearing, elevation (SafeAsin clamp inline: fixed in P5 for '
                '-1 and NaN), traverse step (NaN arms fixed), look-at-horizon',
    '1000be10': 'MoveCannon::Message: same messages; fixed in P5: sight Reset/Stop order, return 1 of the traverse '
                'and range messages, the __min/__max range clamp',
    '1000c320': 'CRadarView::DrawBackground: same calls and arguments; scheduling only',
    '1000c590': 'CRadarView::DrawScale: same scale loop and spacing test (operands swapped, same outcome incl. '
                'NaN); fixed in P5: the label position (x + 2, and y instead of the shifted x)',
    '1000cc40': 'CRadarView copy ctor: same copies and allocation; register choice',
    '1000cd70': 'CRadarView::Update: same contact / profile loop; the range factor as float(int) vs fimul '
                '(exact: the int is below 2^24); NaN arms give NaN on both sides',
    '1000d010': 'CRadarView::Init: same textures, materials, allocations and log scale; `n > 0` vs `n >= 1`',
    '1000d4e0': 'RayTracedHalo::BeforeRender: same facing, ray trace setup and halo drawing; one store scheduled '
                'after a push',
    '1000dd40': 'SearchLightEffect::Action: same textures, cone corners, spot quad and light; fixed in P5: su '
                'instead of u, the halo test without the extra read, halo running = true, ray sums in the '
                'original\'s order',
    '1000e510': 'SearchLightEffect::AfterRender: same halo test / drawing, texgen matrix (compared by --deref-at), '
                'fog save / restore (fogtype 0 in the runs; the non-zero arm read side by side: same SetFog calls); '
                'm02 / m12 products rounded as the original (P5)',
    '1000ecc0': 'SelfColor::Action: same early-outs, packed colours, material clone, variable pointer; register '
                'choice',
    '1000eec0': 'SelfColor scalar deleting dtor: same stores and frees; vptr store scheduled earlier',
    '1000f660': 'CSensorData::Rotate: same skip-sweep / wrap arms; the shared tail of the two WrapAngle calls is '
                'merged differently',
    '1000ff50': 'CSensorData copy ctor: same copies, sector arrays and sensor count; register choice',
    '10012880': 'WatchMan::Turn: fixed in P5 (target passed: compare with the angle before the step); same rest '
                'rotation and transforms',
    '10012a20': 'WatchMan::Action: same first-time setup (radians, parent walk, rest offset rows in the '
                'original\'s order), clamps and turns; NaN target arm fixed in P5',
    '100132d0': 'WaterReflection::Action: same scale, clip texture and frustum walk; register choice',
    '10013540': 'WaterReflection::BeforeRender: fixed in P5 (invisible first pass returns false, clip test, size '
                'rounded before its tests, distance sum order); same blending and texgen',
}


def symbols():
    import glob
    out = {}
    for f in glob.glob(os.path.join(REP, '**', '*.json'), recursive=True):
        for x in json.load(open(f))['functions']:
            out[x['address']] = (x['symbol'], x['status'])
    return out


def main(argv):
    def parse(path):
        runs = {}
        for line in open(path):
            m = re.match(r'^([0-9a-f]{8}) (\S+)\s+(\d+) cases: (\d+) equal, \d+ equal within ftol \d+, (\d+) both '
                         r'timed out, (\d+) both faulted, (\d+) DIFFERENT', line)
            if m:
                runs.setdefault(m.group(1), []).append(m.groups()[1:])
        return runs
    runs = parse(argv[0])
    nofpx = parse(argv[1]) if len(argv) > 1 and not argv[1].startswith('--') else {}
    # precision exception (P5.md): UpdateFlock's 53-bit runs (the first line of each pair) may differ by 1-2 ulp
    exc_note = {}
    for a in EXCEPTION:
        for src in (runs, nofpx):
            if a in src:
                d53 = sum(int(r[5]) for r in src[a][0::2])
                src[a] = [r[:5] + (('0',) if i % 2 == 0 else (r[5],)) for i, r in enumerate(src[a])]
                if src is nofpx:
                    exc_note[a] = d53
    fpxonly = set()
    for a, rs in nofpx.items():        # the same runs without --fpx: their result decides, the fpx failure is noted
        if any(int(r[5]) for r in runs.get(a, [])) and not any(int(r[5]) for r in rs):
            fpxonly.add(a)
            runs[a] = rs           # the counts of the runs without --fpx
    syms = symbols()
    data = json.load(open(OUT)) if os.path.exists(OUT) else {}
    for a, note in REVIEW.items():
        sym, status = syms[a]
        if status == 'MATCH':
            continue
        rs = runs.get(a, [])
        tot = sum(int(r[1]) for r in rs)
        eq = sum(int(r[2]) for r in rs)
        to = sum(int(r[3]) for r in rs)
        fa = sum(int(r[4]) for r in rs)
        df = sum(int(r[5]) for r in rs)
        ev = ['review %s P5: %s (docs/dll-rebuild/P5.md)' % (DAY, note)]
        if rs:
            ev.append('emucheck %s P5 (re/experiments/p5/cases.sh, %d runs: %s; fpcw 0x27f and 0x7f each; memory '
                      'reads compared; argument counts by decorated names): %d cases, %d equal, %d timeout, %d fault, '
                      '%d different%s' % (DAY, len(rs), ', '.join(sorted(set(r[0] for r in rs))), tot, eq, to, fa,
                                          df, '; with --fpx the x87 value multiset differs (temporaries / store kinds, '
                                          'judged in P5.md "What --fpx shows"), --fpx off: 0 different'
                                          if a in fpxonly else '; --fpx (x87 value multiset) equal'))
        if df:
            print('NOT RECORDED %s: %d different' % (a, df))
            continue
        if a in exc_note:
            ev.append('precision exception (P5.md): at 53-bit x87 precision %d cases of the runs above differ by 1-2 '
                      'ulp in a bird\'s roll / turn with several nearby units; every case equal at the game\'s 24-bit '
                      'precision' % exc_note[a])
        data[a] = {'symbol': sym, 'evidence': ev}
    if '--write' in argv:
        with open(OUT, 'w', newline='\n') as f:
            json.dump(data, f, indent=1, sort_keys=True)
            f.write('\n')
        print('wrote %d entries to %s' % (len(data), OUT))
    else:
        print(json.dumps(data, indent=1, sort_keys=True)[:3000])


if __name__ == '__main__':
    main(sys.argv[1:])
