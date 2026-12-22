"""Run after tests/scenery.sh. Produce lossless diagnostic images and absolute RGB deltas."""
from pathlib import Path
import struct, zlib, statistics, sys
d=Path('build/scenery')
def rgb(mode,f):
    data=(d/f'scene-{mode}-{f}.bin').read_bytes()
    return bytes(v for c, in struct.iter_unpack('<H',data) for v in ((c>>11)*8,(c>>5&63)*4,(c&31)*8))
def chunk(tag,body):
    return struct.pack('>I',len(body))+tag+body+struct.pack('>I',zlib.crc32(tag+body))
def export(name,pixels):
    body=b''.join(b'\0'+pixels[i:i+960] for i in range(0,len(pixels),960))
    (d/name).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',320,240,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(body,9))+chunk(b'IEND',b''))
for f in (0,60,119):
    cpu,gl,vbo=[rgb(i,f) for i in range(3)]
    assert gl==vbo
    for label,pix in [('array',gl),('vbo',vbo),('cpu',cpu),('error',bytes(abs(x-y) for x,y in zip(cpu,gl)))]:
        export(f'{label}-{f}.png',pix)
if len(sys.argv)>1:
    rows=[dict(term.split('=') for term in l.split()) for l in Path(sys.argv[1]).read_text().splitlines() if l.startswith('run=')]
    for mode in '012':
        runs=[row for row in rows if row['mode']==mode]
        assert len(runs)==5
        avg=statistics.mean(int(r['us']) for r in runs)/120000
        print(mode,round(avg,3),round(1000/avg,2),*[statistics.median(int(r[k]) for r in runs) for k in ['p95','p99']],max(int(r['rssKiB']) for r in runs))
