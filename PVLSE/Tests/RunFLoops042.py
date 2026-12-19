"""Run the native F Loops integration and audio test with a fresh output directory."""
import os
from pathlib import Path
import subprocess
import sys
if len(sys.argv)!=3:
    raise SystemExit("python Tests/RunFLoops042.py /path/to/PVLSE /new/output/directory")
exe=Path(sys.argv[1]).resolve(strict=True)
dest=Path(sys.argv[2]).resolve()
dest.mkdir(parents=True,exist_ok=False)
result=subprocess.run([exe, "--qa-headless",dest],env=dict(os.environ,PVLSE_QA_042="1"),timeout=170)
report=(dest/"validation.txt").read_text(encoding="utf-8-sig")
print(report)
if result.returncode or not report.rstrip().endswith("FAILURES 0"):
    raise SystemExit(1)
