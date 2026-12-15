"""Hand-made inputs for small Utils / SimData / EffectManagers functions (p3emu.py P3_GEN).
`python gen_misc.py` prints the emucheck options of the fake CIniFile (ini_opts.txt)."""
import os
import struct

BASE = 0x50000000


def gen_shortstr(rng, case, regs, args, ov):
    """arg0: a string of 0..63 characters (or null in a fifth of the cases)."""
    n = rng.randint(0, 63)
    ov[BASE] = bytes(rng.randint(0x21, 0x7e) for _ in range(n)) + b'\0'
    args[0] = BASE if rng.random() > 0.2 else 0


def f32(*v):
    return struct.pack('<%df' % len(v), *v)


def gen_el_action(rng, case, regs, args, ov):
    """EffectLauncher::Action(dt): this at BASE (+0x2c target, +0x40 delay, +0x44 dir, +0x50 pos, +0x5c object,
    +0x60 started, +0x64 start y); the target at BASE+0x1000 (+0x60 local y, +0x6c world); the object's vtable
    (+0x14 Clone) points into generated code memory (stubbed, returns a generated pointer)."""
    this = bytearray(0x68)
    struct.pack_into('<I', this, 0, BASE + 0x3100)      # vtable (DeleteMe slot +0x28 -> generated code)
    ov[BASE + 0x3100] = struct.pack('<16I', *[0x3f200000 + 0x40 * i for i in range(16)])
    tgt = BASE + 0x1000 if rng.random() > 0.1 else 0
    obj = BASE + 0x2000 if rng.random() > 0.1 else 0
    y = rng.uniform(-2, 2)
    struct.pack_into('<I', this, 0x2c, tgt)
    struct.pack_into('<f', this, 0x40, rng.uniform(-0.5, 0.5))
    this[0x44:0x5c] = f32(*[rng.uniform(-3, 3) for _ in range(6)])
    struct.pack_into('<I', this, 0x5c, obj)
    this[0x60] = rng.choice((0, 1))
    struct.pack_into('<f', this, 0x64, y + rng.uniform(-0.3, 0.5))
    ov[BASE] = bytes(this)
    t = bytearray(0xa0)
    t[0x3c:0x9c] = f32(*[rng.uniform(-3, 3) for _ in range(24)])
    struct.pack_into('<f', t, 0x60, y)
    ov[BASE + 0x1000] = bytes(t)
    ov[BASE + 0x2000] = struct.pack('<I', BASE + 0x3000)
    ov[BASE + 0x3000] = struct.pack('<6I', *[0x3f100000 + 0x40 * i for i in range(6)])
    regs['ecx'] = BASE
    args[0] = struct.unpack('<I', f32(rng.uniform(0, 0.4)))[0]


def vt(addr, n, code):
    """a vtable at addr of n slots pointing into generated code memory (stubbed indirect calls)."""
    return {addr: struct.pack('<%dI' % n, *[code + 0x40 * i for i in range(n)])}


def gen_owner(rng, case, regs, args, ov):
    """Execute(owner, args) of the state-machine actions: owner at BASE with a vtable (slot +0x38: the
    owner object getter, stubbed), args a short string or null (a fifth)."""
    ov[BASE] = struct.pack('<I', BASE + 0x100)
    ov.update(vt(BASE + 0x100, 32, 0x3f300000))
    s = rng.choice((b'', b'1', b'2 3', b'Flood_Compartment_1', b'abc_def', b'12.5', b'-3', b'0 7'))
    ov[BASE + 0x400] = s + b'\0'
    # a manager object for FindByID's --ret-of (BASE+0x800, vtable BASE+0x900 -> code 0x3f400000 + 0x40*i)
    ov[BASE + 0x800] = struct.pack('<I', BASE + 0x900) + bytes(0x44) + \
        struct.pack('<I', rng.choice((0, BASE + 0x6000))) + bytes(0xb4)     # +0x48 the proxy's light effect
    ov.update(vt(BASE + 0x900, 32, 0x3f400000))
    args[0] = BASE
    args[1] = BASE + 0x400 if rng.random() > 0.2 else 0
    # a damage-state object for the condition actions (--set DMGSTATE=0x50006000): vtable, +0x4c hull with the
    # hit points at +0xb4 / +0xb8 (floats)
    ov[BASE + 0x6000] = struct.pack('<I', BASE + 0x900) + bytes(0x48) + struct.pack('<I', BASE + 0x6100)
    hp = rng.uniform(1, 1000)
    ov[BASE + 0x6100 + 0xb4] = struct.pack('<ff', hp, hp * rng.uniform(0, 1))
    s2 = rng.choice((b'', b'50', b'100', b'0', b'33.3', b'99.99', b'abc'))
    if rng.random() < 0.5:
        ov[BASE + 0x400] = s2 + b'\0'


