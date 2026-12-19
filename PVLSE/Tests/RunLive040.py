"""Run hosted 48 kHz launch, mapping, instrument and capture tests with a clean output directory."""
import math
import os
from pathlib import Path
import struct
import subprocess
import sys
import wave

if len(sys.argv) != 3:
    raise SystemExit("python Tests/RunLive040.py /path/to/PVLSE /path/to/new-test-output")
destination = Path(sys.argv[2]).resolve()
destination.mkdir(parents=True, exist_ok=False)
with wave.open(str(destination / "pulse.wav"), "wb") as w:
    w.setparams((1, 2, 48000, 0, "NONE", ""))
    w.writeframes(b"".join(struct.pack("<h", int(2800*math.sin(2*math.pi*i*196/48000))) for i in range(82286)))
env = dict(os.environ, PVLSE_QA_040="1")
subprocess.run([str(Path(sys.argv[1]).resolve()), "--qa-headless", str(destination)], env=env, check=True, timeout=160)
report = (destination / "validation.txt").read_text(encoding="utf-8-sig")
print(report)
if not report.rstrip().endswith("FAILURES 0"):
    raise SystemExit(1)
