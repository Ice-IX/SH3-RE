r"""msiextract.py: unpack the toolchain installers WITHOUT running them (docs/BUILDING.md).

Nothing here executes a downloaded binary: the installers are read as data.  Cabinets are decompressed by
Windows' own cabinet.dll (the FDI API, called through ctypes; it handles LZX / MSZIP and cabinet sets that
span several files), MSI databases are read with olefile, the setup launchers' payloads are parsed here.

  msiextract.py cab CAB DEST [--only REGEX]       a cabinet (set): every file, or those whose name matches
  msiextract.py iexpress EXE DEST [--only REGEX]  an IExpress package (the .NET SDK 1.1 setup.exe): its
                                                  CABINET resource
  msiextract.py isx EXE DEST [--only REGEX]       an InstallShield 9 web launcher (VCToolkitSetup.exe): the
                                                  files of its "InstallShield" overlay (the .msi inside)
  msiextract.py sfxzip EXE DEST [--only REGEX]    a ZIP self-extractor (the WinZip SFX dx9asdk.exe of the
                                                  DirectX 9.0a SDK): the ZIP archive behind its stub
  msiextract.py msi MSI DEST [--only REGEX]       an administrative image of an .msi, as `msiexec /a MSI
                                                  TARGETDIR=DEST` lays it out (source tree of the Directory
                                                  table, long names); --only filters by the relative path.
                                                  Files in cabinets (embedded or next to the .msi) and
                                                  uncompressed files (an uncompressed source tree next to
                                                  the .msi, e.g. the unpacked DirectX 9.0a SDK) both work
  msiextract.py tables MSI                        print the File / Directory / Media table sizes

--only keeps the files whose path (relative to DEST, written with forward slashes) matches REGEX
(case-insensitive search).

Pipeline role: core setup step (build.ps1 uses it to lay out the toolchain folder, SH3_TOOLS).
Needs the olefile package for the msi / tables commands.
"""
import ctypes
import os
import re
import struct
import sys
import tempfile

# ------------------------------------------------------------------ cabinets (cabinet.dll FDI)

_FNALLOC = ctypes.CFUNCTYPE(ctypes.c_void_p, ctypes.c_ulong)
_FNFREE = ctypes.CFUNCTYPE(None, ctypes.c_void_p)
_FNOPEN = ctypes.CFUNCTYPE(ctypes.c_ssize_t, ctypes.c_char_p, ctypes.c_int, ctypes.c_int)
_FNREAD = ctypes.CFUNCTYPE(ctypes.c_uint, ctypes.c_ssize_t, ctypes.c_void_p, ctypes.c_uint)
_FNWRITE = ctypes.CFUNCTYPE(ctypes.c_uint, ctypes.c_ssize_t, ctypes.c_void_p, ctypes.c_uint)
_FNCLOSE = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_ssize_t)
_FNSEEK = ctypes.CFUNCTYPE(ctypes.c_long, ctypes.c_ssize_t, ctypes.c_long, ctypes.c_int)


class _ERF(ctypes.Structure):
    _fields_ = [('erfOper', ctypes.c_int), ('erfType', ctypes.c_int), ('fError', ctypes.c_int)]


class _NOTIFY(ctypes.Structure):
    _fields_ = [('cb', ctypes.c_long), ('psz1', ctypes.c_char_p), ('psz2', ctypes.c_char_p),
                ('psz3', ctypes.c_char_p), ('pv', ctypes.c_void_p), ('hf', ctypes.c_ssize_t),
                ('date', ctypes.c_ushort), ('time', ctypes.c_ushort), ('attribs', ctypes.c_ushort),
                ('setID', ctypes.c_ushort), ('iCabinet', ctypes.c_ushort), ('iFolder', ctypes.c_ushort),
                ('fdie', ctypes.c_int)]


_FNNOTIFY = ctypes.CFUNCTYPE(ctypes.c_ssize_t, ctypes.c_int, ctypes.POINTER(_NOTIFY))
_O_WRONLY, _O_RDWR, _O_CREAT = 1, 2, 0x100


