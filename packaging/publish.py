"""Replace only Bridge Linux packages, after all four have been built."""
import re
import shutil
import sys
from pathlib import Path

source, dest = map(Path, sys.argv[1:])
patterns = [
    r"switchlink-bridge_(\d+\.\d+\.\d+)(?:~(alpha))?-\d+_amd64\.deb",
    r"switchlink-bridge-(\d+\.\d+\.\d+)(alpha)?-\d+-x86_64\.pkg\.tar\.zst",
    r"switchlink-bridge-(\d+\.\d+\.\d+)(?:~(alpha))?-\d+\.x86_64\.rpm",
    r"SwitchLink-Bridge-(\d+\.\d+\.\d+)(?:-(alpha))?-x86_64\.AppImage",
]
def packages(folder):
    for path in folder.iterdir():
        for pattern in patterns:
            match = re.fullmatch(pattern, path.name)
            if match and path.is_file():
                yield path, pattern, match.groups()

files = list(packages(source))
if (len(files) != 4 or len({p for _, p, _ in files}) != 4 or
        len({v for _, _, v in files}) != 1 or not all(p.stat().st_size for p, _, _ in files)):
    sys.exit("Incomplete package set")
dest.mkdir(exist_ok=True)
for path, _, _ in files:
    shutil.move(str(path), str(dest / path.name))
for old, _, _ in packages(dest):
    if old.name not in {p.name for p, _, _ in files}:
        old.unlink()