def gen_mgr_dtor(rng, case, regs, args, ov):
    """~InteriorEffectsManager: this at BASE (vtable BASE+0x900): 30 object slots at +0x50 (some null; objects
    with vtables), +0xd8 categories (0..3 entries of 0xc bytes, first dword an allocated pointer or null),
    +0xdc count, +0xd0 map head node."""
    this = bytearray(0xe8)
    struct.pack_into('<I', this, 0, BASE + 0x900)
    for i in range(30):
        struct.pack_into('<I', this, 0x50 + 4 * i, BASE + 0x2000 + 0x40 * i if rng.random() < 0.5 else 0)
        ov[BASE + 0x2000 + 0x40 * i] = struct.pack('<I', BASE + 0x900)
    n = rng.randint(0, 3)
    struct.pack_into('<IiI', this, 0xd8, BASE + 0x3000 if n or rng.random() < 0.5 else 0, n, 0)
    ov[BASE + 0x3000] = b''.join(struct.pack('<III', rng.choice((0, BASE + 0x4000)), 0, 0) for _ in range(3))
    struct.pack_into('<I', this, 0xd0, BASE + 0x5000)
    ov[BASE + 0x5000] = struct.pack('<III', BASE + 0x5000, BASE + 0x5000, BASE + 0x5000)
    ov[BASE] = bytes(this)
    ov.update(vt(BASE + 0x900, 32, 0x3f400000))
    regs['ecx'] = BASE


def gen_lecopy(rng, case, regs, args, ov):
    """CLightEffect copy ctor: the source (arg0) at BASE+0x1000: +0x40, +0x48 sets (8 bytes each), +0x4c count
    (0..4; the null-pointer case too), +0x50."""
    src = bytearray(struct.pack('<I', BASE + 0x900) * 0x18)
    n = rng.randint(0, 4)
    struct.pack_into('<IIi', src, 0x48, BASE + 0x2000 if rng.random() > 0.2 else 0, n, rng.randint(0, 9))
    ov[BASE + 0x1000] = bytes(src)
    ov[BASE + 0x2000] = bytes(rng.getrandbits(8) for _ in range(0x40))
    ov.update(vt(BASE + 0x900, 32, 0x3f400000))
    regs['ecx'] = BASE
    args[0] = BASE + 0x1000


TYPES = list(range(0, 14)) + list(range(100, 105)) + list(range(200, 203)) + list(range(300, 307)) + \
    list(range(400, 408)) + [14, 105, 203, 307, 408, 500, -1]


