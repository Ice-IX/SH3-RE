#!/bin/sh
# ltcg.sh OUTDIR [--report-only X.cpp ...]: ltcgmatch over all 37 SH3Sim TUs (the 36 + SimRefs.cpp, link order of
# the reports) with the reports written to OUTDIR (SH3MATCH_PROGRESS; seeded from re/progress/sh3sim), so P8's
# experiments do not touch the shared reports.  OUTDIR=shared writes the shared re/progress (final run only).
# (P8, docs/dll-rebuild/P8.md)
set -e
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
OUT=$1; shift
if [ "$OUT" != shared ]; then
  mkdir -p "$OUT"
  if [ ! -d "$OUT/sh3sim" ]; then cp -r "$ROOT/re/progress/sh3sim" "$OUT/sh3sim"; fi
  export SH3MATCH_PROGRESS="$OUT"
fi
cd "$ROOT/src/silenthunter_root/silenthunter3/src/SH3Sim"
python "$ROOT/re/tools/ltcgmatch.py" Sim.cpp Airplane.cpp CostalDefense.cpp Hydro.cpp Ship.cpp Submarine.cpp \
  BoldsLauncher.cpp Cannon.cpp DCRack.cpp Hedgehog.cpp KGun.cpp Searchlight.cpp SubTorpedoSys.cpp Turret.cpp \
  AIAirplane.cpp AICostalDefense.cpp AIFight.cpp AIHumanSub.cpp AIShip.cpp AIUnit.cpp Bold.cpp Bomb.cpp \
  DepthCharge.cpp Shell.cpp Torpedo.cpp LuTorpedo.cpp FaTorpedo.cpp AcousticTorpedo.cpp SimNetEx.cpp \
  SimMessages.cpp SimNet.cpp SimLabel.cpp Extensible.cpp Funnel.cpp Sensor.cpp SimUnit.cpp SimRefs.cpp "$@"
