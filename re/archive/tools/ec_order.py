"""EventCamera.act: our function addresses (relink map) next to the original's (experiment aid).

Usage: ec_order.py <EventCamera.map>
TARGET lists the original .text functions in address order with a substring of one of the
decorated names that can occupy that address (ICF groups: any member).  For each, the address of
the first of our map symbols that contains the substring is printed with `=` when equal.  The
map symbols of our two objects that match no target are listed after (dead in the original or
not identified).
"""
import re
import sys

TARGET = [
    (0x10001000, '?IsActive@sCameraShake'),
    (0x10001020, '?Sub3@@'),
    (0x10001050, '?Clamp@@'),
    (0x10001080, '?OnEvent@IEventListener'),
    (0x10001090, '??0EventPropsClass@@'),
    (0x10001250, '??_GCCopyProp@@'),
    (0x10001270, '??_GCStrProp@@'),
    (0x10001290, '?GetClassID@EventProps'),
    (0x100012a0, '?IsKindOf@EventProps@@'),
    (0x100012d0, '??0EventProps@@QAE@AAV0@@Z'),
    (0x10001330, '?GetRuntimeClass@EventProps@@'),
    (0x10001340, '?ShakeAxis@@'),
    (0x100013c0, '?Apply@sCameraShake'),
    (0x10001440, '?Start@sCameraShake'),
    (0x100016c0, '?Update@sCameraShake'),
    (0x10001700, '?GetClassID@CEventCamera'),
    (0x10001710, '??1CEventCamera@@'),
    (0x100017a0, '?IsKindOf@CEventCamera@@'),
    (0x100017d0, '?GetRuntimeClass@CEventCamera@@'),
    (0x100017e0, '?FindChild@@'),
    (0x10001840, '?Attach@@'),
    (0x100018a0, '?GetEventSetup@'),
    (0x100019f0, '?OnHit@'),
    (0x10001a50, '?Clone@EventProps@@'),
    (0x10001a80, '?CreateInstance@EventPropsClass@@'),
    (0x10001ae0, '??_GEventProps@@'),
    (0x10001b10, '??_GIEventListener@@|??_GCHitListener@@'),
    (0x10001b30, '??_GCEventCamera@@'),
    (0x10001b50, '?StartEvent@'),
    (0x10001f30, '??_GsAutoPointer@@'),
    (0x10001f50, '?Message@CEventCamera@@'),
    (0x10002420, '?OnEvent@CHitListener@@'),
    (0x10002470, '??0CEventCamera@@'),
    (0x10002a50, '?Action@CEventCamera@@'),
    (0x10002be0, '?CreateInstance@CEventCameraClass@@'),
    (0x10002c20, '?GetTarget@CEventCamera@@'),
    (0x10002c40, '?SetLocal@@'),
    (0x10002c70, '??_GEventPropsClass@@|??_GCEventCameraClass@@|??_GRuntimeClass@'),
    (0x10002c90, '??1EvLaunchTorpedo@@'),
    (0x10002dc0, '?Action@EvLaunchTorpedo@@'),
    (0x10002f70, '?Action@EvLaunchDepthCharge@@'),
    (0x10003040, '?Action@EvLaunchShip@@'),
    (0x100030a0, '?Action@EvLaunchPlane@@'),
    (0x100031e0, '?Action@EvLaunchBomb@@'),
    (0x100033f0, '?BeforeRender@EvLaunchBomb@@'),
    (0x10003400, '?IsKindOf@?$TRuntime@VEvLaunchTorpedo@'),
    (0x10003430, '?GetRuntimeClass@?$TRuntime@VEvLaunchTorpedo@'),
    (0x10003440, 'GetClassID@?$TRuntime@VEvLaunchTorpedo@|GetClassID@RuntimeClass@?$TRuntime@VEvLaunchTorpedo@'),
    (0x10003450, 'GetClassID@?$TRuntime@VEvLaunchDepthCharge@|GetClassID@RuntimeClass@?$TRuntime@VEvLaunchDepthCharge@'),
    (0x10003460, '?IsKindOf@?$TRuntime@VEvLaunchDepthCharge@'),
    (0x10003490, '?GetRuntimeClass@?$TRuntime@VEvLaunchDepthCharge@'),
    (0x100034a0, 'GetClassID@?$TRuntime@VEvLaunchShip@|GetClassID@RuntimeClass@?$TRuntime@VEvLaunchShip@'),
    (0x100034b0, '?IsKindOf@?$TRuntime@VEvLaunchShip@'),
    (0x100034e0, '?GetRuntimeClass@?$TRuntime@VEvLaunchShip@'),
    (0x100034f0, '?IsKindOf@?$TRuntime@VEvLaunchPlane@'),
    (0x10003520, '?GetRuntimeClass@?$TRuntime@VEvLaunchPlane@'),
    (0x10003530, 'GetClassID@?$TRuntime@VEvLaunchPlane@|GetClassID@RuntimeClass@?$TRuntime@VEvLaunchPlane@'),
    (0x10003540, 'GetClassID@?$TRuntime@VEvLaunchBomb@|GetClassID@RuntimeClass@?$TRuntime@VEvLaunchBomb@'),
    (0x10003550, '?IsKindOf@?$TRuntime@VEvLaunchBomb@'),
    (0x10003580, '?GetRuntimeClass@?$TRuntime@VEvLaunchBomb@'),
    (0x10003590, '??_G?$TRuntime@VEvLaunchTorpedo|??_G?$TRuntime@VEvLaunchDepthCharge|??_G?$TRuntime@VEvLaunchShip|??_G?$TRuntime@VEvLaunchPlane|??_GEvLaunchDepthCharge|??_GEvLaunchShip|??_GEvLaunchPlane'),
    (0x100035b0, '??_G?$TRuntime@VEvLaunchBomb|??_GEvLaunchBomb'),
    (0x100035d0, '??_GEvLaunchTorpedo@@'),
    (0x100035f0, '??0EvLaunchTorpedo@@QAE@AAV0@@Z'),
    (0x10003650, '?Clone@?$TRuntime@VEvLaunchTorpedo@'),
    (0x10003680, '?CreateInstance@RuntimeClass@?$TRuntime@VEvLaunchTorpedo@'),
    (0x100036f0, '?Clone@?$TRuntime@VEvLaunchDepthCharge@'),
    (0x10003750, '?CreateInstance@RuntimeClass@?$TRuntime@VEvLaunchDepthCharge@'),
    (0x100037a0, '?Clone@?$TRuntime@VEvLaunchShip@'),
    (0x100037f0, '?CreateInstance@RuntimeClass@?$TRuntime@VEvLaunchShip@'),
    (0x10003840, '?Clone@?$TRuntime@VEvLaunchPlane@'),
    (0x100038a0, '?CreateInstance@RuntimeClass@?$TRuntime@VEvLaunchPlane@'),
    (0x10003900, '?Clone@?$TRuntime@VEvLaunchBomb@'),
    (0x10003960, '?CreateInstance@RuntimeClass@?$TRuntime@VEvLaunchBomb@'),
]


def main(argv):
    syms = []
    for line in open(argv[0]):
        m = re.match(r'\s*0001:[0-9a-f]+\s+(\S+)\s+([0-9a-f]{8})\s+.*\s(\S+\.obj)\s*$', line)
        if m and m.group(3) in ('EventCamera.obj', 'EvLaunch.obj'):
            syms.append((int(m.group(2), 16), m.group(1)))
    used = set()
    good = 0
    for addr, pat in TARGET:
        alts = pat.split('|')
        hit = [(a, n) for a, n in syms if any(p in n for p in alts)]
        if not hit:
            print('%08x  --------  %s (missing)' % (addr, pat))
            continue
        hit.sort(key=lambda x: (x[0] != addr, x[0]))
        a, n = hit[0]
        used |= {a for a, _ in hit}
        good += a == addr
        print('%08x  %08x %s %s' % (addr, a, '=' if a == addr else ' ', n[:90]))
    print('%d/%d at the original address' % (good, len(TARGET)))
    extra = sorted({(a, n) for a, n in syms if a not in used and not n.startswith('_$E')})
    for a, n in extra:
        print('  extra %08x %s' % (a, n[:100]))


if __name__ == '__main__':
    main(sys.argv[1:])
