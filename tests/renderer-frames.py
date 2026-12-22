"""Compare two PC Studio --compare output directories, including HUD bands."""
import argparse
from pathlib import Path

HEADER = b'P6\n320 240\n255\n'


def read(directory, index):
    data = (directory / f'compare-{index}.ppm').read_bytes()
    if not data.startswith(HEADER) or len(data) != len(HEADER)+320*240*3:
        raise ValueError(f'Invalid capture {directory}/{index}')
    return data[len(HEADER):]


def compare(a, b, dest):
    diff = bytes(abs(x-y) for x,y in zip(a,b))
    dest.write_bytes(HEADER+diff)
    maxima = [max(diff[i:i+3]) for i in range(0,len(diff),3)]
    changed = sum(value>0 for value in maxima)
    hud = sum(value>0 for value in maxima[:320*20]+maxima[320*219:])
    small = sum(0<value<=9 for value in maxima)
    print(dest.name, 'changed', changed, 'HUD bands', hud, 'within 9', small)
    return changed


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('before', type=Path)
parser.add_argument('after', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=True)
frames = [read(args.after,i) for i in range(7)]
changed = sum(compare(read(args.before,i), frame, args.output/f'mode-{i}.ppm')
              for i,frame in enumerate(frames))
for i in (0,3,5,6):
    compare(frames[i],frames[1],args.output/f'{i}-vs-resident.ppm')
if changed:
    raise SystemExit('Renderer changed reference pixels')
