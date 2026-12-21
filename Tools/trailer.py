#!/usr/bin/env python3
"""Render the cinematic trailer with the OpenGL companion and encode it.

    python3 Tools/trailer.py [--size 1920x1080] [--out Docs/Media/Trailer.mp4] [--reuse]

The scripted camera work lives in Tests/Trailer.h. This script builds the
capture, streams frames to FFmpeg, then adds the titles from timeline.tsv and
mixes the Island Breeze theme with the game's own sound. --reuse skips the
capture and only re-runs the titles and audio from the last render.
"""
import argparse
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FONTS = Path("/usr/share/fonts/truetype/noto")
RATE = 30


def escape(text):
    return text.replace("\\", "\\\\").replace("'", "’").replace(":", "\\:").replace("%", "\\%")


def window(start, end, fade=0.45):
    return (f"if(lt(t,{start:.3f}),0,if(lt(t,{start + fade:.3f}),(t-{start:.3f})/{fade},"
            f"if(lt(t,{end - fade:.3f}),1,if(lt(t,{end:.3f}),({end:.3f}-t)/{fade},0))))")


def titles(timeline, width, height):
    rows = [line.rstrip("\n").split("\t") for line in timeline.read_text().splitlines() if line.strip()]
    starts = [(int(r[0]) / RATE, r[1], r[2] if len(r) > 2 else "", r[3] if len(r) > 3 else "") for r in rows]
    total = starts[-1][0]
    scale = height / 1080
    filters = []
    bold, light, black = FONTS / "NotoSansDisplay-SemiBold.ttf", FONTS / "NotoSansDisplay-Light.ttf", FONTS / "NotoSansDisplay-Black.ttf"
    for index, (start, name, title, subtitle) in enumerate(starts[:-1]):
        if not title:
            continue
        end_of_shot = starts[index + 1][0]
        if name in ("map", "finale"):
            # Centre card. The finale card sits on the cloud layer, so it is dark.
            if name == "map":
                a, b, colour, shade = start + 0.9, start + 6.2, "white", "black@0.45"
            else:
                a, b, colour, shade = total - 4.6, total - 0.25, "0x1d2d44", "white@0.0"
            spaced = " ".join(title)
            filters.append(
                f"drawtext=fontfile='{black}':text='{escape(spaced)}':fontsize={int(150 * scale)}:fontcolor={colour}:"
                f"shadowcolor={shade}:shadowx={int(3 * scale)}:shadowy={int(3 * scale)}:"
                f"x=(w-text_w)/2:y=(h-text_h)/2-{int(40 * scale)}:alpha='{window(a, b, 0.8)}'")
            filters.append(
                f"drawtext=fontfile='{light}':text='{escape(subtitle.upper())}':fontsize={int(44 * scale)}:fontcolor={colour}:"
                f"shadowcolor={shade}:shadowx={int(2 * scale)}:shadowy={int(2 * scale)}:"
                f"x=(w-text_w)/2:y=(h)/2+{int(80 * scale)}:alpha='{window(a + 0.5, b, 0.8)}'")
            continue
        a = start + 0.5
        b = min(end_of_shot - 0.2, a + 3.6)
        x, y = int(110 * scale), int(height - 260 * scale)
        filters.append(
            f"drawbox=x={x}:y={y - int(18 * scale)}:w={int(70 * scale)}:h={max(2, int(5 * scale))}:color=0x49d6ff@1:t=fill:"
            f"enable='between(t,{a + 0.15:.3f},{b - 0.15:.3f})'")
        filters.append(
            f"drawtext=fontfile='{bold}':text='{escape(title)}':fontsize={int(84 * scale)}:fontcolor=white:"
            f"shadowcolor=black@0.55:shadowx={int(3 * scale)}:shadowy={int(3 * scale)}:x={x}:y={y}:alpha='{window(a, b)}'")
        if subtitle:
            filters.append(
                f"drawtext=fontfile='{light}':text='{escape(subtitle.upper())}':fontsize={int(36 * scale)}:fontcolor=white:"
                f"shadowcolor=black@0.55:shadowx=2:shadowy=2:x={x + 4}:y={y + int(104 * scale)}:alpha='{window(a + 0.25, b)}'")
    return filters, total


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--size", default="1920x1080")
    parser.add_argument("--out", default="Docs/Media/Trailer.mp4")
    parser.add_argument("--work", default=".work/trailer-reel")
    parser.add_argument("--reuse", action="store_true")
    args = parser.parse_args()
    width, height = (int(v) for v in args.size.split("x"))
    os.chdir(ROOT)
    work = Path(args.work)
    work.mkdir(parents=True, exist_ok=True)
    visual = work / "visual.mp4"

    if not args.reuse:
        subprocess.run(["make", "-j3", ".work/trailer"], check=True)
        env = dict(os.environ, TD_CINEMATIC="1")
        if env.get("TD_GPU", "nvidia") == "nvidia":
            env.update(__NV_PRIME_RENDER_OFFLOAD="1", __GLX_VENDOR_LIBRARY_NAME="nvidia")
        capture = subprocess.Popen([".work/trailer", str(work), "movie", str(width), str(height)],
                                   stdout=subprocess.PIPE, env=env)
        encode = subprocess.run(
            ["ffmpeg", "-v", "warning", "-y", "-f", "rawvideo", "-pixel_format", "rgb24",
             "-video_size", f"{width}x{height}", "-framerate", str(RATE), "-i", "-",
             "-vf", "vflip", "-c:v", "libx264", "-preset", "medium", "-crf", "14", "-pix_fmt", "yuv444p",
             str(visual)], stdin=capture.stdout)
        capture.stdout.close()
        if capture.wait() or encode.returncode:
            sys.exit("Trailer capture failed")

    filters, total = titles(work / "timeline.tsv", width, height)
    filters += [f"fade=t=in:st=0:d=1.2", f"fade=t=out:st={total - 0.9:.3f}:d=0.9",
                "scale=out_color_matrix=bt709:out_range=tv", "format=yuv420p"]
    script = work / "filters.txt"
    fade = total - 2.6
    script.write_text(
        "[0:v]" + ",".join(filters) + "[v];"
        "[1:a]volume=0.9[sfx];[2:a]volume=1.35[music];"
        f"[sfx][music]amix=inputs=2:duration=first:normalize=0,afade=t=in:d=1,afade=t=out:st={fade:.3f}:d=2.5,"
        "alimiter=limit=0.95[a]")
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    pcm = ["-f", "s16le", "-ar", "44100", "-ac", "2"]
    subprocess.run(
        ["ffmpeg", "-v", "warning", "-y", "-i", str(visual), *pcm, "-i", str(work / "sound.pcm"),
         *pcm, "-i", str(work / "music.pcm"), "-filter_complex_script", str(script),
         "-map", "[v]", "-map", "[a]", "-c:v", "libx264", "-preset", "slow", "-crf", "17",
         "-color_primaries", "bt709", "-color_trc", "bt709", "-colorspace", "bt709",
         "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart",
         "-metadata", "title=Tideline | Trailer",
         "-metadata", "comment=Map data © OpenStreetMap contributors, ODbL 1.0. https://www.openstreetmap.org/copyright",
         str(out)], check=True)
    print(f"{out} ({total:.1f} s)")


if __name__ == "__main__":
    main()
