"""Pack the island's actual day and night reflection atlas."""
from maryah import HOME, WORK, DESKTOP, ROOT, File, bc
import subprocess
import sys

if '--pack' not in sys.argv:
    subprocess.run(['make', '.work/maryah-probe'], check=True, cwd=ROOT)
    subprocess.run([WORK/'maryah-probe'], check=True, cwd=ROOT)
bank = File(WORK/'MaryahProbes.td')
bank.write(b'TMP1')
bc(bank, HOME/'T_AMI_Probes.png')
bank.close()
(WORK/'MaryahProbes.td').replace(DESKTOP/'MaryahProbes.td')
