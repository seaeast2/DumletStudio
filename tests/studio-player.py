"""Exercise the authoring workflow with native compilers disabled."""
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile
import os
import subprocess
import sys
import time

studio=Path(__file__).resolve().parents[1]
players=studio/'build/players'
with TemporaryDirectory(dir=studio/'build') as tmp:
    root=Path(tmp)
    project=root/'beacon'
    env=dict(os.environ,STUDIO=str(studio),PATH=str(root)+':'+os.environ['PATH'])
    for name in ['gcc','g++','cc','c++','clang','clang++','arm-gph-linux-gnueabi-gcc']:
        stub=root/name
        stub.write_text('#!/bin/sh\ntouch "'+str(root/'used')+'"\nexit 99\n')
        stub.chmod(0o755)

    def run(*args,fail=False):
        result=subprocess.run(args,cwd=project if project.exists() else root,env=env,
                              stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=120)
        log=result.stdout.decode(errors='replace')
        if bool(result.returncode)!=fail or not fail and ('SCRIPT ERROR' in log or 'ERROR:' in log):
            raise RuntimeError(log)
        return log

    def package():
        run('make','-s','package')
        assert (project/'build/beacon').read_bytes()==(players/'studio').read_bytes()
        assert (project/'build/beacon.gpe').read_bytes()==(players/'studio.gpe').read_bytes()
        with ZipFile(archive) as z:
            return {p:z.read(p) for p in z.namelist()}

    def edit(path,a,b):
        text=path.read_text()
        assert a in text
        path.write_text(text.replace(a,b))

    archive=project/'dist/beacon.zip'
    create=[sys.executable,studio/'scripts/studio3d.py','new',project]
    run(*create)
    run(*create,fail=True)
    run('make','-s','editor-check')
    run('./build/beacon','--smoke')
    # Exercise the menu signal in a disposable copy of the editor plugin.
    # The child build restores the original plugin from the toolkit.
    plugin=project/'addons/studio_iso/native.gd'
    edit(plugin,'    print("Dumlet Studio native 3D tools ready")',
         '    menu.id_pressed.emit(1)')
    command='cd "$STUDIO"; source scripts/godot-env.sh; exec "$bin" --headless --path "$1" --import'
    log=run('bash','-ec',command,'editor',project)
    assert 'Dumlet Studio: make package PID' in log,log
    for _ in range(600):
        if (project/'dist/beacon.zip.sha256').exists() and (project/'build/beacon.gpe').exists(): break
        time.sleep(.1)
    assert archive.exists(),log
    editor_zip=archive.read_bytes()
    before=package()
    assert archive.read_bytes()==editor_zip
    edit(project/'main.dum','speed=3','speed=5')
    rules=package()
    assert [k for k in rules if rules[k]!=before[k]]==['game/beacon/game.vm']
    level=project/'levels/stage_001.tscn'
    edit(level,'Vector3(4,','Vector3(5,')
    moved=package()
    changes={k for k in moved if moved[k]!=rules[k]}
    assert 'game/beacon/levels.bin' in changes and changes<={'game/beacon/'+k for k in ['levels.bin','nodes.bin']},changes
    saved=archive.read_bytes()
    assert package()==moved and saved==archive.read_bytes()
    edit(level,'model = 1','model = 9')
    assert 'model or height' in run('make','-s','package',fail=True)
    assert archive.read_bytes()==saved
    run('./build/beacon','--smoke')
    # The same player must dispatch the right heap ABI for both projects.
    assert not (project/'build/game.vm').read_bytes().startswith(b'!arc_v2\n')
    edit(level,'model = 9','model = 1')
    edit(project/'project.json','"version": 1','"version": 1, "arc": true')
    edit(project/'main.dum','int main() {','''import refcnt;
int released=0;
class Unit {
    ~Unit() { released++; }
};
class Holder<T> {
    T item;
};
int main() {
    local Holder<Unit> owner=new Holder<Unit>();
    {
        local Unit unit=new Unit();
        owner.item=unit;
    }
    clearmem();
    if (released!=0||refcnt(owner.item)!=1)return 1;
    owner.item=null;
    clearmem();
    if (released!=1)return 1;
''')
    assert package()['game/beacon/game.vm'].startswith(b'!arc_v2\n')
    run('./build/beacon','--smoke')
    assert not (root/'used').exists()
    assert not any(p.suffix in {'.c','.cpp','.h','.cc'} for p in project.rglob('*'))
    print('Beacon editor, player, ZIP, rules, placement and failed export passed without native compilation')
