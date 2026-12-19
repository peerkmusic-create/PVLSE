"""Exercise Playlist gestures, opening the instrument and moving collected projects."""
from pathlib import Path
import os
import subprocess
import sys

if len(sys.argv) != 3:
    raise SystemExit("python Tests/RunFLoops043.py /path/to/PVLSE /new/output/directory")
exe = Path(sys.argv[1]).resolve(strict=True)
dest = Path(sys.argv[2]).resolve()
dest.mkdir(parents=True, exist_ok=False)
env = {k: v for k, v in os.environ.items() if not k.startswith("PVLSE_QA_")}
env.update(PVLSE_QA_043="1", PVLSE_QA_WINDOWS="1")
subprocess.run([str(exe), "--qa-headless", str(dest)], env=env, timeout=180, check=True)
report = (dest / "validation.txt").read_text(encoding="utf-8-sig")
print(report)
if not report.rstrip().endswith("FAILURES 0"):
    raise SystemExit(1)
