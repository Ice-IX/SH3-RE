"""Print a one-screen summary of one or more PE files (analysis aid).

Usage: python re/tools/peinfo.py IMAGE [IMAGE ...]

For each image: size and SHA-256 prefix, timestamp, linker version, image base and entry
point, the Rich header (product id / build / count), the section table, overlay size,
imported DLLs with import counts, the export count and the PDB path of the debug
directory.  Needs the third-party `pefile` module.
"""
import sys, pefile, hashlib
RICH = {0x5d:'?',}
for p in sys.argv[1:]:
    pe = pefile.PE(p, fast_load=False)
    data = open(p,'rb').read()
    print('=====', p, len(data), hashlib.sha256(data).hexdigest()[:16])
    fh = pe.FILE_HEADER; oh = pe.OPTIONAL_HEADER
    print(' ts=%x linker=%d.%d imagebase=%x entry=%x' % (fh.TimeDateStamp, oh.MajorLinkerVersion, oh.MinorLinkerVersion, oh.ImageBase, oh.AddressOfEntryPoint))
    rh = pe.parse_rich_header()
    if rh:
        v = rh['values']
        for i in range(0,len(v),2):
            comp=v[i]; print('  rich prod=%3d build=%5d count=%d' % (comp>>16, comp&0xffff, v[i+1]))
    for s in pe.sections:
        print('  sec %-8s va=%08x vsz=%08x raw=%08x rsz=%08x' % (s.Name.rstrip(b'\0').decode(errors='replace'), s.VirtualAddress, s.Misc_VirtualSize, s.PointerToRawData, s.SizeOfRawData))
    print('  overlay', len(data) - (max(s.PointerToRawData+s.SizeOfRawData for s in pe.sections)))
    if hasattr(pe,'DIRECTORY_ENTRY_IMPORT'):
        print('  imports:', ', '.join('%s(%d)'%(d.dll.decode(),len(d.imports)) for d in pe.DIRECTORY_ENTRY_IMPORT))
    if hasattr(pe,'DIRECTORY_ENTRY_EXPORT'):
        print('  exports:', len(pe.DIRECTORY_ENTRY_EXPORT.symbols))
    if hasattr(pe,'DIRECTORY_ENTRY_DEBUG'):
        for d in pe.DIRECTORY_ENTRY_DEBUG:
            e=getattr(d,'entry',None)
            if e is not None and hasattr(e,'PdbFileName'): print('  pdb', e.PdbFileName)
