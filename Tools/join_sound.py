"""Rebuild the sound bank in a new checkout without replacing local work."""
from hashlib import sha256
import os
from pathlib import Path
from tempfile import NamedTemporaryFile

root = Path(__file__).resolve().parents[1]
target = root / "Content" / "DriveData" / "Sound.td"
expected = "fa294a95a9cc733ccc69188adcf328cca6016ea883588aef58b9cb1a2353f05d"

if target.exists():
    if sha256(target.read_bytes()).hexdigest() != expected:
        raise SystemExit("A different local sound bank exists. Keeping it untouched.")
    print("Sound bank verified")
else:
    target.parent.mkdir(exist_ok=True, parents=True)
    with NamedTemporaryFile(dir=target.parent) as temp:
        digest = sha256()
        for part in ("Sound.td.01", "Sound.td.02"):
            data = (root / "SourceData" / part).read_bytes()
            digest.update(data)
            temp.write(data)
        temp.flush()
        if digest.hexdigest() != expected:
            raise SystemExit("Sound bank checksum mismatch")
        os.link(temp.name, target)
    print("Sound bank restored and verified")
