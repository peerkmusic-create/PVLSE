"""Measure the production JUCE parameter-flag drain on a single machine."""
import argparse
import csv
import pathlib
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("baseline", type=pathlib.Path, help="directory with the baseline juce_FlagCache.h")
parser.add_argument("output", type=pathlib.Path)
parser.add_argument("--compiler", default="g++")
args = parser.parse_args()
project = pathlib.Path(__file__).resolve().parents[2]
candidate = project / "third_party/JUCE/modules/juce_audio_processors/utilities"
with tempfile.TemporaryDirectory() as work, args.output.open("w", newline="") as out:
    table = csv.writer(out)
    table.writerow("revision pair changed_per_instance blocks median_us p95_us p99_us p999_us max_us events checksum".split())
    binaries = {}
    for revision, header in [("0.5.25", args.baseline), ("0.5.26", candidate)]:
        path = pathlib.Path(work) / revision
        subprocess.run([args.compiler, "-O2", "-std=c++20", "-pthread", "-I", str(header),
                        str(project / "Tests/VstParameterDispatchBench.cpp"), "-o", str(path)], check=True)
        binaries[revision] = path
    for writes in [0, 1, 16, 4096]:
        for pair in range(3):
            observations = []
            for revision in list(binaries)[::1 if pair % 2 == 0 else -1]:
                fields = subprocess.check_output([binaries[revision], str(writes)], text=True).strip().split(",")
                table.writerow([revision, pair + 1, *fields])
                observations.append(fields[-2:])
            if observations[0] != observations[1]:
                raise RuntimeError("Event count or checksum mismatch")
