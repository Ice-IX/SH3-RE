r"""compare_image.py REF NEW [--ref-map M] [--new-map M] [--json OUT] [--verbose]: the stage-3a interface comparison
of one image built by VS2022 (NEW) with the same image built by VC7.1, the v2.0 / stage-2 build (REF)
(docs/modernization/STAGE3A_WORKPLAN.md section 6, step 2).

re/tools/check_dll.py compares a VC7.1 rebuild with the 1.4b original; between two toolchains most of its failures are
expected (another CRT, ??_E for ??_G, ...).  This script sorts the differences instead:

  header    Machine, ImageBase, the DLL flag, Subsystem must be equal; DllCharacteristics and the section list are
            reported (VS2022 adds NX / .gfids-style sections)
  exports   names, ordinals and kind (code / data) must be equal; every missing or extra name and every moved ordinal
            is a failure
  imports   the non-CRT DLLs must import the same names.  An import that only one side has is "CRT" when every
            reference to it lies in a CRT object of that side's map (msvcrt / libcmt / vcruntime / ucrt / ...: the CRT
            startup and its helpers), else it is a failure, except for the "notes": the 2003 static D3DX
            library's imports (ref) against d3dx9_43.dll (new: decision 2), and a new import of one of the game's own
            DLLs (an inline or implicit member VC7.1 expanded in place and VS2022 calls).  The CRT DLLs themselves (msvcr71 / msvcp71 against
            vcruntime140 / ucrtbase / api-ms-win-crt-* / msvcp140) are listed by name, not compared
  vftables  every exported ??_7 vftable: the same slot count, and slot by slot the same function by its map name
            (??_G (scalar deleting destructor, VC7.1) = ??_E (vector deleting destructor, VS2022 for exported classes);
            an import thunk is named by its import, the CRT DLL left out: _purecall = _purecall)
  data      every other exported data item: the extent (up to the next map name) is listed when it differs
Exit status 1 on any failure.  Both images are read as data only.
"""
import argparse
import bisect
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 're', 'tools'))
import check_dll  # noqa: E402

CRT_DLL = re.compile(r'^(msvcr\d+|msvcp\d+|msvcrt|vcruntime\d+|ucrtbase|api-ms-win-crt-.*)\.dll$', re.I)
# the object column of a link map: CRT library objects ("MSVCRT:dll_dllmain.obj", "LIBCMT:...", "libvcruntime:...")
CRT_OBJ = re.compile(r'^(msvcrt|msvcprt|libcmt|libcpmt|libvcruntime|libucrt|vcruntime|ucrt|msvcmrt|oldnames|'
                     r'libcmtd|msvcrtd)[^:]*:', re.I)
# the game's own DLLs: an import from one of them that only the VS2022 image has is a note, not a failure (inlining
# differs; the comparison of that DLL's own exports covers the interface)
OUR_DLLS = {'kernel.dll', 'property.dll', 'statemachine.dll', 'messagenet.dll', 'filemanager.dll', 'utils.dll',
            'simdata.dll', 'missionengine.dll', 'drawlib.dll', 'intro.dll'}
MAPOBJ = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:(f)\s+)?(?:(i)\s+)?(\S+)\s*$', re.I)


def read_map_objs(path):
    """[(va, name, obj, is_function)] of a map's symbols in real sections."""
    out = []
    for line in open(path, encoding='latin1'):
        m = MAPOBJ.match(line)
        if m and int(m.group(1), 16) > 0:
            out.append((int(m.group(4), 16), m.group(3), m.group(7), bool(m.group(5))))
    return out