def cab_next(cab):
    """The file name of the cabinet that continues `cab` (CFHEADER szCabinetNext), or None."""
    with open(cab, 'rb') as f:
        d = f.read(1024)
    if d[:4] != b'MSCF':
        raise SystemExit('%s is not a cabinet' % cab)
    flags = struct.unpack_from('<H', d, 30)[0]
    off = 36
    if flags & 4:                                       # cfhdrRESERVE_PRESENT
        cbres = struct.unpack_from('<H', d, off)[0]
        off += 4 + cbres
    names = []
    for bit in (1, 2):                                  # PREV_CABINET, NEXT_CABINET: name + disk
        if flags & bit:
            for k in range(2):
                e = d.index(b'\0', off)
                names.append((bit, d[off:e].decode('mbcs')))
                off = e + 1
    nxt = [n for b, n in names if b == 2]
    return nxt[0] if nxt else None


def extract_cab(cab, dest, want=None, rename=None):
    """Extract the cabinet `cab` (and the cabinets it continues into, from the same folder) to `dest`.
    want(name) -> bool selects files (default all); rename(name) -> relative output path or None (skip).
    Returns [(name in the cabinet, output path)]."""
    dll = ctypes.cdll.LoadLibrary('cabinet.dll')
    files = {}
    nxt = [1]
    out = []
    buffers = {}

    def _open(name, oflag, pmode):
        p = name.decode('mbcs')
        f = open(p, 'r+b' if oflag & (_O_WRONLY | _O_RDWR) and not oflag & _O_CREAT else
                 ('w+b' if oflag & _O_CREAT else 'rb'))
        h = nxt[0]
        nxt[0] += 1
        files[h] = f
        return h

    def _read(h, pv, cb):
        data = files[h].read(cb)
        ctypes.memmove(pv, data, len(data))
        return len(data)

    def _write(h, pv, cb):
        files[h].write(ctypes.string_at(pv, cb))
        return cb

    def _close(h):
        files.pop(h).close()
        return 0

    def _seek(h, dist, whence):
        files[h].seek(dist, whence)
        return files[h].tell()

    def _alloc(cb):
        b = ctypes.create_string_buffer(cb)
        a = ctypes.addressof(b)
        buffers[a] = b
        return a

    def _free(p):
        buffers.pop(p, None)

    def _notify(kind, pn):
        # FDI notification callback: open a destination file for COPY_FILE (0 = skip), close it on
        # CLOSE_FILE_INFO; every other notification is acknowledged with 0
        n = pn.contents
        if kind == 2:                                   # fdintCOPY_FILE
            name = n.psz1.decode('mbcs')
            if want is not None and not want(name):
                return 0
            rel = rename(name) if rename else name
            if rel is None:
                return 0
            path = os.path.join(dest, rel)
            os.makedirs(os.path.dirname(path) or '.', exist_ok=True)
            f = open(path, 'wb')
            h = nxt[0]
            nxt[0] += 1
            files[h] = f
            out.append((name, path))
            return h
        if kind == 3:                                   # fdintCLOSE_FILE_INFO
            files.pop(n.hf).close()
            return 1
        return 0                                        # CABINET_INFO, PARTIAL_FILE, NEXT_CABINET, ENUMERATE

    cbs = [_FNALLOC(_alloc), _FNFREE(_free), _FNOPEN(_open), _FNREAD(_read), _FNWRITE(_write),
           _FNCLOSE(_close), _FNSEEK(_seek)]
    notify = _FNNOTIFY(_notify)
    erf = _ERF()
    dll.FDICreate.restype = ctypes.c_void_p
    dll.FDICopy.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_int, _FNNOTIFY,
                            ctypes.c_void_p, ctypes.c_void_p]
    dll.FDIDestroy.argtypes = [ctypes.c_void_p]
    hfdi = dll.FDICreate(*cbs, ctypes.c_int(1), ctypes.byref(erf))       # cpu80386
    if not hfdi:
        raise SystemExit('FDICreate failed (%d)' % erf.erfOper)
    cab = os.path.abspath(cab)
    folder = os.path.dirname(cab) + os.sep
    try:
        while cab:
            # FDICopy reads one cabinet (and the next ones only to finish a file that spans into them);
            # a file continued from the previous cabinet is a PARTIAL_FILE there and is not copied twice
            ok = dll.FDICopy(hfdi, os.path.basename(cab).encode('mbcs'), folder.encode('mbcs'), 0, notify, None, None)
            if not ok:
                raise SystemExit('%s: FDICopy failed (error %d)' % (cab, erf.erfOper))
            nxt_cab = cab_next(cab)
            cab = os.path.join(os.path.dirname(cab), nxt_cab) if nxt_cab else None
    finally:
        dll.FDIDestroy(hfdi)
        for f in files.values():
            f.close()
    return out


