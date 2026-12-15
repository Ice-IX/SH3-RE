r"""mnworld.py reset KEY=VALUE...: prints p1ec.py arguments for TIDManager<IBaseObject>::Reset (MessageNet,
unannotated; package P1, docs/dll-rebuild/P1.md): a hand-made ID manager at 0x50000000 with a vftable whose slots
have the IIDManager pops (0 ReleaseID(SIDNet) 4, 3 GetNumWorlds 0, 11 GetNextID(id, world) 8, 21 FindObject(SIDNet)
4); GetNumWorlds returns `worlds`; GetNextID returns the next value of `seq` (comma list, then 0xffff) through
real code; FindObject returns OBJ (or 0 with obj=0), whose GetID (slot 2) returns a SIDNet {idid, idm}.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from p1lib import vtable, vstub, memargs, d, f  # noqa: E402

O, VT, VTS, OBJ, OVT, OVTS, IDP, SEQ, SEQP = (0x50000000, 0x50010000, 0x50011000, 0x50020000, 0x50030000,
                                              0x50031000, 0x50040000, 0x50050000, 0x50060000)
DEF = dict(worlds=2, seq='5,7,ffff,3,ffff', obj=1, idid=5, idm=0)


BUYNODE = ('?_Buynode@?$list@PAVIMessage@MsgNet@@V?$allocator@PAVIMessage@MsgNet@@@std@@@std@@IAEPAU_Node@?$_List_nod'
           '@PAVIMessage@MsgNet@@V?$allocator@PAVIMessage@MsgNet@@@std@@@2@PAU342@0ABQAVIMessage@MsgNet@@@Z')
INCSIZE = '?_Incsize@?$list@PAVIBaseObject@MsgNet@@V?$allocator@PAVIBaseObject@MsgNet@@@std@@@std@@IAEXI@Z'
FIND = ('?find@?$_Tree@V?$_Tmap_traits@GPAVIObjectCreator@MsgNet@@U?$less@G@std@@V?$allocator@U?$pair@$$CBGPAVIObject'
        'Creator@MsgNet@@@std@@@4@$0A@@std@@@std@@QAE?AViterator@12@ABG@Z')
DEQUEUE = ('?Dequeue@CMessenger@MsgNet@@IAE?AViterator@?$list@PAVIMessage@MsgNet@@V?$allocator@PAVIMessage@MsgNet@@'
           '@std@@@std@@V345@@Z')
# messages in the queue / received: (flags, time to dispatch); flags: 3 dest, 0x10 wait-post, 0x40, 0x80, 0x200 ahead
QUEUES = {
    'mix': [(0x0, 5.0), (0x1, 5.0), (0x2, 5.0), (0x3, 5.0), (0x201, 20.0), (0x203, 20.0), (0x200, 20.0), (0x2, 20.0),
            (0x11, 5.0), (0x51, 5.0), (0x12, 5.0)],
    'none': [],
    'due': [(0x1, 1.0), (0x2, 1.0)],
    'ahead': [(0x201, 30.0), (0x202, 30.0), (0x200, 30.0), (0x203, 30.0)],
}


def update(argv):
    """`update KEY=VALUE...`: CMessenger::Update.  Messenger 0x50000000 (+0x14 queue head, +0x18 size, +0x1c
    max queue, +0x30 ID manager, +0x34 transport, +0x48 receive statistics).  The transport's GetTime returns
    NOW, Receive gives one packet (pkt) then none; the ID manager's FindObject returns OBJ (or 0: find=0), whose
    GetInterface returns the received message MR (or 0: iface=0); g_creators.find returns a node whose creator
    makes OBJ (or the end: creator=0; make=0: Create returns 0).  Messages (the queued ones and MR) are hand-made
    IMessage objects: flags at +8, time at +0xc, CheckFlags / SetFlags / ResetFlags / Get_TimeToDispatch as code.
    The two CNetStream::Serialize helpers run for real (--follow); _Buynode / _Incsize / Dequeue as code (a node
    from a bump heap, size += n, the next node); Deliver, Send, Flush, BeginBuffers stay recorded stubs."""
    p = dict(transport=1, idm=1, pkt='all', maxq=100, queue='mix', find=1, iface=1, creator=1, make=1,
             rflags=0x0, rtime=5.0, now=10.0, npk=1, msgser=0)
    for kv in argv:
        k, v = kv.split('=', 1)
        p[k] = v if k in ('pkt', 'queue') else (float(v) if k in ('rtime', 'now') else int(v, 0))
    M, H, TV, TVS, IV, IVS, T, I = (0x50000000, 0x50001000, 0x50010000, 0x50011000, 0x50012000, 0x50013000,
                                    0x50014000, 0x50015000)
    OBJ, OV, OVS, CR, CV, CVS, CRN, MV, MVS = (0x50016000, 0x50017000, 0x50018000, 0x50019000, 0x5001a000,
                                               0x5001b000, 0x5001c000, 0x5001d000, 0x5001e000)
    MR, PKT, VARS, HEAP = 0x50020000, 0x50030000, 0x50040000, 0x50050000
    QM = [0x50021000 + 0x100 * i for i in range(16)]
    QN = [0x50022000 + 0x10 * i for i in range(16)]
    pkts = {'all': bytes.fromhex('01' '0006' '0007' 'aabb' '4006' '0005' 'ccdd' 'c007' '0005' '02' 'eeff'
                                 '4006' 'ffff' '1122' '8006' '0009' '3344' '0003' '0001'),
            'one': bytes.fromhex('01' '4006' '0005' 'ccdd'),
            # a body shorter than its length field (the position is set past the end: the loop ends).  (A
            # packet cut inside a header, '02 40', hangs both builds: the 16-bit read fails without moving the
            # position, an original bug, P1.md section 4; both sides time out, which tests nothing.)
            'short': bytes.fromhex('02' '4006' '0005' '01'),
            'hang': bytes.fromhex('02' '40'),
            'tiny': bytes.fromhex('03'),        # the machine byte only
            'none': b''}
    pkt = pkts[p['pkt']]
    mpops = [0] * 26
    for s, n in ((0, 8), (2, 4), (4, 4), (5, 4), (7, 4), (10, 4), (11, 4), (19, 4), (20, 4), (23, 4)):
        mpops[s] = n
    m1, p1 = vtable(TV, TVS, [0, 16, 12])
    m2, p2 = vtable(IV, IVS, [4 if i in (0, 21) else 0 for i in range(32)])
    m3, p3 = vtable(OV, OVS, [8, 0, 0])
    m4, p4 = vtable(CV, CVS, [4, 0, 0])
    m5, p5 = vtable(MV, MVS, mpops)
    q = QUEUES[p['queue']]
    nodes = [H] + QN[:len(q)]
    mem = m1 + m2 + m3 + m4 + m5 + [
        ('%08x' % (M + 0x14), d(H) + d(len(q)) + d(p['maxq'])),
        ('%08x' % (M + 0x30), d(I if p['idm'] else 0) + d(T if p['transport'] else 0)),
        ('%08x' % T, d(TV)), ('%08x' % I, d(IV)), ('%08x' % OBJ, d(OV)), ('%08x' % CR, d(CV)),
        ('%08x' % (CRN + 0x10), d(CR)), ('%08x' % MR, d(MV) + d(0) + d(p['rflags']) + f(p['rtime'])),
        ('%08x' % PKT, pkt.hex() or '00'), ('%08x' % VARS, f(p['now']) + d(0) + d(HEAP))]
    for i, nd in enumerate(nodes):      # circular list: head -> q0 -> ... -> head
        mem.append(('%08x' % nd, d(nodes[(i + 1) % len(nodes)]) + d(nodes[i - 1]) + (d(QM[i - 1]) if i else d(0))))
    for i, (fl, tm) in enumerate(q):
        mem.append(('%08x' % QM[i], d(MV) + d(0) + d(fl) + f(tm)))
    now, cnt, heap = VARS, VARS + 4, VARS + 8
    gettime = 'd905' + d(now) + 'c3'
    # Receive(void **buf, unsigned *size, bool *reliable): the packet on the first call, then buf = 0
    # (the packet is given `npk` times: 0 = buf NULL at once, 2 = the outer loop runs twice)
    recv = ('a1' + d(cnt) + 'ff05' + d(cnt) + '83f8%02x' % p['npk'] + '7317' + '8b442404' + 'c700' + d(PKT) + '8b442408' + 'c700' +
            d(len(pkt)) + 'c20c00' + '8b442404' + 'c70000000000' + 'c20c00')
    checkf = '8b4108' + '23442404' + 'c20400'
    setf = '8b442404' + '094108' + 'c20400'
    resetf = '8b442404' + '214108' + 'c20400'
    gett = 'd9410c' + 'c3'
    buynode = ('a1' + d(heap) + '8d5010' + '8915' + d(heap) + '8b542404' + '8910' + '8b542408' + '895004' +
               '8b54240c' + '8b12' + '895008' + 'c20c00')
    incsize = '8b442404' + '014108' + 'c20400'
    find = '8b442404' + 'c700' + d(CRN if p['creator'] else 0) + 'c20800'
    deq = '8b442408' + '8b00' + '8b4c2404' + '8901' + '89c8' + 'c20800'
    out = ['--ecx', 'k:0x%08x' % M] + memargs(mem) + p1 + p2 + p3 + p4 + p5
    out += ['--code', 'indirect:0x%08x=%s' % (vstub(TVS, 0), gettime),
            '--code', 'indirect:0x%08x=%s' % (vstub(TVS, 2), recv),
            '--code', 'indirect:0x%08x=%s' % (vstub(MVS, 4), checkf),
            '--code', 'indirect:0x%08x=%s' % (vstub(MVS, 5), setf),
            '--code', 'indirect:0x%08x=%s' % (vstub(MVS, 7), resetf),
            '--code', 'indirect:0x%08x=%s' % (vstub(MVS, 18), gett),
            '--code', '%s=%s' % (BUYNODE, buynode), '--code', '%s=%s' % (INCSIZE, incsize),
            '--code', '%s=%s' % (FIND, find), '--code', '%s=%s' % (DEQUEUE, deq),
            '--follow', '100033f0=10003330', '--follow', '10003460=100033a0',
            '--ret-of', 'indirect:0x%08x=%d' % (vstub(IVS, 21), OBJ if p['find'] else 0),
            '--ret-of', 'indirect:0x%08x=%d' % (vstub(OVS, 0), MR if p['iface'] else 0),
            '--ret-of', 'indirect:0x%08x=%d' % (vstub(CVS, 2), OBJ if p['make'] else 0)]
    if p['msgser']:     # IMessage::Serialize(stream) reads the 2-byte body: stream->m_pos += 2 (thiscall, pops 4)
        out += ['--code', 'indirect:0x%08x=%s' % (vstub(MVS, 2), '8b442404' + '83400c02' + 'c20400')]
    print(' '.join(out))


def main(argv):
    if argv[0] == 'update':
        return update(argv[1:])
    p = dict(DEF)
    for kv in argv[1:]:
        k, v = kv.split('=', 1)
        p[k] = v if k == 'seq' else int(v, 0)
    pops = [0] * 32
    pops[0], pops[11], pops[21] = 4, 8, 4
    m1, p1 = vtable(VT, VTS, pops)
    m2, p2 = vtable(OVT, OVTS, [4, 0, 0, 12])
    seq = b''.join(int(x, 16).to_bytes(2, 'little') for x in p['seq'].split(',')) + b'\xff\xff' * 64
    mem = m1 + m2 + [('%08x' % O, d(VT)), ('%08x' % OBJ, d(OVT)),
                     ('%08x' % IDP, (p['idid'] & 0xffff).to_bytes(2, 'little').hex() + '%02x' % p['idm'] + '00'),
                     ('%08x' % SEQ, seq.hex()), ('%08x' % SEQP, d(SEQ))]
    nextid = 'a1' + d(SEQP) + '0fb708' + '83c002' + 'a3' + d(SEQP) + '89c8' + 'c20800'
    out = ['--ecx', 'k:0x%08x' % O] + memargs(mem) + p1 + p2
    out += ['--ret-of', 'indirect:0x%08x=%d' % (vstub(VTS, 3), p['worlds']),
            '--ret-of', 'indirect:0x%08x=%d' % (vstub(VTS, 21), OBJ if p['obj'] else 0),
            '--ret-of', 'indirect:0x%08x=%d' % (vstub(OVTS, 2), IDP),
            '--code', 'indirect:0x%08x=%s' % (vstub(VTS, 11), nextid),
            '--name', '?Reset@?$TIDManager@VIBaseObject@MsgNet@@@MsgNet@@UAEXXZ=10005a00,100059e0']
    print(' '.join(out))


if __name__ == '__main__':
    main(sys.argv[1:])