class Side:
    def __init__(self, path, map_path):
        self.img = check_dll.PE(path)
        if not self.img.relocs:     # an .exe without base relocations (sh3.exe): every code dword that is an IAT slot
            self.img.relocs = self._iat_refs()   # address stands in for a relocation (a call / jmp / mov [slot])
        self.map = read_map_objs(map_path) if map_path and os.path.exists(map_path) else []
        for va, name, _, _ in self.map:
            self.img.add_name(va, name)
        code = sorted((va, obj) for va, name, obj, f in self.map if self.img.is_code(va))
        self._code_va = [c[0] for c in code]
        self._code_obj = [c[1] for c in code]

    def _iat_refs(self):
        out = set()
        slots = set(self.img.iat)
        for name, va, size, chars, raw, rawsize in self.img.sections:
            if not chars & check_dll.SCN_EXEC:
                continue
            data = self.img.raw[raw:raw + rawsize]
            for i in range(len(data) - 3):
                if int.from_bytes(data[i:i + 4], 'little') in slots:
                    out.add(va + i)
        return out

    def obj_at(self, va):
        i = bisect.bisect_right(self._code_va, va) - 1
        return self._code_obj[i] if i >= 0 else None

    def import_users(self, key):
        """The map objects whose code refers to the IAT slot of import 'dll!name'."""
        slots = [s for s, k in self.img.iat.items() if k == key]
        users = set()
        for r in self.img.relocs:
            if self.img.u32(r) in slots:
                users.add(self.obj_at(r) if self.img.is_code(r) else '<data>')
        return users


def norm_slot(names):
    out = set()
    for n in names:
        if n.startswith('imp:'):
            dll, _, fn = n[4:].partition('!')
            out.add('imp:' + (fn if CRT_DLL.match(dll) else n[4:]))
        else:
            out.add(n.replace('??_G', '??_E', 1) if n.startswith('??_G') else n)
    return out


