"""Write prefiltered BC7 packets readable by any desktop GL 4.5 implementation."""
from functools import lru_cache
from assets import WORK, ROOT
import subprocess
import os


@lru_cache
def compiler():
    subprocess.run(['make', '--quiet', '.work/maryah-bc'], check=True, cwd=ROOT)
    return WORK/'maryah-bc'


def bc(bank, path, srgb=False):
    env = os.environ.copy()
    env['OMP_NUM_THREADS'] = env.get('TIDELINE_JOBS', '8')
    bank.f.flush()
    subprocess.run([compiler(), path, str(int(srgb))], stdout=bank.f, check=True, env=env)
