r"""stabcc.py: compile check of stage-2 fixes (docs/stability/STABILITY_FIXES.md, Stability/Stability.h), per TU.

  python re\tools\stabcc.py --baseline FILE.cpp [FILE.cpp ...]   before editing: keep the TU's original object
  python re\tools\stabcc.py FILE.cpp [FILE.cpp ...]              after editing:
      1. compiles the TU as the reference build does (no STAB_ENABLED) and compares the object with the
         baseline (the COFF TimeDateStamp ignored): it must be IDENTICAL, i.e. the fix adds nothing to the
         original code (the macros expand to the original tokens, no line moved);
      2. compiles it with STAB_ENABLED (+ STAB_EXE for an sh3.exe TU, as build_cp.py does) to show the fixed
         code compiles.
Uses the project's build.json (flags, defines, includes, PCH) exactly as the builds do (sh3match.compile_tu).
Objects go to %STABCC_DIR% (default build\stabcc\<file stem>.<ref|base|stab>.obj).  Exit 1 on any failure.
Notes: %STABCC_FLAGS% adds compile flags; a Kernel TU must also pass with STABCC_FLAGS=/GL (the LTCG intermediate
code the Kernel relink compiles; such an object is compared whole, without its TimeDateStamp; from Git Bash set
MSYS2_ENV_CONV_EXCL=STABCC_FLAGS); docs/stability/WRITING_FIXES.md has the rules;
an sh3.exe TU that is a PCH user needs the project's PCH, which compile_tu builds as the builds do."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sh3match  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = os.environ.get('STABCC_DIR') or os.path.join(ROOT, 'build', 'stabcc')


def obj_path(cpp, tag):
    rel = os.path.relpath(os.path.abspath(cpp), ROOT).replace('\\', '_').replace('/', '_')
    return os.path.join(OUT, '%s.%s.obj' % (os.path.splitext(rel)[0], tag))


def compile_one(cpp, out, stab):
    proj_dir, cfg = sh3match.find_build_json(cpp)
    cfg = dict(cfg)
    if os.environ.get('STABCC_FLAGS'):          # extra flags, e.g. /GL for a TU the byte-level layouts compile with LTCG
        cfg['flags'] = cfg['flags'] + ' ' + os.environ['STABCC_FLAGS']
    if stab:
        extra = ['STAB_ENABLED'] + (['STAB_EXE'] if cfg.get('image') == 'sh3exe' else [])
        cfg['defines'] = list(cfg.get('defines') or []) + extra
    # compiled under a temporary name, then renamed (the object's own name is in .debug$S, which body() skips)
    # one fixed name per source file (a /GL object records its own path in the IL; unique per file, so agents
    # compiling different files in parallel do not collide)
    tmp = os.path.join(OUT, 'cur', os.path.basename(obj_path(cpp, 'x'))[:-len('.x.obj')] + '.obj')
    os.makedirs(os.path.dirname(tmp), exist_ok=True)
    for x in (out, tmp):
        if os.path.exists(x):
            os.remove(x)
    try:
        sh3match.compile_tu(os.path.abspath(cpp), proj_dir, cfg, tmp)
        if os.path.exists(tmp):
            os.replace(tmp, out)
    except SystemExit as e:
        print('  compile error: %s' % e)
        return False
    except Exception as e:      # noqa: BLE001
        print('  compile error: %s' % e)
        return False
    if not os.path.exists(out) or not os.path.getsize(out):
        print('  compile failed (no object)')
        return False
    return True


def body(path, norm_labels=False):
    """What the linker takes from the object, without the debug sections (they carry the PCH signature and
    paths, which differ per compile): every other section's name, flags, raw bytes and relocations, and the
    symbol table with section numbers mapped to the kept sections."""
    import struct
    b = open(path, 'rb').read()
    if b[:4] == b'\0\0\xff\xff':
        # an LTCG (/GL) anonymous object: the IL as a whole, without the header's TimeDateStamp
        return b[:8] + b'\0\0\0\0' + b[12:]
    nsec, _, symptr, nsym, opt = struct.unpack_from('<HIIIH', b, 2)
    strtab = symptr + nsym * 18
    out, index = [], {}
    for k in range(nsec):
        o = 20 + opt + k * 40
        name = b[o:o + 8].rstrip(b'\0')
        size, ptr, rel, _, nrel, _, ch = struct.unpack_from('<IIIIHHI', b, o + 16)
        if name.startswith(b'.debug'):
            continue
        index[k + 1] = len(out) + 1
        out.append((name, ch, b[ptr:ptr + size] if ptr else size, b[rel:rel + nrel * 10]))
    syms, i = [], 0
    while i < nsym:
        e = b[symptr + i * 18: symptr + i * 18 + 18]
        if e[:4] == b'\0\0\0\0':
            nm = b[strtab + struct.unpack_from('<I', e, 4)[0]:].split(b'\0', 1)[0]
        else:
            nm = e[:8].rstrip(b'\0')
        val, sec, typ, cls, aux = struct.unpack_from('<IhHBB', e, 8)
        if norm_labels and cls == 3 and len(nm) > 2 and nm[:1] == b'$' and nm[1:2] in b'LT' and nm[2:].isdigit():
            nm = nm[:2] + b'#'      # local label: its number moves with any #include, the image has no such names
        if sec <= 0 or sec in index:
            syms.append((nm, val, index.get(sec, sec), typ, cls,
                         b[symptr + (i + 1) * 18: symptr + (i + 1 + aux) * 18]))
        i += 1 + aux
    return repr((out, syms))


def undefined(path):
    """The object's undefined external symbol names."""
    import struct
    b = open(path, 'rb').read()
    nsec, _, symptr, nsym, opt = struct.unpack_from('<HIIIH', b, 2)
    strtab = symptr + nsym * 18
    out, i = [], 0
    while i < nsym:
        e = b[symptr + i * 18: symptr + i * 18 + 18]
        if e[:4] == b'\0\0\0\0':
            nm = b[strtab + struct.unpack_from('<I', e, 4)[0]:].split(b'\0', 1)[0]
        else:
            nm = e[:8].rstrip(b'\0')
        val, sec, typ, cls, aux = struct.unpack_from('<IhHBB', e, 8)
        if sec == 0 and cls == 2:
            out.append(nm.decode('latin1'))
        i += 1 + aux
    return out


