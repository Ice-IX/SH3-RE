r"""image_same.py A B [A2 B2 ...] | --dirs DIR_A DIR_B: are two PE images the same code and data?

Byte comparison of two builds of one image with the fields a link writes differently on every run masked out: the
COFF TimeDateStamp, the optional header CheckSum, the TimeDateStamp of the export directory, of every resource
directory table and of every debug directory entry, and the CodeView (RSDS) GUID and age (VS2022's PDB identity).
Everything else (headers, section table, every section's bytes, the PDB file name) must be equal byte for byte.

Used to prove that a change leaves the shipped images unchanged (TEST_PLAN.md T2: the ArgLog instrumentation is
compiled only into the instrumented build).  --dirs compares every *.dll / *.act / *.exe found below DIR_A with the
file of the same relative path below DIR_B (an image missing on one side is a failure).
Exit status 0 = every pair the same.  Reads the files as data only.
"""
import os
import sys

import pefile


def masked(path):
    """The file's bytes with the per-link fields zeroed, and the list of what was masked."""
    data = bytearray(open(path, 'rb').read())
    pe = pefile.PE(data=bytes(data), fast_load=True)
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT'],
                                           pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_RESOURCE'],
                                           pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_DEBUG']])
    spans = []

    def zero(off, n, what):
        data[off:off + n] = bytes(n)
        spans.append(what)

    zero(pe.FILE_HEADER.get_field_absolute_offset('TimeDateStamp'), 4, 'COFF TimeDateStamp')
    zero(pe.OPTIONAL_HEADER.get_field_absolute_offset('CheckSum'), 4, 'CheckSum')
    if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT'):
        zero(pe.DIRECTORY_ENTRY_EXPORT.struct.get_field_absolute_offset('TimeDateStamp'), 4, 'export TimeDateStamp')
    if hasattr(pe, 'DIRECTORY_ENTRY_RESOURCE'):
        todo = [pe.DIRECTORY_ENTRY_RESOURCE]
        while todo:
            d = todo.pop()
            zero(d.struct.get_field_absolute_offset('TimeDateStamp'), 4, 'resource TimeDateStamp')
            for e in d.entries:
                if hasattr(e, 'directory'):
                    todo.append(e.directory)
    for dbg in getattr(pe, 'DIRECTORY_ENTRY_DEBUG', []):
        zero(dbg.struct.get_field_absolute_offset('TimeDateStamp'), 4, 'debug TimeDateStamp')
        off, size = dbg.struct.PointerToRawData, dbg.struct.SizeOfData
        if dbg.struct.Type == 2 and data[off:off + 4] == b'RSDS':        # CodeView: GUID (16) + age (4)
            zero(off + 4, 20, 'CodeView GUID/age')
        elif dbg.struct.Type in (12, 13, 16) and size:   # VC feature / POGO / repro hash: link-time content
            pass                                            # (compared: deterministic for the same objects)
    return bytes(data), spans


def compare(a, b):
    """'' when the same, else a one-line description of the first difference."""
    da, _ = masked(a)
    db, _ = masked(b)
    if len(da) != len(db):
        return 'sizes differ: %d / %d bytes' % (len(da), len(db))
    if da == db:
        return ''
    n = sum(1 for x, y in zip(da, db) if x != y)
    first = next(i for i, (x, y) in enumerate(zip(da, db)) if x != y)
    pe = pefile.PE(a, fast_load=True)
    where = 'headers'
    for s in pe.sections:
        if s.PointerToRawData <= first < s.PointerToRawData + s.SizeOfRawData:
            where = '%s+0x%x (rva 0x%x)' % (s.Name.rstrip(b'\0').decode(), first - s.PointerToRawData,
                                             s.VirtualAddress + first - s.PointerToRawData)
    return '%d byte(s) differ, the first at file offset 0x%x (%s)' % (n, first, where)


def images(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        dn[:] = [d for d in dn if d.lower() not in ('obj', 'tmp')]
        for f in fn:
            if f.lower().endswith(('.dll', '.act', '.exe')):
                p = os.path.join(dp, f)
                out[os.path.relpath(p, root).lower()] = p
    return out


def main(argv):
    pairs = []
    if argv[:1] == ['--dirs'] and len(argv) == 3:
        ia, ib = images(argv[1]), images(argv[2])
        bad = 0
        for k in sorted(set(ia) | set(ib)):
            if k not in ia or k not in ib:
                print('MISSING  %s (only in %s)' % (k, argv[1] if k in ia else argv[2]))
                bad += 1
            else:
                pairs.append((ia[k], ib[k]))
        if not pairs:
            print('no images found')
            return 1
    elif len(argv) >= 2 and len(argv) % 2 == 0:
        bad = 0
        pairs = list(zip(argv[0::2], argv[1::2]))
    else:
        print(__doc__)
        return 2
    for a, b in pairs:
        d = compare(a, b)
        print('%-8s %s%s' % ('SAME' if not d else 'DIFFERS', os.path.basename(a), '' if not d else ': ' + d))
        bad += bool(d)
    print('%d image(s) compared, %d differ' % (len(pairs), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
