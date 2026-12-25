"""Make deterministic index-only DLO1 tiers for a Studio Q7 bank. Standard library."""
import argparse
from collections import defaultdict
from hashlib import sha256
from pathlib import Path
import json

import struct as st
import subprocess

VERSION = "DLO1.2"
HERE = Path(__file__).parent


def fnv(data, h=2166136261):
    for b in data:
        h = (h ^ b) * 16777619 & 0xffffffff
    return h


def read_bank(data):
    offset = 0
    models = []
    geom_hash = 2166136261
    while offset < len(data):
        w0, w1 = st.unpack_from('<HH', data, offset)
        has_uv = False
        tw = th = 0
        if (w0, w1) == (0x5444, 0x314d):  # "DTM1"
            n, f, tw, th, tflags, resv = st.unpack_from('<HHHHHH', data, offset + 4)
            offset += 16
            has_uv = True
        else:
            n, f = w0, w1
            offset += 4
        if not 0 < n <= 4096 or not 0 < f <= 8192 or len(models) >= 96:
            raise ValueError('model capacity')
        v_raw = data[offset:offset+6*n]
        points = list(st.iter_unpack('<hhh', v_raw))
        offset += 6*n
        f_raw = data[offset:offset+8*f]
        faces = list(st.iter_unpack('<HHHH', f_raw))
        offset += 8*f
        if has_uv:
            offset += 12*f + 2*tw*th
        if len(points)!=n or len(faces)!=f or any(max(t[:3])>=n for t in faces):
            raise ValueError('bad mesh reference')
        if max(abs(v) for p in points for v in p)>512:
            raise ValueError('invalid position')
        geom_hash = fnv(st.pack('<HH', n, f), geom_hash)
        geom_hash = fnv(v_raw, geom_hash)
        geom_hash = fnv(f_raw, geom_hash)
        models.append((points, faces, has_uv))
    if not models:
        raise ValueError('empty bank')
    return models, geom_hash


def normal(p, face):
    a,b,c = (p[i] for i in face[:3])
    u,v,w = (b[k]-a[k] for k in range(3))
    x,y,z = (c[k]-a[k] for k in range(3))
    return v*z-w*y,w*x-u*z,u*y-v*x


def dot(a,b):
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]


def code(n):
    d=dot(n,n)
    return 13+sum((1 if x>0 else -1)*k for k,x in zip((1,3,9),n) if x*x*4>=d)


