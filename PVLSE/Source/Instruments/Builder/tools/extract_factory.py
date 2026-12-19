"""Recover the exact embedded anonymous sound bank from the released VST3."""
import argparse
import hashlib
from pathlib import Path
import struct
import zipfile

parser = argparse.ArgumentParser()
parser.add_argument("plugin", type=Path)
parser.add_argument("destination", type=Path, nargs="?", default=Path(__file__).resolve().parents[1] / "Factory.zip")
args = parser.parse_args()
data = args.plugin.read_bytes()
signature = b"PK\x05\x06"
end = len(data)
while True:
    end = data.rfind(signature, 0, end)
    if end < 0:
        raise SystemExit("No se ha encontrado el banco de esta versión.")
    if end + 22 > len(data):
        continue
    disk, cd_disk, count_local, count, cd_length, cd_offset, comment = struct.unpack_from("<4H2IH", data, end + 4)
    start = end - cd_length - cd_offset
    if disk or cd_disk or count != 3095 or start < 0 or data[start:start+4] != b"PK\x03\x04":
        continue
    bank = data[start:end+22+comment]
    if hashlib.sha256(bank).hexdigest() != "55a55fb5299b86b5cf7e2e47e1df7191c10d2d195ee761bea02fb2ad87df9634":
        continue
    args.destination.write_bytes(bank)
    with zipfile.ZipFile(args.destination) as archive:
        assert archive.testzip() is None and "harmonics.bin" in archive.namelist()
    print(args.destination)
    break
