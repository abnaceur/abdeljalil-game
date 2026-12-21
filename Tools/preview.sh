#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
dir=".work/reel"
name=Gameplay
if [[ "${1:-}" == "collection" ]]; then
    dir=".work/collection-reel"
    name=Collection
elif [[ "${1:-}" == "streets" ]]; then
    dir=".work/street-reel"
    name=Streets
elif [[ "${1:-}" == "nora" ]]; then
    dir=".work/nora-reel"
    name=Nora
elif [[ "${1:-}" == "islands" ]]; then
    dir=".work/islands-reel"
    name=Islands
elif [[ "${1:-}" == "marina" ]]; then
    dir=".work/marina-reel"
    name=Marina
fi
mkdir -p "$dir" Docs/Media
make -j3 .work/preview
.work/preview "$dir" movie "${1:-}" |
    ffmpeg -v warning -y -filter_threads 2 -f rawvideo -pixel_format rgb24 -video_size 1280x720 -framerate 30 -i - \
    -vf 'vflip,scale=out_color_matrix=bt709:out_range=tv,format=yuv420p,fade=t=in:d=0.28' \
    -color_primaries bt709 -color_trc bt709 -colorspace bt709 -an -threads 3 -c:v libx264 -preset veryfast -crf 17 "$dir"/visual.mp4
fade=$(ffprobe -v error -show_entries format=duration -of csv=p=0 "$dir"/visual.mp4 | awk '{print $1 - 1.5}')
ffmpeg -v warning -y -i "$dir"/visual.mp4 -f s16le -ar 44100 -ac 2 -i "$dir"/sound.pcm \
    -c:v copy -c:a aac -b:a 192k -af "afade=t=out:st=$fade:d=1.45" -shortest -movflags +faststart \
    -metadata title="Tideline | $name" -metadata comment="Map data © OpenStreetMap contributors, ODbL 1.0. https://www.openstreetmap.org/copyright" \
    "$dir"/Gameplay.mp4
if [[ "$name" == Streets || "$name" == Nora || "$name" == Islands || "$name" == Marina ]]; then
    python3 Tools/chapters.py "--$1" "$dir"/Gameplay.mp4 "$dir"/Controls.mp4
    mv -- "$dir"/Controls.mp4 "Docs/Media/$name.mp4"
else
    mv -- "$dir"/Gameplay.mp4 "Docs/Media/$name.mp4"
fi