def simplify(mid, points, faces, weights):
    # Collapse only onto an existing endpoint. This preserves its normalized
    # bone pair, color provenance, UV-free material and the source bounds.
    incident = defaultdict(set)
    edges = defaultdict(list)
    norms = [normal(points,f) for f in faces]
    clean = {}
    seen = set()
    for i,(a,b,c,color) in enumerate(faces):
        key=tuple(sorted((a,b,c)))
        if key in seen or not any(norms[i]):
            continue
        seen.add(key)
        clean[i]=(a,b,c,color)
        for j,k in ((a,b),(b,c),(c,a)):
            incident[j].add(i)
            edges[tuple(sorted((j,k)))].append(i)
    locked=set()
    for axis in range(3):
        for op in (min,max):
            locked.add(op(range(len(points)),key=lambda i:points[i][axis]))
    if weights:
        locked.update(i for i,p in enumerate(points) if p[1]>=99 or weights[i][2]<224)
    if mid in (*range(13,19),45,48,49,50,51,52):
        locked.update(i for i,p in enumerate(points) if sum(c*c for c in p)<18**2)
    seams=sharp=0
    penalty=defaultdict(int)
    for (a,b),adj in edges.items():
        seam=len({faces[i][3] for i in adj})>1
        crease=len(adj)!=2
        if len(adj)==2:
            n,m=(norms[i] for i in adj)
            crease=dot(n,m)<=0 or dot(n,m)**2*4<dot(n,n)*dot(m,m)
        seams+=seam
        sharp+=crease
        for v in (a,b):
            penalty[v]+=int(seam)+2*int(crease)
    choices=[]
    for a,b in edges:
        for u,v in ((a,b),(b,a)):
            if u in locked or (weights and weights[u]!=weights[v]):
                continue
            delta=tuple(points[u][i]-points[v][i] for i in range(3))
            # Distance to the incident planes plus a feature loss penalty.
            error=sum(dot(delta,norms[j])**2*64//dot(norms[j],norms[j]) for j in incident[u])
            choices.append((error+dot(delta,delta)*(4+penalty[u]),u,v))
    candidates=[]
    for method in ('cluster','plane'):
        current=clean.copy()
        links={k:set(v) for k,v in incident.items()}
        todo=[.85,.7,.5,.35,.2]
        def collapse(u,v):
            if not links[u] or not links[v]:
                return
            updates={}
            for j in links[u]:
                f=current[j]
                tri=tuple(v if x==u else x for x in f[:3])
                if len(set(tri))<3:
                    updates[j]=None
                    continue
                n=normal(points,tri)
                if dot(n,norms[j])<=0:
                    return
                updates[j]=(*tri,f[3])
            for j,new in updates.items():
                old=current.pop(j)
                for x in old[:3]:
                    links[x].discard(j)
                if new:
                    current[j]=new
                    for x in new[:3]:
                        links[x].add(j)
        def trials():
            if method=='plane':
                yield from sorted(choices)
            else:
                for width in (6,10,15,21,30,44,64):
                    cell=[tuple((v+width//2)//width for v in p) for p in points]
                    for cost,u,v in choices:
                        if cell[u]==cell[v]:
                            yield cost,u,v
        for _,u,v in trials():
            collapse(u,v)
            if len(current)<=len(faces)*todo[0]:
                unique={}
                for j,f in sorted(current.items()):
                    unique.setdefault(tuple(sorted(f[:3])),f)
                if len(unique)>=4:
                    candidates.append((method,list(unique.values())))
                todo.pop(0)
                if not todo:
                    break
    return candidates,dict(locked=len(locked),color_edges=seams,sharp_edges=sharp)


def generate(data,probe,targets):
    models,geom_hash=read_bank(data)
    out=bytearray(st.pack('<4sIHH',b'DLO1',geom_hash,len(models),0))
    rows=[]
    count=0
    weights=[]
    for points,_,_ in models:
        flag=probe.stdout.read(1)
        if not flag:
            raise ValueError('rig does not match bank')
        weights.append(list(st.iter_unpack('BBB',probe.stdout.read(3*len(points)))) if flag==b'\1' else [])
    for mid,(points,faces,has_uv) in enumerate(models):
        w=weights[mid]
        row=dict(id=mid,vertices=len(points),faces=len(faces),skinned=bool(w),textured=bool(has_uv),
                 bounds=[[min(a),max(a)] for a in zip(*points)],trials=[],tiers=[])
        rows.append(row)
        if has_uv:
            row['fallback']='textured model'
            continue
        if len(faces)<32:
            row['fallback']='small model'
            continue
        candidates,meta=simplify(mid,points,faces,w)
        row.update(meta)
        options=[]
        for method,tri in candidates:
            packed=b''.join(st.pack('<HHHH',*f) for f in tri)
            probe.stdin.write(st.pack('<HH',mid,len(tri))+packed)
            probe.stdin.flush()
            limit=probe.stdout.read(1)[0]
            row['trials'].append([method,len(tri),limit])
            if limit:
                options.append((method,tri,limit,packed))
        previous=len(faces)
        for tier,target in enumerate(targets,1):
            valid=[x for x in options if len(x[1])<previous and x[2]>=(32 if tier==1 else 16)]
            if not valid:
                row['tiers'].append(dict(tier=tier,fallback='no smaller passing candidate'))
                continue
            def rank(item):
                error=abs(len(item[1])/len(faces)-target)
                return error+max(0,(48 if tier==1 else 24)-item[2])*0.007
            method,tri,limit,packed=min(valid,key=rank)
            previous=len(tri)
            out.extend(st.pack('<BBBBHH',mid,tier,limit,0,len(points),len(tri)))
            out.extend(packed)
            out.extend(code(normal(points,t)) for t in tri)
            count+=1
            row['tiers'].append(dict(tier=tier,method=method,faces=len(tri),max_pixels=limit))
    st.pack_into('<H',out,10,count)
    out.extend(st.pack('<I',fnv(out)))
    return out,rows


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('bank',type=Path)
    ap.add_argument('output',type=Path)
    ap.add_argument('--rig',default='-')
    ap.add_argument('--probe',required=True)
    ap.add_argument('--force',action='store_true')
    args=ap.parse_args()
    data=args.bank.read_bytes()
    rig=b'' if args.rig=='-' else Path(args.rig).read_bytes()
    targets=(.5,.2)
    key=sha256(data+rig+repr((VERSION,targets)).encode())
    key.update(Path(__file__).read_bytes())
    key.update(Path(args.probe).read_bytes())
    path=args.output
    report=path.with_suffix('.json')
    if not args.force and path.exists() and report.exists():
        old=json.loads(report.read_text())
        if old['key']==key.hexdigest() and old['sha256']==sha256(path.read_bytes()).hexdigest():
            print('LOD cache hit',path)
            return
    with subprocess.Popen([args.probe,args.bank,args.rig],stdin=subprocess.PIPE,stdout=subprocess.PIPE) as proc:
        try:
            result,rows=generate(data,proc,targets)
        finally:
            proc.stdin.close()
        if proc.wait():
            raise ValueError('pose probe failed')
    tmp=path.with_suffix('.tmp')
    tmp.write_bytes(result)
    tmp.replace(path)
    report.write_text(json.dumps(dict(version=VERSION,key=key.hexdigest(),targets=targets,
                      sha256=sha256(result).hexdigest(),models=rows),indent=2)+'\n')
    print('DLO1 models',len(rows),'variants',st.unpack_from('<H',result,10)[0],'bytes',len(result))


if __name__=='__main__':
    main()
