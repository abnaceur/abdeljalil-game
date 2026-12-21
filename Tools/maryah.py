"""Al Maryah, in UE axes and metres. Both editions share these baked maps."""
import argparse
import json
import subprocess
from pathlib import Path
from PIL import Image
from assets import RAW, ROOT, DESKTOP, WORK, File, pack_image

HOME = RAW / 'Maryah'
SKIES = [
    ('kloofendal_48d_partly_cloudy_puresky', .43),
    ('kloppenheim_06_puresky', .395),
    ('kloppenheim_02_puresky', .026),
    ('qwantani_sunset_puresky', .335),
    ('kloofendal_43d_clear_puresky', .53)
]
COAST = json.loads((HOME/'Boundary.json').read_text())


def boundary():
    points = [f'    V({x:.3f}f, {y:.3f}f),\n' for x, y in COAST]
    (ROOT/'Source/Tideline/Core/MaryahShore.inl').write_text(
        '// Derived from Boundary.json by Tools/maryah.py. © OpenStreetMap contributors.\n'
        + ''.join(points))


def skies(directory):
    if directory:
        subprocess.run(['make', '.work/maryah-sky'], check=True, cwd=ROOT)
    out = File(WORK/'MaryahSky.td')
    out.put('4sI', b'TMS1', len(SKIES))
    for mode, (name, gain) in enumerate(SKIES):
        dest = HOME/'Skies'/f'T_AMI_Sky{mode}.png'
        if directory:
            subprocess.run([WORK/'maryah-sky', directory/f'{name}_4k.hdr', dest,
                            str(mode), '4096', str(gain)], check=True)
        with Image.open(dest) as texture:
            assert texture.size == (4096, 1024)
            pack_image(out, texture, 0)
    out.close()
    (WORK/'MaryahSky.td').replace(DESKTOP/'MaryahSky.td')


if __name__ == '__main__':
    cli = argparse.ArgumentParser()
    cli.add_argument('--hdr', type=Path, help='Directory of source panoramas to reproject')
    args = cli.parse_args()
    boundary()
    skies(args.hdr)
