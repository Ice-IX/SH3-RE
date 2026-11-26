r"""argrun.py BUILD: re/experiments/eosA/argaudit.py over N4's images, with the hooked functions that are not (yet)
FUNC-EQ records (they were MATCH before the community-patch hooks) added to the audited set, so every call of
every hooked function is compared with the Steam original.  BUILD as argaudit's (BUILD\<image>\<dll> + map)."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, r'E:\SH3\re\experiments\eosA')
sys.path.insert(0, r'E:\SH3\re\tools')
import progress  # noqa: E402
import argaudit  # noqa: E402

EXTRA = {
    'camerabehavior': {'100025f0': '?Action@CCameraEffects@@UAEXM@Z'},
    'sh3collisions': {'10001460': '?GetDamage@sAmmoDamageInfo@@UAEMMMH@Z'},
    'sh3sound': {'10006340': '?Speak@SdSpeechCtl@@UAEXPAD@Z'},
    'filemanager': {'10007950': '?SetUserPath@@YAHXZ', '10005c50': '?NewSection@CIniFile@@IAEXPADHHH@Z'},
}
_orig = progress.func_eq_entries


def func_eq_entries(image):
    d = dict(_orig(image))
    for k, s in EXTRA.get(image, {}).items():
        d.setdefault(k, {'symbol': s})
    return d


progress.func_eq_entries = func_eq_entries
if __name__ == '__main__':
    argaudit.main(sys.argv[1:2] + list(EXTRA) + sys.argv[2:])
