"""Assemble a native Tideline playthrough from Unreal captures and the stereo mixer."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys

def encode(directory,output=None):
    directory=Path(directory).resolve()
    output=Path(output).expanduser().resolve() if output else directory/'Tideline-Unreal.mp4'
    output.parent.mkdir(exist_ok=True,parents=True)
    marker=directory/'film.passed'
    if not marker.is_file():raise RuntimeError('Unreal did not finish recording under '+str(directory))
    info=marker.read_text(encoding='utf-8-sig').split()
    frames,rate=int(info[0]),int(info[3])
    if rate!=30 or not 0<frames<=4200:raise RuntimeError('Unexpected frame or sample rate')
    source=directory/'sound.pcm'
    if source.stat().st_size!=frames*4*44100//rate:raise RuntimeError('Unmatched sound duration')
    size=None
    for index in range(frames):
        f=directory/f'f{index:05d}.png'
        with f.open('rb') as stream:header=stream.read(24)
        if header[:8]!=b'\x89PNG\r\n\x1a\n' or f.stat().st_size<14000:raise RuntimeError('Incomplete frame '+str(f))
        dims=struct.unpack('>II',header[16:])
        if size and size!=dims:raise RuntimeError('Frame size changed at '+str(f))
        size=dims
    if len(list(directory.glob('f?????.png')))!=frames:raise RuntimeError('Unexpected frame count')
    fade=min(frames/rate/3,1.45)
    tmp=output.with_name(output.stem+'.part.mp4')
    args=['ffmpeg','-v','warning','-y','-filter_threads','2','-threads','2','-framerate',str(rate),
          '-i',str(directory/'f%05d.png'),'-f','s16le','-ar','44100','-ac','2','-i',str(source),
          '-vf','scale=out_color_matrix=bt709:out_range=tv,format=yuv420p,fade=t=in:d=0.2',
          '-af',f'afade=t=out:st={frames/rate-fade:.5f}:d={fade:.5f}',
          '-c:v','libx264','-threads','3','-crf','17','-preset','veryfast','-pix_fmt','yuv420p',
          '-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709',
          '-c:a','aac','-b:a','192k','-movflags','+faststart','-metadata','title=Tideline | Unreal Engine gameplay',
          '-metadata','comment=Map data © OpenStreetMap contributors, ODbL 1.0. https://www.openstreetmap.org/copyright',str(tmp)]
    subprocess.run(args,check=True)
    streams=json.loads(subprocess.check_output(['ffprobe','-v','error','-of','json','-show_streams',str(tmp)]))['streams']
    video=next(s for s in streams if s['codec_type']=='video')
    audio=next(s for s in streams if s['codec_type']=='audio')
    if int(video['nb_frames'])!=frames or int(audio['channels'])!=2 or abs(float(audio['duration'])-frames/rate)>.05:
        raise RuntimeError('Encoded film has an incorrect length or channel count')
    tmp.replace(output)
    print(f'Verified {frames} Unreal frames at {size[0]} x {size[1]}, {frames/rate:.2f} seconds. {output}')
    return output

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('captures',type=Path)
    parser.add_argument('--output',type=Path)
    options=parser.parse_args()
    try:encode(options.captures,options.output)
    except (OSError,RuntimeError,subprocess.SubprocessError,ValueError) as error:
        sys.exit(str(error))