# ------------------------------------------------------------------ setup launchers

def pe_sections(data):
    """([(name, va, vsize, raw offset, raw size)], resource directory RVA) of a PE image in `data`."""
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    nsec, opt = struct.unpack_from('<H12xH', data, lfanew + 6)
    base = lfanew + 24 + opt
    out = []
    for i in range(nsec):
        name, vsize, va, rsize, raw = struct.unpack_from('<8sIIII', data, base + 40 * i)
        out.append((name.rstrip(b'\0').decode('latin1'), va, vsize, raw, rsize))
    rsrc_rva = struct.unpack_from('<I', data, lfanew + 24 + (96 if struct.unpack_from('<H', data, lfanew + 24)[0] == 0x10b else 112) + 8 * 2)[0]
    return out, rsrc_rva


def pe_resource(data, rtype, rname):
    """Bytes of resource rtype / rname (strings or ints) of the PE image in `data` (first language)."""
    secs, rva = pe_sections(data)

    def off(r):
        for name, va, vs, raw, rs in secs:
            if va <= r < va + max(vs, rs):
                return raw + r - va
        raise ValueError('rva %#x outside the sections' % r)

    root = off(rva)

    def entries(d):
        nn, ni = struct.unpack_from('<HH', data, d + 12)
        for k in range(nn + ni):
            nid, tgt = struct.unpack_from('<II', data, d + 16 + 8 * k)
            if nid & 0x80000000:
                s = root + (nid & 0x7fffffff)
                ln = struct.unpack_from('<H', data, s)[0]
                key = data[s + 2:s + 2 + 2 * ln].decode('utf-16-le')
            else:
                key = nid
            yield key, tgt

    def find(d, key):
        for k, tgt in entries(d):
            if (k.upper() if isinstance(k, str) else k) == (key.upper() if isinstance(key, str) else key):
                return tgt
        raise KeyError(key)

    t = find(root, rtype)
    n = find(root + (t & 0x7fffffff), rname)
    lang = next(entries(root + (n & 0x7fffffff)))[1]
    e = root + lang
    drva, size = struct.unpack_from('<II', data, e)
    o = off(drva)
    return data[o:o + size]


def extract_iexpress(exe, dest, want=None):
    """An IExpress package (wextract): the cabinet is the RCDATA resource CABINET."""
    data = open(exe, 'rb').read()
    cab = pe_resource(data, 10, 'CABINET')
    if cab[:4] != b'MSCF':
        raise SystemExit('%s: the CABINET resource is not a cabinet' % exe)
    with tempfile.TemporaryDirectory(dir=dest if os.path.isdir(dest) else None) as tmp:
        p = os.path.join(tmp, 'payload.cab')
        with open(p, 'wb') as f:
            f.write(cab)
        return extract_cab(p, dest, want)


IS_SEED = b'\x13\x35\x86\x07'


