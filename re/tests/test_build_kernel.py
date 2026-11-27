"""Functional from-source build of Kernel.dll (re/tools/build_kernel.py) and its interface checker
(re/tools/check_dll.py; docs/dll-rebuild/KERNEL_ASSESSMENT.md "How to build and check").

  * build_kernel.py into a private scratch directory: compile + link exit 0 with 0 unresolved symbols,
    and check_dll passes against the original (exports + ordinals, imports, the 38 exported vftables
    slot by slot, exported data, sections, base);
  * negative checks of check_dll on modified copies of OUR build (never of the original): a swapped
    vftable slot and a changed byte of exported data must each fail, and so must a new export that the
    allow-list (check_dll.ALLOWED_NEW_EXPORTS) does not name;
  * TEMPORARY (GWX-DLL compatibility): check_gwx_collision passes on the default build (sObject::Action's
    child-loop return address ends in 0xe8a0), and fails on a copy with one push of sObject::Action's frame
    removed and on the --no-gwx-collision (free layout) build; it also fails on a copy whose out-of-line
    ComposeTransform has row y back in the old association (same stack shape, other x87 code).

Takes a few seconds (the /GL compiles are fast; code generation runs in link).  Skipped when the toolchain, the SDK libraries or the original DLL are missing.
Run: python -m pytest re/tests/test_build_kernel.py
Environment: RELINK_TMP / RELINK_KEEP (scratch directories, see relinktmp.py); SH3_TOOLS etc. via
toolpaths.py.
"""
import json
import os
import shutil
import struct
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))
sys.path.insert(0, HERE)
import relinktmp  # noqa: E402
import toolpaths  # noqa: E402

TOOL = os.path.join(RE, 'tools', 'build_kernel.py')
LINK = os.path.join(toolpaths.VC71, 'bin', 'link.exe')


def _recipe():
    import build_kernel
    return build_kernel.RECIPES['kernel']


@unittest.skipUnless(os.path.exists(LINK) and os.path.exists(_recipe()['original']) and
                     all(os.path.exists(x) for x in _recipe()['libs']), 'toolchain, SDK or original missing')
