"""Confirm the three actual recordings in the exported mix, independently of the HUD."""
from pathlib import Path
import argparse
import struct
import subprocess
import numpy as np
from scipy import signal
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('movie',nargs='?',type=Path,default=root/'Docs/Media/Streets.mp4')
release=parser.parse_args().movie
if not release.is_file():parser.error('Pass the 1.1 Streets.mp4 video or capture it with Tools/preview.sh streets')
wave=subprocess.check_output(['ffmpeg','-loglevel','error','-threads','1','-i',release,'-vn','-ac','2','-ar','44100','-f','f32le','-'])
pcm=np.frombuffer(wave,'<f4').reshape((-1,2))
assert pcm.shape[0]>=int(35.7*44100)
def bandwidth(data):
    iir=signal.butter(3,[550,7300],btype='bandpass',fs=44100,output='sos')
    return signal.sosfilt(iir,data)[::2]
music=['Freeway Fumes','All Night Road','Hot Roadway']
limits=[(13.0,15.8),(21.67,21.95),(28.13,28.4)]
with (root/'Content/DriveData/Sound.td').open('rb') as bank:
    tag,rate,count=struct.unpack('<4sII',bank.read(12))
    assert tag==b'TDS1' and rate==44100 and count>=3
    for n in range(count):
        channels,size=struct.unpack('<II',bank.read(8))
        if n<count-3:bank.seek(channels*size*2,1);continue
        assert channels==2
        song=n-count+3
        frames=int(3*rate)
        audio=np.frombuffer(bank.read(channels*frames*2),'<i2').reshape((-1,channels))
        bank.seek(channels*(size-frames)*2,1)
        results=[]
        for ch in range(2):
            x=bandwidth(pcm[:,ch]);y=bandwidth(audio[:,ch].astype('float32')/32768)
            # Bandpass both sides before matching so engine rumble cannot dominate.
            match=signal.correlate(x,y,mode='valid',method='fft')
            energies=np.r_[0,np.cumsum(x*x)]
            match/=np.sqrt(np.maximum(energies[len(y):]-energies[:-len(y)],.0001)*(y@y))
            t=int(np.argmax(match))
            results.append((round(t*2/rate,4),round(float(match[t]),3)))
        print(music[song], 'left and right (start in seconds, normalised match)',results,flush=True)
        for sec,match in results:
            assert limits[song][0]<sec<limits[song][1] and match>.20,(music[song],sec,match)
        assert abs(results[0][0]-results[1][0])<.001,'Channel alignment error'
print('All three recordings audible in stereo in their intended chapters.')
