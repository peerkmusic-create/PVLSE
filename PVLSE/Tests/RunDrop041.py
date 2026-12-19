"""Run instrument replacement tests with a built PVLSE and a VST3 instrument."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

if len(sys.argv) != 3:
    raise SystemExit("python Tests/RunDrop041.py /path/to/PVLSE '/path/to/Peerk Circuit 338.vst3'")
host, instrument = [str(Path(p).resolve(strict=True)) for p in sys.argv[1:]]
env = dict(os.environ, PVLSE_QA_041="1", PVLSE_QA_PRINT_VST3=instrument)
with tempfile.TemporaryDirectory() as output:
    result = subprocess.run([host, "--qa-headless", output], env=env, timeout=160)
    report = (Path(output) / "validation.txt").read_text(encoding="utf-8-sig")
    print(report)
    if result.returncode or not report.rstrip().endswith("FAILURES 0"):
        raise SystemExit(1)