class BuildKernel(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.out = relinktmp.mkdtemp('build_kernel_')
        env = dict(os.environ, SH3MATCH_TMP=os.path.join(cls.out, 'tmp'))
        cls.proc = subprocess.run([sys.executable, TOOL, cls.out, '--jobs', '2', '--gwx-collision'], capture_output=True,
                                  text=True, env=env)
        cls.dll = os.path.join(cls.out, 'Kernel.dll')

    def test_build_and_check(self):
        out = self.proc.stdout + self.proc.stderr
        self.assertEqual(self.proc.returncode, 0, out[-4000:])
        self.assertIn('link rc 0, 0 unresolved', out)
        res = json.load(open(os.path.join(self.out, 'check.json')))
        self.assertEqual(res['failures'], [])
        # the original's 637 + the deliberate additions of check_dll.ALLOWED_NEW_EXPORTS (MSAA)
        import check_dll
        extra = len(check_dll.ALLOWED_NEW_EXPORTS['kernel'])
        self.assertEqual(res['counts']['exports'], [637, 637 + extra])
        self.assertEqual(res['counts']['allowed_new_exports'], extra)
        self.assertEqual(res['counts']['vftables'], 38)
        # plus the deliberate new imports of check_dll.ALLOWED_NEW_IMPORTS (KRN-70's device reset retry)
        self.assertEqual(res['counts']['imports'], [93, 93 + len(check_dll.ALLOWED_NEW_IMPORTS.get('kernel', {}))])

    def _modified(self, name, patch):
        import check_dll
        self.assertTrue(os.path.exists(self.dll), 'build failed')
        bad = os.path.join(self.out, name + '.dll')
        shutil.copyfile(self.dll, bad)
        shutil.copyfile(os.path.splitext(self.dll)[0] + '.map', os.path.splitext(bad)[0] + '.map')
        img = check_dll.PE(self.dll)
        data = bytearray(open(bad, 'rb').read())
        patch(img, data)
        with open(bad, 'wb') as f:
            f.write(data)
        return check_dll.check(_recipe()['original'], bad, image='kernel')

    @staticmethod
    def _offset(img, va):
        s = img.section_of(va)
        return s[4] + va - s[1]

    def test_swapped_vftable_slot_fails(self):
        def patch(img, data):
            # swap the first two distinct slots of the first exported vftable that has them
            for name in sorted(img.exports):
                if not name.startswith('??_7'):
                    continue
                import check_dll
                va = img.exports[name][1]
                slots = check_dll.vft_slots(img, va)
                if len(slots) >= 2 and slots[0] != slots[1]:
                    o = self._offset(img, va)
                    struct.pack_into('<II', data, o, slots[1], slots[0])
                    return
            self.fail('no vftable with two distinct slots')
        res = self._modified('bad_vft', patch)
        self.assertTrue(any(f.startswith('vftable ') for f in res['failures']), res['failures'])

    def test_changed_data_fails(self):
        def patch(img, data):
            # one byte of an initialized (raw) exported data item that is not a pointer field
            for name in sorted(img.exports):
                va = img.exports[name][1]
                if name.startswith('??_7') or img.is_code(va):
                    continue
                s = img.section_of(va)
                if va - s[1] >= s[5] or va in img.relocs:
                    continue
                data[self._offset(img, va)] ^= 0x5a
                return
            self.fail('no initialized exported data')
        res = self._modified('bad_data', patch)
        self.assertTrue(any(f.startswith('data ') for f in res['failures']), res['failures'])

    def test_unlisted_new_export_fails(self):
        # the allow-list is the only way an extra export passes: without one of its names, that export fails
        import check_dll
        self.assertTrue(os.path.exists(self.dll), 'build failed')
        saved = dict(check_dll.ALLOWED_NEW_EXPORTS['kernel'])
        try:
            check_dll.ALLOWED_NEW_EXPORTS['kernel'].pop('GetMultiSampling')
            res = check_dll.check(_recipe()['original'], self.dll, image='kernel')
        finally:
            check_dll.ALLOWED_NEW_EXPORTS['kernel'].clear()
            check_dll.ALLOWED_NEW_EXPORTS['kernel'].update(saved)
        self.assertEqual([f for f in res['failures'] if f.startswith('export ')],
                         ['export extra: GetMultiSampling (ordinal 638)'], res['failures'])

    # TEMPORARY (GWX-DLL compatibility): the layout for GWX's SH3Collisions collision-damage fix
    # (check_gwx_collision.py; remove with build_kernel.py's `gwx_collision`)
    def test_gwx_collision_layout(self):
        res = json.load(open(os.path.join(self.out, 'check.json')))
        self.assertEqual(res['gwx_collision']['failures'], [])
        import build_kernel
        a = build_kernel.map_address(os.path.join(self.out, 'Kernel.map'), '?Action@sObject@@UAEXM@Z')
        self.assertEqual((a + 0xc0) & 0xffff, 0xe8a0)

    def _gwx_modified(self, name, patch, func='?Action@sObject@@UAEXM@Z'):
        import check_gwx_collision
        import build_kernel
        bad = os.path.join(self.out, name + '.dll')
        shutil.copyfile(self.dll, bad)
        shutil.copyfile(os.path.splitext(self.dll)[0] + '.map', os.path.splitext(bad)[0] + '.map')
        data = bytearray(open(bad, 'rb').read())
        img = check_gwx_collision.Img(self.dll)
        a = build_kernel.map_address(os.path.join(self.out, 'Kernel.map'), func)
        patch(data, img.pe.get_offset_from_rva(a - img.base))
        with open(bad, 'wb') as f:
            f.write(data)
        return check_gwx_collision.check(_recipe()['original'], bad)['failures']

    def test_gwx_collision_frame_change_fails(self):
        # sObject::Action +0xbc `push edi` (the child call's argument) -> nop: one dword less in the frame
        def patch(data, off):
            self.assertEqual(data[off + 0xbc], 0x57)
            data[off + 0xbc] = 0x90
        f = self._gwx_modified('bad_gwx', patch)
        self.assertTrue(any('differs from the original' in x for x in f), f)
        self.assertTrue(any('call depths differ' in x for x in f), f)

    def test_compose_transform_old_order_fails(self):
        # ComposeTransform's row y put back in the statement form's association, (m11*t1 + m10*t0) + m12*t2
        # (builds before kernel_msaa3, KERNEL_ASSESSMENT.md section 13): the same stack shape, other x87 code
        def patch(data, off):
            y = off + 0x21     # fld [eax+0x14]; fmul [ecx+0x2c]; faddp; fld [eax+0xc]; fmul [ecx+0x24]
            self.assertEqual(bytes(data[y:y + 16]), bytes.fromhex('d94014d8492cdec1d9400cd84924dec1'))
            data[y:y + 16] = bytes.fromhex('d9400cd84924dec1d94014d8492cdec1')
        f = self._gwx_modified('bad_compose', patch, '?ComposeTransform@@YAXAAUTransform3D@@00@Z')
        self.assertTrue(any(x.startswith('?ComposeTransform') and 'differs from the original' in x for x in f), f)
        self.assertFalse(any('stack shape' in x for x in f), f)

    def test_gwx_collision_free_layout_fails(self):
        # the free layout (--no-gwx-collision) puts the child-loop return elsewhere: the check must say so
        out = os.path.join(self.out, 'free')
        env = dict(os.environ, SH3MATCH_TMP=os.path.join(self.out, 'tmp'))
        p = subprocess.run([sys.executable, TOOL, out, '--jobs', '2', '--no-gwx-collision', '--no-check'],
                           capture_output=True, text=True, env=env)
        self.assertEqual(p.returncode, 0, (p.stdout + p.stderr)[-3000:])
        import check_gwx_collision
        f = check_gwx_collision.check(_recipe()['original'], os.path.join(out, 'Kernel.dll'))['failures']
        import build_kernel
        a = build_kernel.map_address(os.path.join(out, 'Kernel.map'), '?Action@sObject@@UAEXM@Z')
        if (a + 0xc0) & 0xffff != 0xe8a0:
            self.assertTrue(any('does not end in e8a0' in x for x in f), f)


if __name__ == '__main__':
    unittest.main()