def extract_isx(exe, dest, want=None):
    """An InstallShield 9 web launcher (e.g. VCToolkitSetup.exe): behind the PE image an overlay
    "InstallShield\\0", u16 file count, then per file a 312-byte header (name[260], u32 kind, u32, u32 size,
    ..) and the data; kind 2 = encoded: b' = ~(key[i % len] ^ rol4(b)), key = name ^ 13 35 86 07."""
    data = open(exe, 'rb').read()
    secs, _ = pe_sections(data)
    pos = max(raw + rs for n, va, vs, raw, rs in secs)
    if data[pos:pos + 14] != b'InstallShield\0':
        raise SystemExit('%s: no InstallShield overlay at %#x' % (exe, pos))
    count = struct.unpack_from('<H', data, pos + 14)[0]
    pos += 0x2e
    out = []
    for k in range(count):
        name = data[pos:pos + 260].split(b'\0')[0]
        kind, _, size = struct.unpack_from('<III', data, pos + 260)
        body = bytearray(data[pos + 312:pos + 312 + size])
        pos += 312 + size
        nm = name.decode('latin1')
        if want is not None and not want(nm):
            continue
        if kind == 2:
            key = bytes(c ^ IS_SEED[i % 4] for i, c in enumerate(name))
            n = len(key)
            for j in range(n):
                tbl = bytes((~(key[j] ^ (((b << 4) | (b >> 4)) & 0xff))) & 0xff for b in range(256))
                body[j::n] = bytes(body[j::n]).translate(tbl)
        elif kind != 0:
            raise SystemExit('%s: %s: unknown kind %d' % (exe, nm, kind))
        path = os.path.join(dest, nm)
        os.makedirs(dest, exist_ok=True)
        with open(path, 'wb') as f:
            f.write(body)
        out.append((nm, path))
    return out


def extract_sfxzip(exe, dest, want=None):
    """A ZIP self-extractor (e.g. the WinZip SFX dx9asdk.exe): the stub is a PE image, the archive follows
    it (zipfile finds the central directory from the end and corrects the offsets).  Only stored and
    deflated members are accepted; member names that would leave `dest` are refused."""
    import zipfile
    out = []
    root = os.path.abspath(dest)
    with zipfile.ZipFile(exe) as z:
        for info in z.infolist():
            nm = info.filename
            if info.is_dir() or (want is not None and not want(nm)):
                continue
            if info.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
                raise SystemExit('%s: %s: compression method %d not supported' % (exe, nm, info.compress_type))
            path = os.path.abspath(os.path.join(root, *nm.split('/')))
            if os.path.isabs(nm) or not path.startswith(root + os.sep):
                raise SystemExit('%s: member name %r leaves the destination' % (exe, nm))
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with z.open(info) as src, open(path, 'wb') as f:
                while True:
                    b = src.read(1 << 20)
                    if not b:
                        break
                    f.write(b)
            out.append((nm, path))
    return out


# ------------------------------------------------------------------ MSI databases

def _decode_stream_name(name):
    """MSI stream names are stored compressed (two base-64 characters per UTF-16 code unit)."""
    alpha = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._'
    out = []
    for ch in name:
        c = ord(ch)
        if 0x3800 <= c < 0x4800:
            c -= 0x3800
            out.append(alpha[c & 0x3f])
            out.append(alpha[(c >> 6) & 0x3f])
        elif 0x4800 <= c < 0x4840:
            out.append(alpha[c - 0x4800])
        elif c == 0x4840:
            out.append('!')
        else:
            out.append(ch)
    return ''.join(out)


