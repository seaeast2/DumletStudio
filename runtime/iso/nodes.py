"""Compile annotated classes and pack a little-endian native level sidecar."""
import hashlib
import json
import re
import struct
import subprocess
import sys
from pathlib import Path

def digest(file):
    return hashlib.sha256(Path(file).read_bytes()).hexdigest()

def compile_actor(row, compiler, folder):
    source = Path(row["source"].removeprefix("res://"))
    klass = row["class"]
    if not all(re.fullmatch(r'[A-Za-z_]\w*', x) for x in [klass, *row["fields"]]):
        raise ValueError("invalid class or field identifier")
    # Referencing each field and callback here makes dumletc type-check the ABI.
    init = ''.join(f'    actor.{name} = actor_read({i},0,0);\n' for i,name in enumerate(row["fields"]))
    glue = f'''int actor_io(int op,int a,int b);
int actor_read(int slot,int a,int b);
int actor_wait(int a,int b,int c);
int main() {{
    {klass} actor = new {klass}();
{init}    actor.ready();
    int event = actor_wait(0,0,0);
    while (event >= 0) {{
        if (event == 0) actor.fixed();
        else actor.contact(event);
        event = actor_wait(0,0,0);
    }}
    actor.exit_tree();
    delete actor;
    return 0;
}}
'''
    base=folder/hashlib.sha256(str(source).encode()).hexdigest()[:16]
    stub,code,deps,cache=[base.with_suffix(s) for s in ('.dum','.vm','.deps','.json')]
    if not stub.exists() or stub.read_text()!=glue:
        stub.write_text(glue)
    if cache.exists():
        files=json.loads(cache.read_text())
        if str(compiler) in files and str(Path(__file__)) in files and all(Path(f).is_file() and digest(f)==sha for f,sha in files.items()):
            print("DNC1 cached",source)
            return code.read_bytes()
    print("DNC1 compile",source)
    cache.unlink(missing_ok=True)
    subprocess.run([compiler,'-I',source.parent,'--verify-ir','-d','--depfile',deps,
                    '-o',code,source,stub],check=True,timeout=30)
    meta=json.loads(base.with_suffix('.obj.json').read_text())
    fields=meta["type_infos"].get(klass,{})
    if fields.get(".type")!="class" or any(fields.get(name)!="int" for name in row["fields"]):
        raise ValueError(f"{source}:1 expected int fields on class {klass}")
    methods=meta["debug_infos"].get(source.name,{})
    for callback in ("ready.v","fixed.v","contact.vi","exit_tree.v"):
        if klass+"."+callback not in methods:
            raise ValueError(f"{source}:1 missing method {klass}.{callback}")
    inputs=[Path(f.decode()) for f in deps.read_bytes().split(b'\0') if f]
    files={str(f):digest(f) for f in [*inputs,compiler,code,stub,source,Path(__file__)]}
    cache.write_text(json.dumps(files))
    return code.read_bytes()

def pack(compiler,levels,target):
    folder=target.parent/'actors'
    folder.mkdir(exist_ok=True)
    rows=json.loads(Path(str(levels)+'.json').read_text())
    programs={}
    table=bytearray()
    for row in rows:
        source=row["source"]
        try:
            if source not in programs:
                code=compile_actor(row,compiler,folder)
                programs[source]=(len(programs),code)
            path=row["path"].encode()
            if len(path)>=128: raise ValueError('node path too long')
            values=row["values"]
            table.extend(struct.pack('<8H16i128s',row['scene'],row['id'],row['index'],
                programs[source][0],len(values),row['refs'],7,0,*values,*([0]*(16-len(values))),path))
        except Exception as e:
            raise SystemExit(f"{row['path']} ({source}) {e}")
    for source,(_,code) in programs.items():
        if len(source.encode())>=128 or not 0<len(code)<=524288: raise ValueError(source)
        table.extend(struct.pack('<128sI',source.encode(),len(code)))
        table.extend(code)
    if len(programs)>64 or len(rows)>2048: raise ValueError('scene class capacity')
    blob=struct.pack('<4s4sHH',b'DNC1',levels.read_bytes()[-4:],len(rows),len(programs))+table
    checksum=2166136261
    for b in blob: checksum=((checksum^b)*16777619)&0xffffffff
    tmp=target.with_suffix('.tmp')
    tmp.write_bytes(blob+struct.pack('<I',checksum))
    tmp.replace(target)
    print('DNC1',len(programs),'programs',len(rows),'actors',target.stat().st_size,'bytes')

if __name__=='__main__':
    pack(*map(Path,sys.argv[1:]))
