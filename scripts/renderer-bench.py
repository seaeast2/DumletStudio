"""Validate Studio --compare logs and report paired medians."""
import argparse
from pathlib import Path
import re
from statistics import median

MODES = ('stream', 'resident', 'low', 'cpu', 'still', 'flat', 'merged')


def read_run(path, device, samples):
    log = path.read_text()
    rows = [[] for _ in MODES]
    identity = 'VR3520F' if device else 'OpenGL ES'
    if identity not in log or (device and 'App exit 0' not in log):
        raise ValueError(f'{path}: driver or exit missing')
    for line in log.splitlines():
        if not line.startswith('render mode='):
            continue
        fields = dict(item.split('=') for item in line.split()[1:])
        active = fields.pop('active')
        row = {key: int(value) for key, value in fields.items()}
        mode = row['mode']
        cpu = mode == 3
        if (not 0 <= mode < len(rows) or row['frame'] != len(rows[mode])
                or active != ('cpu' if cpu else 'es')
                or row['swaps'] != int(device and not cpu)
                or row['reads'] != int(not device and not cpu)
                or (row['gl_mesh_calls'] == 0) != cpu or row['draw_us'] <= 0):
            raise ValueError(f'{path}: {line}')
        rows[mode].append(row)
    full = re.search(r'full ticks=120 p95=(\d+) p99=(\d+) over50=(\d+) peakKiB=(\d+)', log)
    total = re.search(rf'ticks=0 frames={134+7*samples} peakKiB=(\d+)', log)
    if not full or not total or any(len(group) != samples for group in rows):
        raise ValueError(f'{path}: incomplete run')
    return rows, (*map(int, full.groups()[:3]), max(int(full[4]), int(total[1])))


def report(directory, device, samples):
    def read(name):
        return read_run(directory / (name + '.log'), device, samples)
    baseline = [read(f'before-b{i}') for i in range(10)]
    before = [read(f'before-p{i}') for i in range(1, 6)]
    after = [read(f'after-p{i}') for i in range(1, 6)]
    for runs in [baseline, before, after]:
        for rows, _ in runs:
            for group, reference in zip(rows, baseline[0][0]):
                for row, ref in zip(group, reference):
                    for key in ('meshes', 'gl_mesh_calls', 'upload', 'cache'):
                        if row[key] != ref[key]:
                            raise ValueError(f"{row['mode']}/{row['frame']}: {key} mismatch")
    print('mode before_us after_us noise% change% verdict output_us calls upload_B cache_B')
    for index, mode in enumerate(MODES):
        def values(runs, key='draw_us'):
            return [median(row[key] for row in rows[index]) for rows, _ in runs]
        base = values(baseline)
        noise = median(abs(y/x-1)*100 for x,y in zip(base[::2], base[1::2]))
        old, new = values(before), values(after)
        change = median((y/x-1)*100 for x,y in zip(old, new))
        limit = 1 if mode == 'cpu' else 2
        verdict = 'hold' if noise > limit else 'pass' if change <= limit else 'regression'
        print(mode, median(old), median(new), f'{noise:.2f}', f'{change:+.2f}', verdict,
              *(median(values(after,k)) for k in ('output_us','gl_mesh_calls','upload','cache')))
    for label,runs in [('before',before),('after',after)]:
        p95,p99,over,peak = zip(*(tick for _,tick in runs))
        print(label, 'p95', median(p95), 'p99', median(p99), 'over50', sum(over), '/600 peakKiB', max(peak))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('--caanoo', action='store_true')
    parser.add_argument('--samples', type=int, default=12)
    args = parser.parse_args()
    report(args.directory, args.caanoo, args.samples)
