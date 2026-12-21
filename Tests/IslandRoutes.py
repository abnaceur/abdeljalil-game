"""Provide the editor test's ground samples to the shared gameplay test."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
from districts import LAYOUT, read, samples
with Path(sys.argv[1]).open('w',encoding='utf-8') as out:
    for code,name,kind,(x,y,z) in samples(read(LAYOUT)['placements']):
        print(x,-y,z,kind,code,name,file=out)
