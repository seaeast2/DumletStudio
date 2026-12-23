"""Build an isolated Wick Tide Link diagnostic from the external game's release ZIP."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
ISO = ROOT / 'runtime/iso'


def replace_once(source, old, new):
    if source.count(old) != 1:
        raise ValueError(f'Unsupported Wick Tide script revision near {old!r}')
    return source.replace(old, new)


def compile_vm(project, tmp, mode):
    scripts = sorted((project / 'scripts').glob('*.dum')) + [project / 'tide.dum']
    for src in scripts:
        code = src.read_text()
        if mode == 'proof' and src.name == 'profile.dum':
            start = code.index('    for (int variant=', code.index('void compareLayers()'))
            code = code[:start] + """    sampleFrame(0,6);
    for (int i=0; i<9; i++) {
        testLabel=i%2;
        comparePose(11,6);
        for (int j=0; j<12; j++) sampleFrame(16,250);
    }
""" + code[code.index('\n}', start):]
        if mode == 'proof' and src.name == 'battlefield.dum':
            code = replace_once(code, '    if (testLabel>=0) { box(71,192,178,14,ink); center(193,1,teal,labels[testLabel]); }',
                                '''    box(0,0,320,28,ink);
    if (testLabel==0) center(3,2,teal,"GLES 1.1   MESH ON");
    else center(3,2,gold,"GLES 1.1   MESH OFF");''')
        if mode == 'extended' and src.name == 'profile.dum':
            code = replace_once(code, 'i<12; i++)', 'i<24; i++)')
            code = replace_once(code, 'comparePose(i,variant);', 'comparePose(i%12,variant);')
        if mode == 'smoke' and src.name == 'tide.dum':
            # Use the normal input/display loop and menu re-exec, with synthetic keys.
            code = replace_once(code, '        keys = frame();', '''        keys = frame();
        if (keys<0 || projectSetting(2)!=0) return 1;
        keys=0;
        if (elapsed==12 || elapsed==22 || elapsed==32) keys=16;
        if (elapsed>32) keys=18;
        if (elapsed==64) {
            if (screen!=2 || tick==0) return 1;
            if (projectSetting(1)==0 && requestRenderer(1)==0) return 1;
            return 0;
        }''')
        (tmp / src.name).write_text(code)
    dest = tmp / 'game.vm'
    subprocess.run([ROOT / 'vendor/dumlet/out/dumletc', '--verify-ir', '--opt=2',
                    '--regalloc=linear', '-o', dest, ISO / 'studio/studio.dum',
                    *(tmp / src.name for src in scripts)], check=True)
    return dest.read_bytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('project', type=Path)
    parser.add_argument('mode', choices=['metrics', 'extended', 'proof', 'smoke'])
    parser.add_argument('--player', type=Path, help='override GPE for baseline comparisons')
    args = parser.parse_args()
    name = {'proof': 'studio-proof', 'smoke': 'studio'}.get(args.mode, 'studio-metrics')
    player = args.player or ISO / 'studio/build' / (name + '.gpe')
    out = ROOT / 'build/render-qa' / (args.mode + '.zip')
    out.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(args.project / 'dist/wick-tide.zip') as src:
        prefix='GAME/wick/' if 'GAME/wick.ini' in src.namelist() else 'game/wick/'
        data = {f[len(prefix):]: src.read(f) for f in src.namelist()
                if f.startswith(prefix) and not f.startswith(prefix+'lib/')
                and not f.endswith(('/', '.gpe', '.sav', '.bak', '.png'))}
    with TemporaryDirectory() as directory:
        tmp = Path(directory)
        if args.mode != 'metrics':
            if compile_vm(args.project, tmp, 'metrics') != data['game.vm']:
                raise ValueError('Project scripts and packaged VM differ')
            data['game.vm'] = compile_vm(args.project, tmp, args.mode)
    with ZipFile(out, 'w', ZIP_DEFLATED) as dst:
        dst.write(player, 'app.gpe')
        for path, payload in data.items():
            dst.writestr(path, payload)
    print(out)


if __name__ == '__main__':
    main()
