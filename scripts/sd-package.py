"""Validate and package the demo folders for a Caanoo SD card."""
from pathlib import Path
import subprocess
import zipfile

root = Path(__file__).resolve().parent.parent
target = root / "dist/cloudpost.zip"
sources = {}
for name in ("dawn", "flight", "moonwake", "starcatch"):
    folder = root / "dist/cloudpost" / name
    binary = folder / (name + ".gpe")
    with (root / "build/cloud" / (name + "-arm.txt")).open("wb") as report:
        subprocess.run(["bash", str(root / "verify.sh"), str(binary)],
                       stdout=report, check=True)
    for path, original in [
        (binary, root / "build/cloud/arm"),
        (folder / "scene.level", root / "samples" / (name + ".level")),
        (folder / "game.vm", root / "build/cloud" / ("offline-" + name) / "game.vm"),
    ]:
        if not path.stat().st_size or path.read_bytes() != original.read_bytes():
            raise SystemExit(f"Rebuild with ./cloudpost.sh all before packing {path}")
        sources[f"game/{name}/{path.name}"] = path
temp = target.with_suffix(".zip.tmp")
with zipfile.ZipFile(temp, "w", zipfile.ZIP_DEFLATED) as package:
    for arc, path in sources.items():
        package.write(path, arc)
with zipfile.ZipFile(temp) as package:
    if package.testzip() or any(package.read(arc) != path.read_bytes() for arc, path in sources.items()):
        raise SystemExit("SD archive verification failed")
temp.replace(target)
print(f"Verified {target} ({len(sources)} files)")
