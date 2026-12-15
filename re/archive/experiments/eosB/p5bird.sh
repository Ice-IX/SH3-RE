#!/bin/sh
# bird.sh NEW FUNC [args...]: the BirdCtrl runs (h_birdctrl.py); our statics' addresses from NEW's map
NEW=$1; FUNC=$2; shift 2
ME=$(cd "$(dirname "$0")" && pwd)
HERE=$ME/../p5   # eosB copy
MAP="${NEW%.act}.map"
a() { grep " $1 " "$MAP" | awk '{print $3}' | head -1; }
R='?g_pBirdRoot@@3PAUsObject@@A'; D='?g_fBirdDist2@@3MA'; P='?g_fBirdRepel@@3MA'
sh "$ME/p5ec.sh" "$NEW" "$FUNC" --harness "$HERE/h_birdctrl.py" \
  --name "$R=1001f184,$(a $R)" --name "$D=1001f1a4,$(a $D)" --name "$P=1001f1a8,$(a $P)" \
  --set "$R=0x05820000" --set "$D=0x3f800000" --set "$P=0x40a00001" \
  --ret-of 'imp:kernel.dll!?FindBypID@sRuntimeInstance@@QAEPAU1@PAIE@Z=0x05800000' \
  --ret-of indirect:0x06806110=0x05810000 --ret-of indirect:0x06807020=1 --ret-of indirect:0x06808020=0 \
  --pop 6806110=0 --pop 6807020=4 --pop 6808020=4 "$@"
