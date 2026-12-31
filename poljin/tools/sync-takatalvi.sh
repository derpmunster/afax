#!/usr/bin/env bash
# Copies the pedals, amps and cabinets from a checkout of github.com/derpmunster/takatalvi:
#   tools/sync-takatalvi.sh <checkout> <commit>
# Nothing in poljin/takatalvi/ is edited by hand. Improvements go into Poljin's own folders.
set -euo pipefail
from=$1; commit=$(git -C "$from" rev-parse "$2^{commit}")
to="$(cd "$(dirname "$0")/.." && pwd)/takatalvi"
files=(
  core/include/tkt/{DenormalGuard,Handover,Models,Pedals,Performance,Processor,Rng,StringInstrument,TextUtil,Tuning}.h
  core/src/{KindSwitch.h,TextUtil.cpp}
  core/src/pedals/{Ahjo,Avanto,Halla,Isku,Kaiku,Kide,Napa,Paine,Pakkanen,Railo,Revontuli,Routa,Table,Tuisku,Usva}.cpp
  core/src/pedals/{DriveTools,SpaceKit}.h
  core/src/tone/{CleanAmp,CrunchAmp,Gate,GuitarCabinet,ImpulseCabinet,IndustrialAmp,ModernAmp,CleanBassRig,DrivenBassRig,Kinds}.cpp
  core/src/strings/F4.h
  core/src/tone/{Convolver,D2,Filters,Kinds,Rig,StringGate}.h
)
rm -rf "$to/include" "$to/src"
for f in "${files[@]}"; do
  out="$to/${f#core/}"
  mkdir -p "$(dirname "$out")"
  { echo "// Copied from github.com/derpmunster/takatalvi, $f at ${commit:0:7}. Don't edit: see poljin/takatalvi/README.md."
    git -C "$from" show "$commit:$f"; } > "$out"
done
(cd "$to" && echo "$commit" > COMMIT && find include src -type f | LC_ALL=C sort | xargs sha256sum > SHA256SUMS)
echo "Copied ${#files[@]} files at $commit"