def compare(ref_path, new_path, ref_map=None, new_map=None):
    R, N = Side(ref_path, ref_map), Side(new_path, new_map)
    fail, note, info = [], [], []
    rp, np_ = R.img.pe, N.img.pe
    # --- header
    for what, a, b in (('ImageBase', R.img.base, N.img.base),
                       ('Machine', rp.FILE_HEADER.Machine, np_.FILE_HEADER.Machine),
                       ('DLL flag', rp.FILE_HEADER.Characteristics & 0x2000, np_.FILE_HEADER.Characteristics & 0x2000),
                       ('Subsystem', rp.OPTIONAL_HEADER.Subsystem, np_.OPTIONAL_HEADER.Subsystem)):
        (info if a == b else fail).append('header %s: ref 0x%x, new 0x%x' % (what, a, b))
    info.append('header DllCharacteristics: ref 0x%04x, new 0x%04x' % (rp.OPTIONAL_HEADER.DllCharacteristics,
                                                                          np_.OPTIONAL_HEADER.DllCharacteristics))
    info.append('sections: ref %s; new %s' % (' '.join(s[0] for s in R.img.sections),
                                              ' '.join(s[0] for s in N.img.sections)))
    # --- exports
    re_, ne = R.img.exports, N.img.exports
    for n in sorted(set(re_) - set(ne)):
        fail.append('export missing: %s (ordinal %d)' % (n, re_[n][0]))
    for n in sorted(set(ne) - set(re_)):
        fail.append('export extra: %s (ordinal %d)' % (n, ne[n][0]))
    moved = [n for n in sorted(set(re_) & set(ne)) if re_[n][0] != ne[n][0]]
    for n in moved:
        fail.append('export ordinal: %s ref %d, new %d' % (n, re_[n][0], ne[n][0]))
    for n in sorted(set(re_) & set(ne)):
        a, b = R.img.is_code(re_[n][1]), N.img.is_code(ne[n][1])
        if a != b:
            fail.append('export kind: %s ref %s, new %s' % (n, 'code' if a else 'data', 'code' if b else 'data'))
    info.append('exports: ref %d, new %d, equal names %d, ordinals moved %d'
                % (len(re_), len(ne), len(set(re_) & set(ne)), len(moved)))
    # --- imports
    crt = {'ref': {}, 'new': {}}
    for side, S in (('ref', R), ('new', N)):
        for dll, names in S.img.imports.items():
            if CRT_DLL.match(dll):
                crt[side][dll] = sorted(names)
    for dll in sorted(set(R.img.imports) | set(N.img.imports)):
        if CRT_DLL.match(dll):
            continue
        a, b = R.img.imports.get(dll, set()), N.img.imports.get(dll, set())
        for side, S, only in (('ref', R, a - b), ('new', N, b - a)):
            for n in sorted(only):
                users = S.import_users('%s!%s' % (dll, n))
                if users and all(u and CRT_OBJ.match(u) for u in users):
                    info.append('import only in %s (CRT: %s): %s!%s' % (side, ', '.join(sorted(users)), dll, n))
                elif side == 'ref' and users and all(u and u.lower().startswith('d3dx9:') for u in users):
                    note.append('import only in ref (the 2003 static D3DX library; now d3dx9_43.dll, decision 2): '
                                '%s!%s' % (dll, n))
                elif side == 'new' and dll == 'd3dx9_43.dll':
                    note.append('import only in new (d3dx9_43.dll, decision 2): %s!%s (used by %s)'
                                % (dll, n, ', '.join(sorted(str(u) for u in users))))
                elif side == 'new' and users and all(str(u).lower().endswith('ftol_compat.obj') for u in users):
                    # vs\shared\ftol_compat.cpp's [Debug] FtolLog (the ini read and FtolLog.log; off by default)
                    note.append('import only in new ([Debug] FtolLog, ftol_compat.obj): %s!%s' % (dll, n))
                elif side == 'new' and dll in OUR_DLLS:
                    # an inline / implicit member of an exported class that VC7.1 expanded in place and VS2022 calls
                    # (or an out-of-line copy it keeps): the export exists in both builds of that DLL, whose own
                    # comparison covers it
                    note.append('import only in new (an existing export of ours that VS2022 calls): %s!%s (used by %s)'
                                % (dll, n, ', '.join(sorted(str(u) for u in users)) or 'nothing'))
                else:
                    fail.append('import only in %s: %s!%s (used by %s)' % (side, dll, n,
                                ', '.join(sorted(str(u) for u in users)) or 'nothing'))
    rc = set(n for v in crt['ref'].values() for n in v)
    nc = set(n for v in crt['new'].values() for n in v)
    info.append('CRT DLLs: ref %s; new %s' % (', '.join('%s(%d)' % (d, len(v)) for d, v in sorted(crt['ref'].items())),
                                              ', '.join('%s(%d)' % (d, len(v)) for d, v in sorted(crt['new'].items()))))
    info.append('CRT names only in ref: %s' % ' '.join(sorted(rc - nc)))
    info.append('CRT names only in new: %s' % ' '.join(sorted(nc - rc)))
    # --- vftables and data
    nvft = ndata = 0
    for n in sorted(set(re_) & set(ne)):
        va_r, va_n = re_[n][1], ne[n][1]
        if n.startswith('??_7'):
            nvft += 1
            sr, sn = check_dll.vft_slots(R.img, va_r), check_dll.vft_slots(N.img, va_n)
            if len(sr) != len(sn):
                fail.append('vftable %s: %d slots in ref, %d in new' % (n, len(sr), len(sn)))
            for i, (a, b) in enumerate(zip(sr, sn)):
                ia, ib = norm_slot(R.img.identity(a)), norm_slot(N.img.identity(b))
                if not ia or not ib:
                    info.append('vftable %s slot %d: unnamed (ref %s, new %s)' % (n, i, sorted(ia), sorted(ib)))
                elif not (ia & ib):
                    fail.append('vftable %s slot %d: ref %s, new %s' % (n, i, sorted(ia), sorted(ib)))
        elif not R.img.is_code(va_r):
            ndata += 1
            er = (R.img.next_named(va_r) or va_r) - va_r
            en = (N.img.next_named(va_n) or va_n) - va_n
            if er != en:
                info.append('data %s: extent ref %d, new %d (to the next map name)' % (n, er, en))
    info.append('vftables compared %d, data exports %d' % (nvft, ndata))
    return {'failures': fail, 'notes': note, 'info': info}


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('ref')
    ap.add_argument('new')
    ap.add_argument('--ref-map')
    ap.add_argument('--new-map')
    ap.add_argument('--json')
    ap.add_argument('--verbose', action='store_true')
    a = ap.parse_args(argv)
    new_map = a.new_map or os.path.splitext(a.new)[0] + '.map'
    ref_map = a.ref_map or os.path.splitext(a.ref)[0] + '.map'
    res = compare(a.ref, a.new, ref_map, new_map)
    for line in res['info'] if a.verbose else [l for l in res['info'] if not l.startswith(('import only', 'data '))]:
        print('info', line)
    for line in res['notes']:
        print('note', line)
    for line in res['failures']:
        print('FAIL', line)
    print('%s: %d failure(s)' % ('FAILED' if res['failures'] else 'OK', len(res['failures'])))
    if a.json:
        json.dump(res, open(a.json, 'w'), indent=1)
    return 1 if res['failures'] else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