class Msi:
    """Read-only view of an MSI database: string pool, tables, streams."""

    def __init__(self, path):
        import olefile
        self.path = path
        self.ole = olefile.OleFileIO(path)
        self.streams = {}
        for entry in self.ole.listdir(streams=True, storages=False):
            raw = '/'.join(entry)
            self.streams[_decode_stream_name(raw)] = entry
        pool = self._stream('!_StringPool')
        sdata = self._stream('!_StringData')
        cp, = struct.unpack_from('<I', pool, 0)
        self.long_refs = bool(cp & 0x80000000)
        codepage = cp & 0xffff
        enc = 'cp%d' % codepage if codepage else 'latin1'
        self.strings = [None]
        pos = 0
        i = 4
        while i + 4 <= len(pool):
            ln, refs = struct.unpack_from('<HH', pool, i)
            i += 4
            if ln == 0 and refs != 0:                 # a long string: the next entry holds the low word
                ln = (refs << 16) | struct.unpack_from('<H', pool, i)[0]
                refs = struct.unpack_from('<H', pool, i + 2)[0]
                i += 4
            self.strings.append(sdata[pos:pos + ln].decode(enc, 'replace'))
            pos += ln
        self.sref = 3 if self.long_refs else 2
        cols = self._raw_table('_Columns', [('Table', 's'), ('Number', 2), ('Name', 's'), ('Type', 2)])
        self.columns = {}
        for r in cols:
            self.columns.setdefault(r['Table'], []).append((r['Number'] & 0x7fff, r['Name'], r['Type'] & 0xffff))
        for t in self.columns.values():
            t.sort()

    def _stream(self, name):
        return self.ole.openstream(self.streams[name]).read()

    def stream(self, name):
        return self._stream(name)

    def _raw_table(self, name, spec):
        """Rows of table stream !name as dicts; spec = [(column, 's' | byte width)].  MSI tables
        are stored column by column; integers are biased (0 = NULL), strings are pool indices."""
        key = '!' + name
        if key not in self.streams:
            return []
        data = self._stream(key)
        widths = [self.sref if k == 's' else k for n, k in spec]
        rows = len(data) // sum(widths) if widths else 0
        out = [dict() for _ in range(rows)]
        pos = 0
        for (cname, kind), w in zip(spec, widths):
            for r in range(rows):
                v = int.from_bytes(data[pos:pos + w], 'little')
                pos += w
                if kind == 's':
                    out[r][cname] = self.strings[v] if v else None
                elif w == 2:
                    out[r][cname] = None if v == 0 else v - 0x8000
                else:
                    out[r][cname] = None if v == 0 else v - 0x80000000
        return out

    def table(self, name):
        """Rows of table `name`, with the column layout taken from _Columns."""
        spec = []
        for num, cname, ctype in self.columns.get(name, []):
            if ctype & 0x0800:                          # MSITYPE_STRING
                spec.append((cname, 's'))
            else:
                spec.append((cname, 2 if (ctype & 0xff) == 2 else 4))
        return self._raw_table(name, spec)


def _long(name, source=True):
    """DefaultDir / FileName value -> the long (source) name.  The value is short|long, and a DefaultDir
    names target and source as target:source ('.:PROGRA~1|program files', '.:common|.:common'): the last
    |-piece is the long name, its part behind ':' the source directory an administrative image uses."""
    last = name.split('|')[-1]
    if ':' in last:
        t, s = last.split(':', 1)
        return s if source else t
    return last


def admin_paths(msi):
    """{File key: relative path in the administrative image}, {file key: (sequence, size)}, media rows."""
    dirs = {r['Directory']: r for r in msi.table('Directory')}
    cache = {}

    def dpath(d):
        # relative source path of Directory row d (memoised walk up Directory_Parent)
        if d in cache:
            return cache[d]
        r = dirs[d]
        parent = r['Directory_Parent']
        name = _long(r['DefaultDir'])
        if not parent or parent == d:
            p = ''                                      # TARGETDIR (SourceDir)
        else:
            p = dpath(parent)
            if name != '.':
                p = os.path.join(p, name) if p else name
        cache[d] = p
        return p

    comps = {r['Component']: r['Directory_'] for r in msi.table('Component')}
    paths, seq = {}, {}
    for r in msi.table('File'):
        paths[r['File']] = os.path.join(dpath(comps[r['Component_']]), _long(r['FileName'], source=False))
        seq[r['File']] = (r['Sequence'], r['FileSize'])
    return paths, seq, msi.table('Media')


