"""Drive real Dumlet bytecode via the same protocol used by Godot."""
from subprocess import PIPE, Popen

with Popen(["build/cloud/offline-starcatch/player", "--pipe"],
           stdin=PIPE, stdout=PIPE, text=True) as dvm:
    def next_frame(key=None):
        if key is not None:
            print(key, file=dvm.stdin, flush=True)
        xy = list(map(int, dvm.stdout.readline().split()))
        assert len(xy) == 58
        return dict(enumerate(zip(xy[::2], xy[1::2]), 3))

    def points(pose):
        return sum(pose[group][1] == 0 for group in range(5, 10))

    pose = next_frame()
    assert points(pose) == 0
    for _ in range(73):
        pose = next_frame(1)
    assert pose[3][0] == -135 and points(pose) == 0, "miss or left bound"
    for _ in range(56):
        pose = next_frame(2)
    assert pose[3][0] == 135, "right bound"
    for _ in range(650):
        diff = pose[4][0] - pose[3][0]
        pose = next_frame(2 if diff > 2 else 1 if diff < -2 else 0)
        if pose[11][1] == 0:
            break
    assert points(pose) == 5 and pose[11][1] == 0, "five catches"
    for _ in range(60):
        pose = next_frame(0)
    assert points(pose) == 0 and pose[11][1] < 0, "round reset"
    print(-1, file=dvm.stdin, flush=True)
    assert dvm.wait(timeout=2) == 0
    print("Starcatch: miss, left/right limits, five catches, round reset and exit OK")
