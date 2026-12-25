#!/usr/bin/env python3
"""Build data only. Studio supplies both native players and the LOD probe."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

STUDIO = Path(__file__).resolve().parents[1]
ISO = STUDIO/'runtime/iso'
TOOLS = STUDIO/'build/players'
COMPILER = STUDIO/'vendor/dumlet/out/dumletc'
HERE = Path.cwd()
BUILD = HERE/'build'

def token(value):
    if not re.fullmatch(r'[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,46}', value) or '..' in value:
        raise ValueError('invalid file identifier '+value)
    return value

def source(value):
    path = (HERE/value).resolve()
    if not path.is_relative_to(HERE) or not path.is_file():
        raise ValueError('missing project resource '+value)
    return path

def update(dest, data, executable=False):
    dest.parent.mkdir(parents=True,exist_ok=True)
    if not dest.is_file() or dest.read_bytes()!=data:
        tmp = dest.with_suffix(dest.suffix+'.next')
        tmp.write_bytes(data)
        if executable: tmp.chmod(0o755)
        tmp.replace(dest)
    elif executable: dest.chmod(0o755)

def addons():
    for path in (ISO/'editor').glob('*'):
        if path.is_file(): update(HERE/'addons/studio_iso'/path.name,path.read_bytes())
    for name in ['dumlet.gdextension','libdumlet.so']:
        update(HERE/'addons/dumlet'/name,(STUDIO/'godot/addons/dumlet'/name).read_bytes())
    extensions = HERE/'.godot/extension_list.cfg'
    line = b'res://addons/dumlet/dumlet.gdextension'
    current=extensions.read_bytes() if extensions.exists() else b''
    if line not in current.splitlines(): update(extensions,current+line+b'\n')

def godot(script,*args):
    cmd = 'source scripts/godot-env.sh; exec "$bin" --headless --path "$1" --script "$2" -- "${@:3}"'
    subprocess.run(['bash','-ec',cmd,'export',HERE,ISO/script,*map(str,args)],cwd=STUDIO,check=True,timeout=120)

def asset_index(m, backdrop=b"", panels=b"", extra_backdrops=b""):
    def optional(path,default):
        return Path(path).read_bytes() if Path(path).exists() else default
    labels = json.loads(optional('assets/localization.json',b'{}'))
    bitmap = source('assets/glyphs.bin').read_bytes()
    extended = optional('assets/font12.bin',b'')
    score = bytes(json.loads(optional('assets/score.json',b'[]'))) or bytes(104)
    if len(bitmap)!=1045 or len(extended)%26 or len(score)!=104:
        raise ValueError('invalid font or score')
    title=m['title'].encode()
    if len(title)>=64 or b'\0' in title: raise ValueError('invalid title')
    names=[token(m[k]).encode() for k in ('bank','save','prefs')]
    if names[1]==names[2] or not names[1].endswith(b'.sav') or not names[2].endswith(b'.cfg'):
        raise ValueError('expected separate .sav and .cfg paths')
    flags=bool(m.get('layout'))+2*bool(m.get('rig') or m.get('rig_prebuilt'))+4*bool(backdrop)+8*bool(m.get("scenery"))
    flags |= len(m.get('music',[])) << 4
    if m.get('caanoo_gles') is True: flags |= 0x100
    if panels: flags |= 0x200
    if extra_backdrops: flags |= 0x800
    header=struct.pack('<4s6H64s48s48s48s',b'DST1',m['models'],m['required'],m['start'],flags,
                       len(extended)//26,len(labels),title,*names)
    out=bytearray(header+bitmap+extended+score)
    for k,v in sorted(labels.items()):
        key,text=k.encode(),v.encode()
        if b'\0' in key+text: raise ValueError('invalid translation')
        out.extend(bytes([len(key),len(text)])+key+text)
    out.extend(backdrop)
    if panels:
        out.append(len(panels)//(320*107*2))
        out.extend(panels)
    if extra_backdrops:
        out.append(len(extra_backdrops)//(320*240*2))
        out.extend(extra_backdrops)
    return out

def bake_viewports(root, pc, files):
    # Opt-in only. Never place editor resources or preview saves on the SD card.
    dest=BUILD/'viewports'
    dest.mkdir(exist_ok=True)
    digest=hashlib.sha256(pc.read_bytes())
    for name in files:
        digest.update((root/name).read_bytes())
    key=digest.digest()
    levels=(root/'levels.bin').read_bytes()
    if levels[:4]!=b'DLV3': raise ValueError('unsupported editor level format')
    offset=8
    scenes=[]
    for _ in range(struct.unpack_from('<H',levels,4)[0]):
        scene,count=struct.unpack_from('<HH',levels,offset)
        scenes.append(scene)
        offset+=46+88+92*count
    stamp=dest/'digest'
    if stamp.exists() and stamp.read_bytes()==key and all((dest/f'{i}.bin').is_file() for i in scenes):
        return
    env={k:v for k,v in os.environ.items() if not k.startswith(('STUDIO_', 'DUMLET_CAPTURE'))}
    capture=root/'viewport.bin'
    for scene in scenes:
        capture.unlink(missing_ok=True)
        result=subprocess.run([pc,'--editor-stage',str(scene)],cwd=root,env=env,timeout=10,
                              stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
        if result.returncode or not capture.exists():
            raise ValueError(f'Cannot preview stage {scene}: '+result.stderr.decode(errors='replace')[-300:])
        capture.rename(root/f'view-{scene}.bin')
    stamp.unlink(missing_ok=True)
    for scene in scenes:
        update(dest/f'{scene}.bin',(root/f'view-{scene}.bin').read_bytes())
    for old in dest.glob('*.bin'):
        if old.stem.isdecimal() and int(old.stem) not in scenes: old.unlink()
    update(stamp,key)
    print('DVP1 editor stages',len(scenes))

def release_zip(dest, entries):
    # Fixed timestamps make an unchanged release reproducible.
    with tempfile.TemporaryDirectory(dir=BUILD) as tmp:
        path=Path(tmp)/dest.name
        with ZipFile(path,'w') as z:
            for filename,data in entries.items():
                info=ZipInfo(filename)
                info.external_attr=(0o100755 if filename.endswith('.gpe') else 0o100644)<<16
                z.writestr(info,data,compress_type=ZIP_DEFLATED)
        with ZipFile(path) as z:
            if z.testzip(): raise ValueError('archive check failed')
        data=path.read_bytes()
        update(dest,data)
        update(Path(str(dest)+'.sha256'),(hashlib.sha256(data).hexdigest()+'  '+dest.name+'\n').encode())
        print(dest,len(data),'bytes')

def menu_archives(dest,name,menu,files):
    if dest.name=='link.zip': raise ValueError('link.zip is reserved for Dumlet Link')
    prefix='GAME/'+name+'/'
    sd={prefix+f:data for f,data in files.items()}
    ini=source(menu+'/'+name+'.ini').read_text().replace('\n','\r\n')
    sd['GAME/'+name+'.ini']=ini.encode()
    for f in ('Play.gpe','icon.png','title.png'):
        sd[prefix+f]=source(menu+'/'+f).read_bytes()
    for f,w,h in [('icon.png',26,26),('title.png',305,57)]:
        png=sd[prefix+f]
        if png[:8]!=b'\x89PNG\r\n\x1a\n' or png[16:24]!=struct.pack('>II',w,h):
            raise ValueError(f'Expected {w}x{h} PNG for {f}')
    sdk=STUDIO/'build/sdk/GPH_SDK/tools/gcc-4.2.4-glibc-2.7-eabi/arm-gph-linux-gnueabi/sys-root'
    for lib in ('libglport.so.0','libopengles_lite.so'):
        sd[prefix+'lib/'+lib]=(Path(os.getenv('SYSROOT') or sdk)/'usr/lib'/lib).read_bytes()
    link={'app.gpe':files[name+'.gpe']}
    link.update((f,data) for f,data in files.items() if f!=name+'.gpe')
    release_zip(dest.with_name('link.zip'),link)
    release_zip(dest,sd)

def build(package):
    m=json.loads(source('project.json').read_text())
    if m['version']!=1: raise ValueError('expected project version 1')
    name=token(m['id'])
    bank=source('assets/'+token(m['bank']))
    music=m.get('music',[])
    if not isinstance(music,list) or len(music)>8:
        raise ValueError('expected up to 8 Ogg Vorbis tracks')
    tracks=[f'assets/track{i}.ogg' for i in range(len(music))]
    if 'assets/'+bank.name in tracks:
        raise ValueError('bank name conflicts with music')
    if name in {'assets','game.vm','levels.bin','nodes.bin','scenery.bin','rig.bin','layout.bin','lod.bin','package.zip'} or bank.name=='glyphs.bin':
        raise ValueError('project name or bank collides with a runtime resource')
    if not (1<=m['models']<=96 and 1<=m['start']<=32767 and 0<=m['required']<=256):
        raise ValueError('invalid catalog bounds')
    for notice in m.get('licenses',[]):
        if not token(notice).lower().endswith('.txt') or notice==name:
            raise ValueError('expected license text file')
    entry=source(m['entry'])
    scripts=[source(str(f)) for f in sorted(Path('scripts').glob('*.dum')) if f.resolve()!=entry]+[entry]
    addons()
    BUILD.mkdir(exist_ok=True)
    update(BUILD/'.gdignore',b'')
    if any(not (HERE/f'models/m{i}.res').exists() or (HERE/f'models/m{i}.res').stat().st_mtime_ns<bank.stat().st_mtime_ns
           for i in range(m['models'])):
        godot('scene.gd','meshes','res://assets/'+bank.name)
    with tempfile.TemporaryDirectory(dir=BUILD,prefix='export-') as tmp:
        root=Path(tmp)
        def res(p): return 'res://'+str(p.relative_to(HERE))
        def export(script,*args): godot(script,*args)
        (root/'assets').mkdir()
        shutil.copyfile(bank,root/'assets'/bank.name)
        for path,dest in zip(music,tracks):
            shutil.copyfile(source(path),root/dest)
        backdrop=b""
        if m.get('backdrop'):
            pixels=root/'backdrop.rgb565'
            export('scene.gd','backdrop',res(source(m['backdrop'])),res(pixels))
            backdrop=pixels.read_bytes()
            if len(backdrop)!=320*240*2: raise ValueError('invalid backdrop')
        sheets=m.get('panel_sheets',[])
        if not isinstance(sheets,list) or len(sheets)>4:
            raise ValueError('expected up to four panel sheets')
        panels=bytearray()
        for sheet in sheets:
            pixels=root/'panels.rgb565'
            export('scene.gd','panels',res(source(sheet)),res(pixels))
            data=pixels.read_bytes()
            if len(data)!=4*320*107*2: raise ValueError('invalid panel sheet')
            panels.extend(data)
        extra_list=m.get('extra_backdrops',[])
        if not isinstance(extra_list,list) or len(extra_list)>4:
            raise ValueError('expected up to four extra backdrops')
        extra_backdrops=bytearray()
        for bpath in extra_list:
            pixels=root/'extra_bg.rgb565'
            export('scene.gd','backdrop',res(source(bpath)),res(pixels))
            data=pixels.read_bytes()
            if len(data)!=320*240*2: raise ValueError('invalid extra backdrop')
            extra_backdrops.extend(data)
        (root/'assets/glyphs.bin').write_bytes(asset_index(m,backdrop,panels,extra_backdrops))
        for n in m.get('licenses',[]): shutil.copyfile(source(token(n)),root/n)
        # The temporary directory is the entire candidate SD payload.
        arc = ['-r','-I',STUDIO/'vendor/dumlet/stdlib/core'] if m.get('arc') is True else []
        subprocess.run([COMPILER,*arc,'--verify-ir','--opt=2','--regalloc=linear','-o',root/'game.vm',
                        ISO/'studio/studio.dum',*scripts],check=True,timeout=90)
        if m.get('scenery'):
            export('scenery.gd',res(source(m['scenery'])),res(root/'scenery.bin'))
        if m.get('layout'):
            export('scene.gd','export',res(source(m['layout'])),res(root/'layout.bin'))
        has_rig=bool(m.get('rig') or m.get('rig_prebuilt'))
        if m.get('rig_prebuilt'):
            shutil.copyfile(source(m['rig_prebuilt']),root/'rig.bin')
        elif m.get('rig'):
            export('rig_export.gd',res(source(m['rig'])),res(bank),res(root/'rig.bin'))
        export('level_export.gd','res://levels',res(root/'levels.bin'),m['required'],m['models'])
        extra_meta=[]
        if m.get('stage_meta') is True:
            export('meta_export.gd','res://levels',res(root/'stage_meta.bin'))
            extra_meta=['stage_meta.bin']
        subprocess.run([sys.executable,ISO/'nodes.py',COMPILER,root/'levels.bin',root/'nodes.bin'],check=True)
        cache=BUILD/'cache'
        cache.mkdir(exist_ok=True)
        subprocess.run([sys.executable,ISO/'lod.py',bank,cache/'lod.bin','--probe',TOOLS/'lod-probe',
                         *(['--rig',root/'rig.bin'] if has_rig else [])],check=True)
        shutil.copyfile(cache/'lod.bin',root/'lod.bin')
        pc=root/name
        shutil.copy(TOOLS/'studio',pc)
        subprocess.run([pc,'--validate'],check=True,timeout=20)
        files=['game.vm','levels.bin','nodes.bin','lod.bin','assets/'+bank.name,'assets/glyphs.bin',*tracks,
               *extra_meta,*[f+'.bin' for f in ('layout','scenery') if m.get(f)],*(['rig.bin'] if has_rig else []),*m.get('licenses',[])]
        if m.get("editor_preview") is True:
            bake_viewports(root,pc,files)
        if package:
            shutil.copy(TOOLS/'studio.gpe',root/(name+'.gpe'))
            files.append(name+'.gpe')
            (HERE/'dist').mkdir(exist_ok=True)
            dest=HERE/'dist'/(token(m.get('archive',name))+'.zip')
            entries={f:(root/f).read_bytes() for f in files}
            if m.get('caanoo_menu'):
                menu_archives(dest,name,token(m['caanoo_menu']),entries)
            else:
                release_zip(dest,{'game/'+name+'/'+f:data for f,data in entries.items()})
        for f in files+[name]:
            update(BUILD/f,(root/f).read_bytes(),f in (name,name+'.gpe'))
        for f in ['layout.bin','rig.bin','scenery.bin',*[f'assets/track{i}.ogg' for i in range(8)]]:
            if f not in files:(BUILD/f).unlink(missing_ok=True)
        print('Studio ready',name,'VM', (BUILD/'game.vm').stat().st_size)

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('action',choices=['pc','package','addons','new'])
    parser.add_argument('project',nargs='?')
    args=parser.parse_args()
    if args.action=='new':
        if not args.project: parser.error('provide a new project directory')
        dest=Path(args.project).expanduser().resolve()
        if dest.exists(): parser.error('project directory already exists')
        shutil.copytree(ISO/'starter',dest)
        subprocess.run([sys.executable,Path(__file__).resolve(),'pc'],cwd=dest,check=True)
        print('Open',dest/'project.godot')
        sys.exit(0)
    if args.project: parser.error('run from the project directory')
    if args.action=='addons': addons()
    else: build(args.action=='package')