def gen_cmp(rng, case, regs, args, ov):
    """qsort comparators ComparePlatforms / CompareRosters(a, b): a, b -> pointer -> object with m_eType at +0xc
    (every category; same type, same category, other category; a few out-of-category types)."""
    t1 = rng.choice(TYPES)
    r = rng.random()
    t2 = t1 if r < 0.3 else (rng.choice([t for t in TYPES if t // 100 == t1 // 100]) if r < 0.7 else rng.choice(TYPES))
    if rng.random() < 0.2:      # categories 5 / 6 (no order table): different types, the final strcmp
        t1, t2 = rng.choice(((105, 203), (14, -1), (500, 14), (306, 105), (-5, 600)))
    same = rng.random() < 0.3
    for i, t in enumerate((t1, t2)):
        ov[BASE + 0x10 * i] = struct.pack('<I', BASE + 0x100 + 0x100 * i)
        nm = b'Name' if same else rng.choice((b'Na', b'Name', b'Namf', b'Nb', b'Nam'))
        o = BASE + 0x100 + 0x100 * i       # +8 m_szClassName (char *), +0xc m_eType
        ov[o] = struct.pack('<4I', 0, 0, o + 0x10, t & 0xffffffff) + nm + b'\0'
    args[0], args[1] = BASE, BASE + 0x10


def gen_ctl_list(rng, case, regs, args, ov):
    """InteriorEffectsManager::PlayEffect(obj, mode): obj at BASE+0x1000 (+0x1c name, +0x24 controllers,
    +0x2c parent, +0x30 child, +0x34 sibling, +0xa0 render-controller list); controllers are objects with a
    vtable at BASE+0x900 (generated code, IsKindOf answered by --ret-of per slot address) chained by +4.
    mode 0..3 (3: no case)."""
    def chain(at, n):
        first = 0
        for i in reversed(range(n)):
            o = at + 0x400 * i
            ov[o] = struct.pack('<II', BASE + 0x900, first) + bytes(0x80) + b'\0' * 0x200 + bytes([rng.randint(0, 1)])
            first = o
        return first
    obj = bytearray(0xa4)
    struct.pack_into('<I', obj, 0x1c, BASE + 0x40)
    struct.pack_into('<I', obj, 0x24, chain(BASE + 0x10000, rng.randint(0, 3)))
    struct.pack_into('<I', obj, 0x2c, rng.choice((0, BASE + 0x3000)))
    struct.pack_into('<I', obj, 0x30, rng.choice((0, BASE + 0x4000)))      # child
    struct.pack_into('<I', obj, 0x34, rng.choice((0, BASE + 0x5000)))      # sibling
    struct.pack_into('<I', obj, 0xa0, chain(BASE + 0x20000, rng.randint(0, 3)))
    ov[BASE + 0x1000] = bytes(obj)
    ov[BASE + 0x40] = b'$GenTest\0'
    ov.update(vt(BASE + 0x900, 32, 0x3f400000))
    args[0] = BASE + 0x1000 if rng.random() > 0.1 else 0
    args[1] = rng.randint(0, 3)


def gen_center(rng, case, regs, args, ov):
    """CUnitGroup::ComputeCenterPoint(center, radius): this +0x28 unit pointers, +0x2c count (0..9), +0x34
    leader; CUnit +8 dX, +0x10 dZ (double), +0x18 fY (float)."""
    n = rng.randint(0, 9)
    this = bytearray(0x40)
    struct.pack_into('<IiII', this, 0x28, BASE + 0x100, n, 0, BASE + 0x1000)
    ov[BASE] = bytes(this)
    ov[BASE + 0x100] = struct.pack('<%dI' % max(n, 1), *([BASE + 0x2000 + 0x40 * i for i in range(n)] or [0]))
    lx, lz = rng.uniform(-1e5, 1e5), rng.uniform(-1e5, 1e5)
    ov[BASE + 0x1000] = bytes(8) + struct.pack('<ddf', lx, lz, rng.uniform(-50, 50))
    for i in range(n):
        ov[BASE + 0x2000 + 0x40 * i] = bytes(8) + struct.pack('<ddf', lx + rng.uniform(-3e3, 3e3),
                                                                lz + rng.uniform(-3e3, 3e3), rng.uniform(-50, 50))
    regs['ecx'] = BASE
    args[0], args[1] = BASE + 0x3000, BASE + 0x3100


MISSION_VECS = (0x27a0, 0x27b0, 0x27c0, 0x27d0, 0x27e0, 0x2820)


def gen_savelayer(rng, case, regs, args, ov):
    """CMission::SaveLayer(ini, section, layer): this at BASE (0x2900 bytes of dwords = BASE+0x5000, an object
    vtable, so embedded objects such as m_editorParams have one); the TVectors at MISSION_VECS {data, size} with
    0..4 elements; elements: vtable BASE+0x5000, +4 m_lTypeID 0/1, +0x34 leader, +0x4c type (ordnance or not);
    ini at BASE+0x4000 (vtable BASE+0x4100).  layer 0..5."""
    m = bytearray(struct.pack('<I', BASE + 0x5000) * (0x2900 // 4))
    el = BASE + 0x8000
    for k, off in enumerate(MISSION_VECS):
        n = rng.randint(0, 4)
        data = BASE + 0x6000 + 0x100 * k
        struct.pack_into('<IiI', m, off, data, n, n)
        ptrs = []
        for i in range(n):
            if os.environ.get('P3_ELFILL') == 'small':     # element members: small ints (tiny inner vectors)
                o = bytearray(b''.join(struct.pack('<I', rng.randint(0, 3)) for _ in range(0x20)))
                struct.pack_into('<I', o, 0, BASE + 0x5000)
                struct.pack_into('<i', o, rng.choice((0x18, 0x1c, 0x20, 0x24, 0x50, 0x54)), rng.randint(19300000, 19460000))
            else:
                o = bytearray(struct.pack('<I', BASE + 0x5000) * 0x20)
            struct.pack_into('<I', o, 4, rng.choice((0, 1, 7)))
            struct.pack_into('<I', o, 0x34, el + 0x80)
            struct.pack_into('<i', o, 0x4c, rng.choice((0, 5, 400, 404, 408, 409, 399)))
            struct.pack_into('<i', o, 0x60, rng.choice((0, 1, 2, 3)))     # CUnit::m_nCommander
            ov[el] = bytes(o)
            ov[el + 0x80] = bytes(o)
            ptrs.append(el)
            el += 0x100
        ov[data] = struct.pack('<%dI' % max(n, 1), *(ptrs or [0]))
    ov[BASE] = bytes(m)
    ov[BASE + 0x4000] = struct.pack('<I', BASE + 0x4100)
    ov.update(vt(BASE + 0x4100, 32, 0x3f500000))
    ov.update(vt(BASE + 0x5000, 32, 0x3f600000))
    ov[BASE + 0x4800] = b'Mission\0'
    regs['ecx'] = BASE
    args[0], args[1], args[2] = BASE + 0x4000, BASE + 0x4800, rng.randint(0, 5)


def tvec(rng, data, nmax=5):
    """a TVector<T *> {+0 grow, +4 data, +8 capacity, +0xc size} with 0..nmax elements at data."""
    n = rng.randint(0, nmax)
    return struct.pack('<IIIi', rng.randint(0, 16), data, n, n), struct.pack('<%dI' % max(n, 1),
                                                                            *[rng.getrandbits(32) for _ in range(max(n, 1))])


def gen_vecobj(rng, case, regs, args, ov):
    """operator= / copy ctor of classes made of TVector<T *> members: this and the source (arg0) are 0x400-byte
    objects whose dwords at 0x10.. form TVectors with small sizes (P3_VECS = comma list of member offsets, hex;
    default the five of CCountry 0x10..0x50)."""
    import os
    offs = [int(x, 16) for x in os.environ.get('P3_VECS', '10,20,30,40,50').split(',')]
    for k, base in enumerate((BASE, BASE + 0x10000)):
        size = int(os.environ.get('P3_OBJSIZE', '400'), 16)
        if os.environ.get('P3_FILL') == 'small':     # other members: small ints (empty / tiny vectors)
            o = bytearray(b''.join(struct.pack('<I', rng.randint(0, 3)) for _ in range(size // 4)))
        else:
            o = bytearray(struct.pack('<I', rng.getrandbits(32)) * (size // 4))
        for j, off in enumerate(offs):
            data = base + 0x8000 + 0x100 * j
            v, d = tvec(rng, data)
            o[off:off + 16] = v
            ov[data] = d
        ov[base] = bytes(o)
    regs['ecx'] = BASE
    args[0] = BASE + 0x10000


def gen_proxy(rng, case, regs, args, ov):
    """CInteriorSMProxy::Action(dt): this at BASE (+0 vtable, +0x2c target, +0x40 owner, +0x44 done flag); the
    owner (vtable; IsKindOf at slot 2 answered by the generated stub) holds the submarine at +0x7f8; the
    submarine and its parents (+0x2c) are objects with vtables.  Calls into generated code (stubbed)."""
    this = bytearray(0x60)
    struct.pack_into('<I', this, 0, BASE + 0x900)
    struct.pack_into('<I', this, 0x2c, rng.choice((0, BASE + 0x3000)))
    struct.pack_into('<I', this, 0x40, rng.choice((0, BASE + 0x1000, BASE + 0x1000)))
    this[0x44] = rng.choice((0, 0, 1))
    ov[BASE] = bytes(this)
    owner = bytearray(0x800)
    struct.pack_into('<I', owner, 0, BASE + 0x900)
    struct.pack_into('<I', owner, 0x7f8, rng.choice((0, BASE + 0x2000)))
    ov[BASE + 0x1000] = bytes(owner)
    for k in range(4):        # the submarine and its parent chain
        o = bytearray(0x40)
        struct.pack_into('<I', o, 0, BASE + 0xa00)      # own vtable: IsKindOf(9) at 0x3f700080
        struct.pack_into('<I', o, 0x2c, BASE + 0x2000 + 0x100 * (k + 1) if k < 3 and rng.random() < 0.7 else 0)
        ov[BASE + 0x2000 + 0x100 * k] = bytes(o)
    ov.update(vt(BASE + 0xa00, 32, 0x3f700000))
    ov[BASE + 0x3000] = struct.pack('<I', BASE + 0x900) + bytes(0x40)
    ov.update(vt(BASE + 0x900, 32, 0x3f400000))
    regs['ecx'] = BASE


def gen_readstring(rng, case, regs, args, ov):
    """CDatRead::ReadString(buf, max): this = {+4 data, +8 cur, +0xc size}; data with or without a NUL before
    the end; cur anywhere in [data, data + size]."""
    size = rng.randint(0, 24)
    data = bytes(rng.choice((0, rng.randint(1, 255))) if rng.random() < 0.15 else rng.randint(1, 255)
                 for _ in range(size)) + bytes([rng.randint(1, 255)]) * 8
    ov[BASE + 0x100] = data
    cur = BASE + 0x100 + rng.randint(0, size)
    ov[BASE] = struct.pack('<IIII', 0x51000000, BASE + 0x100, cur, size)
    regs['ecx'] = BASE
    args[0] = BASE + 0x400
    args[1] = rng.randint(0, 30)


INI_POPS = (4, 0, 4, 4, 4, 8, 8, 20, 12, 16, 12, 16, 12, 16, 16, 20, 12, 16, 12, 16, 12)


def ini_opts():
    """emucheck options for the fake CIniFile of gen_ini_this (vtable BASE+0x4100 -> code 0x3f500000+0x40*i):
    the stdcall pops of FileManager.h's virtuals, float / double getters returning 1.0."""
    out = []
    for i, p in enumerate(INI_POPS):
        out.append('--pop %x=%d' % (0x3f500000 + 0x40 * i, p))
    out.append('--code indirect:0x%08x=d9e8c20c00' % (0x3f500000 + 0x40 * 12))
    out.append('--code indirect:0x%08x=d9e8c21000' % (0x3f500000 + 0x40 * 14))
    return ' '.join(out)


def gen_ini_this(rng, case, regs, args, ov):
    """Load(ini, section) / Save(ini, ...) of SimData classes: this at BASE, P3_OBJSIZE (hex) bytes of small ints
    (tiny vectors / counts) with a vtable at +0 (BASE+0x5000 -> code 0x3f600000+0x40*i); ini at BASE+0x40000
    (fake CIniFile, see ini_opts); the section name at BASE+0x40800."""
    size = int(os.environ.get('P3_OBJSIZE', '400'), 16)
    o = bytearray(b''.join(struct.pack('<I', rng.randint(0, 3)) for _ in range(size // 4)))
    struct.pack_into('<I', o, 0, BASE + 0x5000)
    ov[BASE] = bytes(o)
    ov.update(vt(BASE + 0x5000, 32, 0x3f600000))
    ov[BASE + 0x40000] = struct.pack('<I', BASE + 0x40100)
    ov.update(vt(BASE + 0x40100, 32, 0x3f500000))
    ov[BASE + 0x40800] = b'Section 1\0'
    # bump allocator for EngAlloc as --code (BUMP_ALLOC): the next block pointer at BASE+0x7f000, blocks of
    # 0x400 zero bytes from BASE+0x80000 whose first dword is set to the BASE+0x5000 vtable
    ov[BASE + 0x7f000] = struct.pack('<I', BASE + 0x80000)
    ov[BASE + 0x80000] = bytes(0x400 * 32)
    regs['ecx'] = BASE
    args[0], args[1] = BASE + 0x40000, BASE + 0x40800


BUMP_ALLOC = 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=a100f00750810500f0075000040000c70000500050c3'


def small_obj(rng, at, size=0x400):
    o = bytearray(b''.join(struct.pack('<I', rng.randint(0, 3)) for _ in range(size // 4)))
    struct.pack_into('<I', o, 0, BASE + 0x5000)
    return {at: bytes(o)}


def gen_addunits(rng, case, regs, args, ov):
    """CMission::AddUnitsToGroupFromRandomEntry(rndGroup, rndUnit, group, date, time, names, names2, b1, b2):
    this (0x2900) and the pointer arguments are small-int objects with a vtable; the bools both ways."""
    ov.update(small_obj(rng, BASE, 0x2900))
    for i, at in enumerate((0x10000, 0x11000, 0x12000, 0x13000, 0x14000)):
        ov.update(small_obj(rng, BASE + at))
    ov.update(vt(BASE + 0x5000, 32, 0x3f600000))
    ov[BASE + 0x7f000] = struct.pack('<I', BASE + 0x80000)      # BUMP_ALLOC state
    ov[BASE + 0x80000] = bytes(0x400 * 32)
    regs['ecx'] = BASE
    args[0:9] = [BASE + 0x10000, BASE + 0x11000, BASE + 0x12000, rng.randint(19380101, 19451231),
                 rng.randint(0, 2359), BASE + 0x13000, BASE + 0x14000, rng.randint(0, 1), rng.randint(0, 1)]


def std_map(rng, at, n, value):
    """a VC7.1 std::map<long, T *> with n nodes (a right-leaning chain) at `at`: the map object {+0 alloc,
    +4 head, +8 size}, head at at+0x10, nodes at at+0x40 + 0x20*i: _Left, _Parent, _Right, key, value, color,
    isnil.  value(i) gives the value pointer."""
    head = at + 0x10
    nodes = [at + 0x40 + 0x20 * i for i in range(n)]
    ov = {at: struct.pack('<III', 0, head, n)}
    ov[head] = struct.pack('<IIIiIBB', nodes[0] if n else head, nodes[0] if n else head, nodes[-1] if n else head,
                           0, 0, 1, 1)
    for i, nd in enumerate(nodes):
        ov[nd] = struct.pack('<IIIiIBB', head, nodes[i - 1] if i else head, nodes[i + 1] if i + 1 < n else head,
                             i * 7 + 3, value(i), 0, 0)
    return ov


def gen_destroyed(rng, case, regs, args, ov):
    """CMission::SaveDestroyedNames(ini): the destroyed-names map at this+0x2830 (0..5 entries, sNameInfo
    objects whose dwords point to a name string or are small ints); ini as gen_ini_this."""
    gen_ini_this(rng, case, regs, args, ov)
    n = rng.randint(0, 5)
    o = bytearray(ov[BASE])
    struct.pack_into('<I', o, 0x2830, BASE + 0x30000)
    ov[BASE] = bytes(o)
    ov.update(std_map(rng, BASE + 0x30000, n, lambda i: BASE + 0x31000 + 0x40 * i))
    for i in range(n):
        ov[BASE + 0x31000 + 0x40 * i] = b''.join(struct.pack('<I', rng.choice((BASE + 0x40800, rng.randint(0, 9))))
                                                 for _ in range(16))
    args[0] = BASE + 0x40000


if __name__ == '__main__':
    print(ini_opts())