def main(argv):
    base = '--baseline' in argv
    files = [a for a in argv if not a.startswith('--')]
    if not files:
        print(__doc__)
        return 2
    os.makedirs(OUT, exist_ok=True)
    bad = 0
    for cpp in files:
        print(cpp)
        if base:
            ok = compile_one(cpp, obj_path(cpp, 'base'), False)
            print('  baseline %s' % ('written' if ok else 'FAILED'))
            bad += not ok
            continue
        if not os.path.exists(obj_path(cpp, 'base')):
            print('  no baseline (run --baseline on the unedited file first)')
            bad += 1
            continue
        if not compile_one(cpp, obj_path(cpp, 'ref'), False):
            bad += 1
            continue
        same = body(obj_path(cpp, 'ref')) == body(obj_path(cpp, 'base'))
        labels = not same and body(obj_path(cpp, 'ref'), True) == body(obj_path(cpp, 'base'), True)
        print('  reference compile: %s' % ('IDENTICAL to the baseline' if same else
                                           'IDENTICAL except local label numbers ($L/$T: an #include shifts them; '
                                           'they carry no code)' if labels else
                                           'DIFFERS from the baseline'))
        same = same or labels
        bad += not same
        ok = compile_one(cpp, obj_path(cpp, 'stab'), True)
        print('  STAB_ENABLED compile: %s' % ('ok' if ok else 'FAILED'))
        bad += not ok
        if ok and sh3match.find_build_json(cpp)[1].get('image') == 'sh3exe':
            # sh3.exe: link meets imports in object order, so an import the object did not reference before
            # reorders the import table (build_cp.py fails): call it through Stability.cpp instead
            new = sorted(set(undefined(obj_path(cpp, 'stab'))) - set(undefined(obj_path(cpp, 'ref'))))
            new = [n for n in new if n.startswith('__imp_')]
            if new:
                print('  NEW IMPORT REFERENCES (not allowed in an sh3.exe TU; see Stability.h StabFileSize): %s'
                      % ', '.join(new))
                bad += 1
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
