#!/bin/sh
# runs.sh OUT [IMAGE]: package P1's evidence runs (docs/dll-rebuild/P1.md): emucheck (through p1ec.py, which adds
# --impdata / --pair-strings / --trace and the branch-edge log) with memory reads and call arguments compared, at
# 53-bit and 24-bit x87 precision, with the flag / bool inputs of every DIFF function given both values.  OUT is a
# build_all_dlls.py output directory (OUT\<image>\X.dll).  The executed block edges of both sides go to
# OUT/cov/<image>.jsonl (branchcov.py IMAGE OUT/cov/<image>.jsonl FUNC --new DLL).  IMAGE limits the runs to one
# image (movietex2 / anim2 / lipssync2 / eventcamera2: only that image's coverage block at the end).  Every run
# must PASS; exit 1 otherwise.  (Loop variables must not be img / f / new / cw / r / s: pc sets those.)
OUT=${1:?usage: runs.sh OUT [IMAGE]}
ONLY=$2
HERE=$(cd "$(dirname "$0")" && pwd)
P1EC="$HERE/p1ec.py"
FAILS=0
mkdir -p "$OUT/cov"
dll() {   # IMAGE -> our DLL
    case $1 in
    missionengine) echo "$OUT/missionengine/MissionEngine.dll" ;;
    movietex) echo "$OUT/movietex/movietex.act" ;;
    bezierwaypoint) echo "$OUT/bezierwaypoint/BezierWaypoint.act" ;;
    anim) echo "$OUT/anim/anim.act" ;;
    filemanager) echo "$OUT/filemanager/FileManager.dll" ;;
    messagenet) echo "$OUT/messagenet/MessageNet.dll" ;;
    lipssync) echo "$OUT/lipssync/LipsSync.act" ;;
    eventcamera) echo "$OUT/eventcamera/EventCamera.act" ;;
    esac
}
pc() {   # IMAGE FUNC P1EC-ARGS...: one run at both precisions
    img=$1; f=$2; shift 2
    [ -n "$ONLY" ] && [ "$ONLY" != "$img" ] && return
    new=$(dll "$img")
    for cw in 0x037f 0x027f 0x007f; do
        r=$(EMUCHECK_FPX=1 P1COV="$OUT/cov/$img.jsonl" python "$P1EC" "$f" --image "$img" --new "$new" --fpcw $cw "$@" 2>&1)
        s=$(printf '%s\n' "$r" | grep -- '-> \(PASS\|FAIL\)' | tail -n 1)
        echo "$img $f fpcw $cw $*: $s"
        case "$s" in *"-> PASS"*) ;; *) FAILS=$((FAILS + 1)); printf '%s\n' "$r" | tail -n 12 ;; esac
    done
}
ec() { pc "$@"; }
want() { [ -z "$ONLY" ] || [ "$ONLY" = "$1" ]; }   # (the sections' generator calls run only for wanted images)

# ---------------------------------------------------------------- MissionEngine
if want missionengine; then
# GetInGameTime: this = a hand-made CMissionEngine (m_nDate / m_nTime / m_nPrevDate / m_nPrevTime at +0x34..+0x40),
# the period bounds small ints so that inside / outside / on the start and end dates all occur; every combination
# of (now, before) is reached across the object states.
for st in 0100000001000000 0200000002000000 0100000003000000 0300000000000000 0000000002000000; do
    for pv in 0100000001000000 0200000000000000 0300000003000000 0000000001000000; do
        ec missionengine 10001320 --cases 60 --ecx k:0x50000000 --mem 50000034=$st$pv \
            --args i:0:3,i:0:3,i:0:3,i:0:3,x,x,p,p,p
    done
done