def extract_msi(path, dest, want=None):
    """The administrative image of `path` below `dest`: every file at its source-tree path (what
    `msiexec /a` writes, uncompressed), plus a copy of the .msi itself.  External cabinets are looked up
    next to the .msi, embedded ones (#name) are read from the database's streams.  An uncompressed file
    (File.Attributes msidbFileAttributesNoncompressed 0x2000, or no msidbFileAttributesCompressed 0x4000
    in a package whose summary Word Count lacks bit 1 = compressed) is copied from the same relative path
    next to the .msi (an uncompressed source tree, long names; short-name sources are not supported)."""
    import shutil
    msi = Msi(path)
    paths, seq, media = admin_paths(msi)
    os.makedirs(dest, exist_ok=True)
    out = []
    wanted = {k for k, p in paths.items() if want is None or want(p)}
    words = msi.ole.get_metadata().num_words or 0
    attrs = {r['File']: r['Attributes'] or 0 for r in msi.table('File')}

    def compressed(k):
        a = attrs.get(k, 0)
        if a & 0x2000:
            return False
        return bool(a & 0x4000) or bool(words & 2)
    loose = sorted(k for k in wanted if not compressed(k))
    if loose:
        if words & 1:
            raise SystemExit('%s: uncompressed short-name source trees are not supported' % path)
        srcdir = os.path.dirname(os.path.abspath(path))
        for k in loose:
            src = os.path.join(srcdir, paths[k])
            if not os.path.isfile(src):
                raise SystemExit('%s: uncompressed file %s not found next to the .msi' % (path, paths[k]))
            dst = os.path.join(dest, paths[k])
            os.makedirs(os.path.dirname(dst) or '.', exist_ok=True)
            shutil.copyfile(src, dst)
            out.append((k, dst))
        wanted -= set(loose)
    with tempfile.TemporaryDirectory(dir=dest) as tmp:
        for m in sorted(media, key=lambda r: r['DiskId']):
            cab = m.get('Cabinet')
            if not cab:
                continue
            if cab.startswith('#'):
                p = os.path.join(tmp, cab[1:])
                with open(p, 'wb') as f:
                    f.write(msi.stream(cab[1:]))
            else:
                p = os.path.join(os.path.dirname(os.path.abspath(path)), cab)
            got = extract_cab(p, dest, lambda n: n in wanted, lambda n: paths.get(n))
            out += got
            if cab.startswith('#'):
                os.remove(p)
    missing = sorted(wanted - {n for n, p in out})
    if missing:
        raise SystemExit('%s: %d files not found in its cabinets (uncompressed sources are not supported): %s'
                         % (path, len(missing), ', '.join(paths[k] for k in missing[:5])))
    msi.ole.close()
    shutil.copyfile(path, os.path.join(dest, os.path.basename(path)))
    return out


def main(argv):
    if not argv or argv[0] in ('-h', '--help'):
        print(__doc__)
        return 0
    cmd = argv[0]
    only = re.compile(argv[argv.index('--only') + 1], re.I) if '--only' in argv else None
    want = (lambda n: bool(only.search(n.replace('\\', '/')))) if only else None
    if cmd == 'tables':
        msi = Msi(argv[1])
        paths, seq, media = admin_paths(msi)
        print('%d files, %d media: %s' % (len(paths), len(media), [m.get('Cabinet') for m in media]))
        return 0
    src, dest = argv[1], argv[2]
    fn = {'cab': lambda: extract_cab(src, dest, want), 'iexpress': lambda: extract_iexpress(src, dest, want),
          'isx': lambda: extract_isx(src, dest, want), 'msi': lambda: extract_msi(src, dest, want),
          'sfxzip': lambda: extract_sfxzip(src, dest, want)}[cmd]
    os.makedirs(dest, exist_ok=True)
    out = fn()
    print('%s: %d files -> %s' % (os.path.basename(src), len(out), dest))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
