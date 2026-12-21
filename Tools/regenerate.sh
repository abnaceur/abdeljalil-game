#!/usr/bin/env bash
# Optional authoring workflow. The checked-in game data already includes these outputs.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
export TIDELINE_ART="${TIDELINE_ART:-$HOME/project/3d-modeling}"
if [[ ! -d "$TIDELINE_ART" && -d "$HOME/project/3D-modeling" ]]; then
    export TIDELINE_ART="$HOME/project/3D-modeling"
fi
py="${PYTHON:-.work/venv/bin/python}"
if [[ ! -x "$py" ]]; then py=python3; fi
blender="${BLENDER:-blender}"
base=( -b --factory-startup --disable-autoexec -t 3 )
export OPENBLAS_NUM_THREADS=2 OMP_NUM_THREADS=2
mkdir -p .work
"$py" -c 'import numpy, scipy, PIL, cv2'
for file in "$TIDELINE_ART"/{game_build/work/web/studio.glb,Abdeljalil_UE5/Source/Abdeljalil_Game.blend,Abdeljalil_Realistic_UE5/Source/Abdeljalil_GameReady.blend,nora/enhanced/Nora_Light.blend}; do
    [[ -r "$file" ]] || { echo "Missing art input $file" >&2; exit 2; }
done
# Use matching art if an earlier authoring session has left a local snapshot.
cp -- "$TIDELINE_ART/game_build/work/web/studio.glb" .work/Abdeljalil.glb
"$blender" "${base[@]}" "$TIDELINE_ART/Abdeljalil_UE5/Source/Abdeljalil_Game.blend" --python-exit-code 1 -P Tools/driver.py
"$blender" "${base[@]}" --python-exit-code 1 -P Tools/distance_meshes.py
"$py" Tools/districts.py
"$py" Tools/world.py
"$py" Tools/circuit.py
make -j2 walkways
"$py" Tools/vehicles.py
"$py" Tools/formula.py
"$blender" "${base[@]}" --python-exit-code 1 -P Tools/export_fleet.py -- --formula
"$py" Tools/collection.py
"$blender" "${base[@]}" --python-exit-code 1 -P Tools/export_fleet.py -- --collection
"$blender" "${base[@]}" --python-exit-code 1 -P Tools/export_fleet.py
actor="$TIDELINE_ART/Abdeljalil_Realistic_UE5/Source/Abdeljalil_GameReady.blend"
"$blender" "${base[@]}" "$actor" --python-exit-code 1 -P Tools/extract_actor.py
"$py" Tools/sparring.py
"$blender" "${base[@]}" "$actor" --python-exit-code 1 -P Tools/export_sparring.py
"$py" Tools/pack.py scenery districts character
"$blender" "${base[@]}" "$TIDELINE_ART/nora/enhanced/Nora_Light.blend" --python-exit-code 1 -P Tools/export_nora.py
"$py" Tools/passenger_seat.py
"$blender" "${base[@]}" --python-exit-code 1 -P Tools/export_fleet.py -- --seat
"$py" Tools/pack_nora.py
"$py" Tools/interface.py
"$py" Tools/citizens.py
"$py" Tools/boulevard.py
"$blender" "${base[@]}" --python-exit-code 1 -P Tools/export_boulevard.py
make -j2 boulevard-probe
"$py" Tools/sound.py
make -j2 splash
"$blender" "${base[@]}" --python-exit-code 1 -P Tests/FBX.py
./Unreal.sh check
