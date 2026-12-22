"""Collect the prebuilt Linux content tools. Godot and i386 system libraries are external."""
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED
import shutil
import subprocess

root=Path(__file__).resolve().parents[1]
output=root/'build/studio3d-kit.zip'
paths=['docs/3d/2026-12-20_08_Godot_Dumlet_게임_제작_안내_completed.md','scripts/studio3d.py','scripts/godot-env.sh','scripts/dumlet_link.py',
       'runtime/link/files.inc','runtime/link/game.mk','vendor/dumlet/out/dumletc',
       'godot/addons/dumlet/dumlet.gdextension','godot/addons/dumlet/libdumlet.so',
       'build/players/studio','build/players/studio.gpe','build/players/lod-probe',
       'tests/studio-player.py']
paths+=['runtime/iso/'+f for f in ['content.mk','material.mk','scenery.gd','lod_glb.gd','scene.gd','level_export.gd','rig_export.gd',
                                 'studio/studio.dum','lod.py','nodes.py']]
for folder in ['editor','starter']:
    paths+=sorted(str(p.relative_to(root)) for p in (root/'runtime/iso'/folder).rglob('*')
                  if p.is_file() and not p.name.endswith('.uid'))
with TemporaryDirectory(dir=output.parent) as tmp:
    kit=Path(tmp)/'studio3d'
    for name in paths:
        dest=kit/name
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(root/name,dest)
    command='source scripts/godot-env.sh; godot=$(command -v "$bin"); export GODOT=$(realpath "$godot"); exec python3 "$1"'
    subprocess.run(['bash','-ec',command,'test',kit/'tests/studio-player.py'],cwd=root,check=True)
    archive=Path(tmp)/output.name
    with ZipFile(archive,'w',ZIP_DEFLATED) as z:
        for name in paths: z.write(kit/name,'studio3d/'+name)
    archive.replace(output)
print(output)