fi
# ---------------------------------------------------------------- movietex
if want movietex; then
# Action: a hand-made movietex (mtobj.py).  dt = 0 with no movie open: the open / preload path (no file name,
# no material name, extension none / ".bik" / other, texture already there, open failing, every play mode and
# alpha mode, constant alpha 255 or not, texture unit 0 / 1, frame height a power of two or not, more than 60
# frames); dt > 0: the update path (AVI, Bink or both, the texture flag, every play mode, the frame at 0 /
# last / past the end / inside, step +-1, skip frames 0 / 1, BinkWait 0 / 1, every alpha mode).
MT="$HERE/mtobj.py"
mt() { ec movietex 10001c30 "$@"; }
mt --cases 2 --args k:0 $(python "$MT" getframe=0 name=0)
mt --cases 2 --args k:0 $(python "$MT" getframe=0 name=0 mname=0)
mt --cases 2 --args k:0 $(python "$MT" getframe=0 gettex=0x50070000)
mt --cases 2 --args k:0 $(python "$MT" getframe=0 aopen=1)
mt --cases 2 --args k:0 $(python "$MT" getframe=0 ext=1 bopen=0)
for mode in 0 1 2 3; do
    for ext in 0 1 2; do
        for am in 0 1 2; do
            mt --cases 2 --args k:0 $(python "$MT" getframe=0 mode=$mode ext=$ext amode=$am unit=$((am & 1)) alpha=$((255 - 127 * (am == 0 && ext == 2))))
        done
    done
    mt --cases 2 --args k:0 $(python "$MT" getframe=0 mode=$mode ah=4 bh=4 af=70)
    mt --cases 2 --args k:0 $(python "$MT" getframe=0 mode=$mode ext=1 ah=4 bh=4 bf=70 alpha=128)
done
mt --cases 4 --args f:0.01:0.12 $(python "$MT" getframe=0 bink=0)
for mode in 0 1 2 3; do
    for src in "getframe=1 bink=0" "getframe=0 bink=1" "getframe=1 bink=1"; do
        for fr in 0 2 3 1; do
            for st in 1 -1; do
                mt --cases 6 --args f:0.01:0.12 $(python "$MT" $src mode=$mode frame=$fr step=$st amode=$(((fr + st + 1) % 3)) \
                    alpha=$((255 - 127 * (fr == 1))) skip=$(((fr + 1) % 2)) bwait=$(((fr + mode) % 2)) time=0.02)
            done
        done
        mt --cases 6 --args f:0.01:0.12 $(python "$MT" $src mode=$mode flag=0)
        mt --cases 6 --args f:0.01:0.12 $(python "$MT" $src mode=$mode frame=0 skip=0 time=-0.3 fps=10)
    done
done

fi
# ---------------------------------------------------------------- BezierWaypoint
if want bezierwaypoint; then
# BezierWP ctor: EngAlloc of the sBezier returning memory or NULL (the inlined sBezier ctor is skipped).
BW="$HERE/bwworld.py"
pc bezierwaypoint 10001bd0 --cases 40
pc bezierwaypoint 10001bd0 --cases 20 $(python "$BW" ctor)
pc bezierwaypoint 10001bd0 --cases 10 --ret-of 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=0'
# Load: data NULL; an old-format record (random bytes at +8); the property format ("BezierWP" at +8, and
# prefixes of it / one byte more, which the inlined strcmp must tell apart).  `this` has a hand-made
# vftable (GetRuntimeClass -> a runtime class whose Load pops 12).
pc bezierwaypoint 100017a0 --cases 10 --args z,i:0:64 $(python "$BW")
pc bezierwaypoint 100017a0 --cases 40 --args p,i:0:64 $(python "$BW")
for x in 42657a6965725750 42657a69657257 42657a6965725751 4265 42; do
    pc bezierwaypoint 100017a0 --cases 10 --args k:0x50100000,i:0:64 --mem 50100008=${x}00 $(python "$BW")
done
pc bezierwaypoint 100017a0 --cases 10 --args k:0x50100000,i:0:64 --mem 50100008=42657a696572575058 $(python "$BW")

fi
# ---------------------------------------------------------------- anim
if want anim; then
# Overlaps: a == b; generated controllers (targets differ); hand-made pairs (animworld.py's C1 and O1 / O5, same
# or other target, IsKindOf(0x18) 0 / 1, the masks); the bit-count table's first-use init runs in every case.
pc anim 10001470 --cases 20 --args k:0x50020000,k:0x50020000
pc anim 10001470 --cases 40
AW="$HERE/animworld.py"
for kind in 0 1; do
    for st in 0 1; do
        pc anim 10001470 --cases 10 --args k:0x50020000,k:0x50021000 $(python "$AW" kind=$kind sameT=$st)
        pc anim 10001470 --cases 10 --args k:0x50021300,k:0x50020000 $(python "$AW" kind=$kind sameT=$st)
    done
done
# masks: counts 0 / 3 / 9, bytes overlapping or not, a NULL mask
for ma in 0100 0102 0f00 0000 8001; do
    for mb in 0200 0101 f000 0000; do
        pc anim 10001470 --cases 4 --args k:0x50020000,k:0x50021000 $(python "$AW" kind=1) \
            --mem 50041000=${ma}${ma} --mem 50051000=${mb}${mb} --mem 50020060=0010045009000000 \
            --mem 50021060=00100550$(printf '%02x' $(( ${#ma} + 1 )))000000
    done
done
pc anim 10001470 --cases 4 --args k:0x50020000,k:0x50021000 $(python "$AW" kind=1) --mem 50020060=00000000
pc anim 10001470 --cases 4 --args k:0x50020000,k:0x50021000 $(python "$AW" kind=1) --mem 50021060=00000000
pc anim 10001470 --cases 4 --args k:0x50020000,k:0x50021000 $(python "$AW" kind=1) \
    --name s_NumBits=10005020,10005020 --set s_NumBits=0:1   # the table already built (both builds: 0x10005020)
# Play: no target; no name (walk every animation, flags & 2 or not); an animation found (the start loop:
# flags 0..7 random, Overlaps stubbed 0 / 1 or run, the priority chain, m_bFirst, key flags / counts); not found
# (the globallist walk: no objects, a wrong name, the second object; records: "!par!", "body", a long name,
# "!x", every template type 4..8, geometry or none, FindBypID / FindNode returning NULL, the main controller's
# IsKindOf(0x17))
P='k:0x50003000,i:0:7,f:0.5:2'
pc anim 10001760 --cases 10 --args $P $(python "$AW" target=0)
pc anim 10001760 --cases 20 --args z,i:0:7,f:0.5:2 $(python "$AW")
pc anim 10001760 --cases 20 --args z,i:0:7,f:0.5:2 $(python "$AW" running1=0)
for ovl in 0 1 -1; do
    for kind in 0 1; do
        for first in 0 1; do
            pc anim 10001760 --cases 16 --args $P $(python "$AW" ovl=$ovl kind=$kind first=$first)
        done
        pc anim 10001760 --cases 16 --args $P $(python "$AW" ovl=$ovl kind=$kind sameT=0 keyflags=0 keycount=0)
        pc anim 10001760 --cases 16 --args $P $(python "$AW" ovl=$ovl kind=$kind prio1=-2 prio3=-1)
        pc anim 10001760 --cases 16 --args $P $(python "$AW" ovl=$ovl kind=$kind prio1=12 prio3=-4 running1=0)
    done
done
pc anim 10001760 --cases 6 --args $P $(python "$AW" found=0 glob=0)
pc anim 10001760 --cases 6 --args $P $(python "$AW" found=0 obname=0)
pc anim 10001760 --cases 6 --args $P $(python "$AW" found=0 obname=0 next2=1)
pc anim 10001760 --cases 6 --args $P $(python "$AW" found=0 obkind=0)
for recs in p n l q m pnlqm; do
    for ct in 4 5 6 7 8; do
        for geom in 0 1; do
            pc anim 10001760 --cases 3 --args $P $(python "$AW" found=0 recs=$recs ctype=$ct geom=$geom kind=$((ct & 1)))
        done
    done
    pc anim 10001760 --cases 3 --args $P $(python "$AW" found=0 recs=$recs fbp=0)
    pc anim 10001760 --cases 3 --args $P $(python "$AW" found=0 recs=$recs fnode=0)
done

fi
# ---------------------------------------------------------------- FileManager
if want filemanager; then
# OpenBigFile (bfworld.py): GetFileAttributesEx failing, a zero size, EngAlloc failing, a short read, 0 / 1 / 3
# entries, 0 / 2 archives open, a directory or none, the useDir bool both ways.
BF="$HERE/bfworld.py"
bf() { pc filemanager 10002390 --cases 3 --deref 32 $(python "$BF" "$@"); }
bf attr=0
bf size0=1
bf nomem=1
for fa in 2 3 4 5 6 7; do bf failat=$fa; done     # a later EngAlloc failing (the archive, the list, a name, ...)
bf short=1
for n in 0 1 3; do
    for na in 0 2; do
        for dir in 0 1; do
            for ud in 0 1; do
                bf n=$n narch=$na dir=$dir usedir=$ud
            done
        done
    done
done
# CreateIniData (iniworld.py): no / empty name, fopen failing, plain files (sections, entries, comments, '|',
# brackets and '=' inside comments, a line at the 0x2b0a-byte limit, no final newline, an empty file), the
# scrambled format with the scrambler run (--follow) and m_bCrypted 0 / 1, a plain file with m_bCrypted set,
# a scrambled file of one / two bytes, the file callback; NewSection as code (comment lines inside a section)
# and as a stub (its arguments compared).
IW="$HERE/iniworld.py"
iw() { pc filemanager 10005dc0 --cases 2 --deref 64 --max-insns 3000000 \
    --follow '?DecodeChar@CCfgCrypt@@QAEXAAD@Z' --follow '?ResetData@CCfgCrypt@@QAEXXZ' $(python "$IW" "$@"); }
iw name=0
iw name=2
iw fopen=0
for t in plain nosec dbl empty eol long notcrypt crypt crypt1 crypt2; do
    for cr in 0 1; do
        for ns in 0 1; do
            iw text=$t crypt=$cr nscode=$ns
        done
    done
done
iw text=plain cb=1
iw text=crypt crypt=1 cb=1

fi
# ---------------------------------------------------------------- LipsSync
if want lipssync; then
# LipsSync::Action / FacialExpression::Action (lsworld.py).  First call: no target (LipsSync), target not an
# sObject, no geometry, a clone already current (skip the build), the morph array there or not, 0..3 names with a
# NULL hole, FindMorphCtl NULL / not a morph controller, the CMorph without a clone, neutral counts that keep or
# drop the sets (< 2, equal, different), the speech controller found / created / not created / no controller
# list.  Later calls: no clone; running or not; a queued phrase; the +0x38 flag pointer NULL / false / true;
# m_bFinished; no keys (LipsSync); the blink times (FacialExpression).
LW="$HERE/lsworld.py"
for w in lips facial; do
    if [ $w = lips ]; then F=100033fe; else F=10001fbd; fi
    ls_() { pc lipssync $F --cases 2 $(python "$LW" $w "$@"); }
    [ $w = lips ] && ls_ tgt=0
    [ $w = lips ] && ls_ kind8=0
    ls_ geom=0
    ls_ cur=1
    for mo in 0 1; do
        for n in 0 1 3; do
            for h in 0 1; do
                ls_ morphs=$mo n=$n hole=$h
            done
        done
    done
    ls_ mc=0
    ls_ kind24=0
    ls_ cc=0
    for ne in 1 3 4; do
        for my in 1 3; do
            ls_ neut=$ne myneut=$my
        done
    done
    if [ $w = lips ]; then
        ls_ ctls=0
        ls_ fbid=1
        ls_ create=0
        ls_ init=1
        for run in 0 1; do
            for q in 0 1; do
                for fl in 0 1 2; do
                    for fin in 0 1; do
                        for k in 0 2; do
                            ls_ init=1 cur=1 running=$run queue=$q flag=$fl finished=$fin keys=$k
                        done
                    done
                done
            done
        done
    else
        for bl in 0 1; do
            for ft in 0.1 0.5 0.9; do
                ls_ init=1 cur=1 blink=$bl ftime=$ft
            done
        done
    fi
done

fi
# ---------------------------------------------------------------- EventCamera
if want eventcamera; then
# CEventCamera ctor (evworld.py ctor): Create returning an object / NULL, EngAlloc failing, the config floats
# (GetPrivateProfileFloat) below 0, inside, above 1 and large.
EV="$HERE/evworld.py"
pc eventcamera 10002470 --cases 10 $(python "$EV" ctor)
pc eventcamera 10002470 --cases 10 $(python "$EV" ctor create=0)
pc eventcamera 10002470 --cases 10 $(python "$EV" ctor nomem)
for fv in -1.0 0.0 0.5 1.0 2.5 5000.0; do
    pc eventcamera 10002470 --cases 4 $(python "$EV" ctor fval=$fv)
done
# CEventCamera::Message (ecworld.py): every message of both switches (-101 = default .. -91, MSG_EVENT_STOP
# -97, 0, the events 1..17, 18), p1 / p2 NULL or objects; no waypoints; inactive; events 2 / 3 / 5 / 15 / 16;
# the shake active or not; p1 near the camera or not; FindCtl NULL / a controller; no player, no camera / target
# pointer, Get NULL; the distance test both ways (Normalize's result against the gameplay limit - 2000); the
# gameplay switch 12.
EW="$HERE/ecworld.py"
for msg in -101 -100 -99 -98 -97 -96 -95 -94 -93 -92 -91 0 1 5 15 17 18; do
    for pp in "z,z" "k:0x50030000,k:0x50030000"; do
        for cfg in "" "wp=0" "active=0" "ev=2" "ev=3 near=0" "ev=2 shake=1" "ev=15" "ev=16 ctl=0" "player=0" \
                   "cam=0" "tgt=0" "get=0" "norm=1000" "sw=1 ev=0"; do
            pc eventcamera 10001f50 --cases 2 --args k:$msg,$pp $(python "$EW" $cfg)
        done
    done
done
# EvLaunchTorpedo::Action / EvLaunchBomb::Action (evworld.py): no target, the first call (camera found or not,
# the sub-object, its id triple, HFindByID) and later ones (cruise time running out or not, the target pointer,
# near / far, already sent); bomb: every link of the bomb -> target chain NULL in turn, no weapons, an empty
# launcher, the range test both ways; the forward test against cosMax depends on generated columns (30 cases).
for cfg in "tgt=0" "flag=0" "flag=0 ec=0" "flag=0 sub=0" "flag=0 sid=0" "flag=0 hf=0" "ec=0" "cruise=0.0" \
           "cruise=1.0" "get=0" "dist=30" "sent=1" ""; do
    pc eventcamera 10002dc0 --cases 30 $(python "$EV" torpedo $cfg)
done
for cfg in "tgt=0" "flag=0" "ec=0" "sent=1" "bomb=0" "a1=0" "weap=0" "a2=0" "a3=0" "att=0" "ww=0" "ww0=0" \
           "range=5" "dist=0.5" ""; do
    pc eventcamera 100031e0 --cases 30 $(python "$EV" bomb $cfg)
done

fi
# ---------------------------------------------------------------- MessageNet
if want messagenet; then
# BeginBuffers: a messenger at 0x50000000 (+0x28 streams, +0x2c machine count 0..3), streams with room or full
# (size 0: the overflow flag), random positions / flags (reset by the function).
for nm in 00 01 02 03; do
    for sz in 00010000 00000000 01000000; do
        pc messagenet 100036a0 --cases 4 --ecx k:0x50000000 --mem 50000028=00100050$nm \
            --mem 50001000=0020005000210050002200500023005000240050002500500026005000270050 \
            --mem 50002008=$sz --mem 50002108=$sz --mem 50002208=01000000 --mem 50002308=$sz \
            --mem 50002408=$sz --mem 50002508=02000000 --mem 50002608=$sz --mem 50002708=$sz
    done
done
# CMessenger::Update (mnworld.py update): no transport / ID manager; packets: none, one message, a truncated
# header, all kinds (type-created, by ID, by ID + machine, the nil ID, kind 8, a 3-byte length); the queue full
# (max 0); FindObject / GetInterface / the creator lookup / Create failing; the received message flagged 0x80,
# due or not; the queue: mixed destinations and flags (send-ahead 0x200, wait-post 0x10 with and without 0x40),
# empty, all due, all ahead.
MU() { pc messagenet 100045a0 --cases 1 $(python "$HERE/mnworld.py" update "$@"); }
MU transport=0
MU idm=0
for pk in none one short all; do
    for qu in mix none due ahead; do
        MU pkt=$pk queue=$qu
    done
done
MU maxq=0
for cfg in find=0 iface=0 creator=0 make=0 rflags=0x80 rtime=20 "rtime=20 rflags=0x3" "now=0" "now=100"; do
    MU $cfg
done
# (coverage) Receive giving no buffer at once / the packet twice, a packet of the machine byte only, message
# bodies that end exactly at their length (Serialize advances the stream)
MU npk=0
MU npk=2
MU pkt=tiny
MU msgser=1
MU msgser=1 npk=2 rtime=20
# TIDManager<IBaseObject>::Reset (unannotated; original 0x10005a00): mnworld.py.  Ours calls the out-of-line
# SIDNet() on its local first (the original stores the fields inline); that pure ctor is executed for real on
# our side (--follow; the original never reaches it), so the traces compare the rest.
MW="$HERE/mnworld.py"
rs() { pc messagenet '?Reset@?$TIDManager@VIBaseObject@MsgNet@@@MsgNet@@UAEXXZ' --cases 2 --ret void \
    --follow 10001780=10001780 $(python "$MW" reset "$@"); }
rs worlds=0
rs worlds=1 seq=ffff
for w in 1 2 3; do
    for o in 0 1; do
        rs worlds=$w obj=$o
        rs worlds=$w obj=$o seq=3,4,ffff,1,ffff,9,ffff idid=1 idm=1
        rs worlds=$w obj=$o seq=2,2,2,ffff,ffff,2 idid=2 idm=0
    done
done

fi

# ---------------------------------------------------------------- movietex (coverage, after branchcov.py)
# the tables already built; an open movie with dt = 0; the material list (another material playing the same file
# or not, its texture unit, its texture NULL, FindByID NULL, the list ending before this material); the frame
# getter failing; empty texture slots; 0 preloaded frames; zero width / height; alpha mode 3 and play mode 4 (no
# case); a time not yet run out; Bink without a frame buffer.
if want movietex || want movietex2; then
[ -n "$ONLY" ] && ONLY=movietex        # (IMAGE movietex2 runs this block only)
mt() { ec movietex 10001c30 "$@"; }
MT="$HERE/mtobj.py"
mt --cases 2 --args k:0 $(python "$MT" getframe=0 init=0)
mt --cases 4 --args f:0.01:0.1 $(python "$MT" init=0 mode=0 amode=1)
mt --cases 2 --args k:0 $(python "$MT" getframe=1)
mt --cases 2 --args k:0 $(python "$MT" getframe=0 bink=1 mode=2)
for g in 1 2; do
    for z in 0 1; do
        for u in 0 1; do
            mt --cases 2 --args k:0 $(python "$MT" getframe=0 glob=$g same=$z ounit=$u)
        done
    done
    mt --cases 2 --args k:0 $(python "$MT" getframe=0 glob=$g otex=0)
    mt --cases 2 --args k:0 $(python "$MT" getframe=0 glob=$g oth=0)
    mt --cases 2 --args k:0 $(python "$MT" getframe=0 glob=$g mtex0=1)
done
mt --cases 2 --args k:0 $(python "$MT" getframe=0 gfo=0)
mt --cases 2 --args k:0 $(python "$MT" getframe=0 mtex0=1)
mt --cases 2 --args k:0 $(python "$MT" getframe=0 af=0)
mt --cases 2 --args k:0 $(python "$MT" getframe=0 aw=0)
mt --cases 2 --args k:0 $(python "$MT" getframe=0 amode=3)
mt --cases 2 --args k:0 $(python "$MT" getframe=0 ext=1 mode=2 amode=3)
for m in 0 1 2 3 4; do
    mt --cases 4 --args f:0.01:0.1 $(python "$MT" mode=$m w=0)
    mt --cases 4 --args f:0.01:0.1 $(python "$MT" mode=$m h=0 amode=$((m % 3)))
    mt --cases 4 --args f:0.01:0.1 $(python "$MT" mode=$m time=1.0)
    mt --cases 4 --args f:0.01:0.1 $(python "$MT" mode=$m getframe=0 bink=1 bbuf=0)
done
for m in 2 3; do    # the in-place alpha patch over an empty frame (luminance / constant alpha < 255)
    mt --cases 4 --args f:0.01:0.1 $(python "$MT" mode=$m h=0 amode=1)
    mt --cases 4 --args f:0.01:0.1 $(python "$MT" mode=$m h=0 amode=0 alpha=128)
done
fi

# ---------------------------------------------------------------- anim (coverage, after branchcov.py)
# Overlaps: IsKindOf true for a and false for b; mask counts 0 for either side.  Play: no animation list, an
# animation without nodes (both with name NULL); a target without controllers; a longer priority chain; a
# "!name!" sub-animation that exists; EngAlloc failing at each allocation of the build path; no records; a key
# controller with flags 0x80 and no keys.
if want anim || want anim2; then
[ -n "$ONLY" ] && ONLY=anim
AW="$HERE/animworld.py"
P='k:0x50003000,i:0:7,f:0.5:2'
pc anim 10001470 --cases 6 --args k:0x50020000,k:0x50021000 $(python "$AW" kindalt=1)
for ca in 0 3; do
    for cb in 0 2; do
        pc anim 10001470 --cases 4 --args k:0x50020000,k:0x50021000 $(python "$AW" kind=1 cnta=$ca cntb=$cb) \
            --mem 50041000=01010101 --mem 50042000=02020202
    done
done
pc anim 10001760 --cases 10 --args z,i:0:7,f:0.5:2 $(python "$AW" anims=0)
pc anim 10001760 --cases 10 --args z,i:0:7,f:0.5:2 $(python "$AW" nonodes=1)
for ovl in 0 1 -1; do
    pc anim 10001760 --cases 8 --args $P $(python "$AW" ovl=$ovl noctl=1)
    pc anim 10001760 --cases 8 --args $P $(python "$AW" ovl=$ovl chain3=1 prio1=5 prio3=3)
    pc anim 10001760 --cases 8 --args $P $(python "$AW" ovl=$ovl chain3=1 prio1=-3 prio3=4)
    pc anim 10001760 --cases 8 --args $P $(python "$AW" ovl=$ovl chain3=1 prio1=-15 prio3=4)
    pc anim 10001760 --cases 8 --args $P $(python "$AW" ovl=$ovl prio1=12 running1=1)
    pc anim 10001760 --cases 8 --args $P $(python "$AW" ovl=$ovl keyflags=0x80 keycount=0)
done
pc anim 10001760 --cases 3 --args $P $(python "$AW" found=0 recs=p subfound=1)
pc anim 10001760 --cases 3 --args $P $(python "$AW" found=0 recs=pnq subfound=1 ctype=5)
pc anim 10001760 --cases 3 --args $P $(python "$AW" found=0 recs=)
# (EngAlloc failing is not run: each new-expression's NULL test leads to a NULL dereference right after it in
# both builds - an out-of-memory crash, original behaviour; emulated, both sides then walk the generated page 0)
fi

# ---------------------------------------------------------------- LipsSync (coverage, after branchcov.py)
# the later morph sets with another neutral count than the first set (dropped)
if want lipssync || want lipssync2; then
[ -n "$ONLY" ] && ONLY=lipssync
for ne in 2 3; do
    pc lipssync 100033fe --cases 2 $(python "$HERE/lsworld.py" lips neutalt=1 neut=$ne)
    pc lipssync 10001fbd --cases 2 $(python "$HERE/lsworld.py" facial neutalt=1 neut=$ne)
done
fi

# ---------------------------------------------------------------- EventCamera (re-run of message -91)
# -91 with no FollowPath controller calls this->Message(-97, 0, 0) through the camera's vftable: with a
# generated vftable both sides ran into generated code (a harness artefact, both faulting); ecworld.py now gives
# the camera a hand-made vftable, so the call is recorded with its arguments.  (The other messages never call
# through it; their runs are unchanged.)
if want eventcamera || want eventcamera2; then
[ -n "$ONLY" ] && ONLY=eventcamera
EW="$HERE/ecworld.py"
for pp in "z,z" "k:0x50030000,k:0x50030000"; do
    for cfg in "" "wp=0" "active=0" "ev=15" "ev=16" "ev=16 ctl=0" "ev=15 ctl=0" "player=0"; do
        pc eventcamera 10001f50 --cases 2 --args k:-91,$pp $(python "$EW" $cfg)
    done
done
# (coverage) the target distance test both ways (Normalize: the camera far enough, the target not / too);
# the detectors' direction tests with real columns (GetColumn as code, Sub3 run for real, FastNormalize as a
# copy) both ways; EvLaunchBomb with cosMax already computed
for msg in 1 5 -97; do
    pc eventcamera 10001f50 --cases 2 --args k:$msg,z,z $(python "$EW" norm=1 norm2=1000)
    pc eventcamera 10001f50 --cases 2 --args k:$msg,z,z $(python "$EW" norm=1 norm2=1)
done
EV="$HERE/evworld.py"
for col in 1 2 3; do
    for dist in 10 -10; do
        pc eventcamera 10002dc0 --cases 4 $(python "$EV" torpedo col=$col dist=$dist)
        pc eventcamera 100031e0 --cases 4 $(python "$EV" bomb col=$col dist=$dist)
    done
done
pc eventcamera 100031e0 --cases 4 $(python "$EV" bomb col=1 guard=1)
pc eventcamera 100031e0 --cases 4 $(python "$EV" bomb col=3 dist=-1)     # 0 < cos <= cosMax
fi

echo "runs.sh: $FAILS failing run(s)"
[ $FAILS -eq 0 ]
