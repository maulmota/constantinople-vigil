"""Compare fixed-rate game captures, including the actual rendered hand and foot sockets."""
from collections import defaultdict
from math import dist, isfinite
from pathlib import Path
from statistics import median
import sys

ROOT = Path(__file__).resolve().parents[2]


def capture(label):
    prefix = 'VIGIL_MOTION '
    path = Path(label)
    if not path.is_file():
        path = ROOT / 'Saved' / 'NativeQA' / 'Saved' / 'Proof' / label / 'Play.txt'
    text = path.read_text(encoding='utf-8-sig')
    assert 'VIGIL_PROOF_COMPLETE ' in text, f'{label} incomplete'
    frames = defaultdict(list)
    authority = {}
    for line in text.splitlines():
        if not line.startswith(prefix):
            continue
        cols = line[len(prefix):].split()
        assert len(cols) == 23, line
        f, tick, portion = int(cols[0]), int(cols[1]), float(cols[2])
        assert all(isfinite(float(x)) for i, x in enumerate(cols) if i != 12)
        assert 0 <= portion < 1 and int(cols[13]) & 3 == 3, (label, cols)
        pts = tuple(map(float, cols[14:]))
        current = (cols[3], cols[4], cols[5], cols[11], cols[12])
        if tick in authority:
            assert authority[tick][:5] == current, f'{label}: state changed on repeated tick {tick}'
            assert not int(cols[9]), f'{label}: event replayed at {tick}'
        else:
            authority[tick] = current + (int(cols[9]),)
        frames[tick].append((f, portion, tuple(map(float, cols[6:9])), pts, int(cols[13])))
    assert set(range(180, 421)) <= set(frames), f'{label} skips test ticks'
    return frames, {t: authority[t] for t in range(180, 421)}


def report(label, frames):
    count, predicted, hand, foot, tip, tips = 0, 0, 0, 0, 0, 0
    distances, portions = [], []
    for tick in range(180, 421):
        poses = frames[tick]
        for a, b in zip(poses, poses[1:]):
            assert b[0] == a[0] + 1 and b[1] >= a[1]
            count += 1
            portions.append(b[1])
            predicted += dist(a[2], b[2]) > .00002
            delta = dist(a[3][:3], b[3][:3])
            hand += delta >= .008
            distances.append(delta)
            foot += dist(a[3][3:6], b[3][3:6]) >= .008
            if a[4] & b[4] & 4:
                tips += 1
                tip += dist(a[3][6:], b[3][6:]) >= .008
    print(f'{label}: {count} additional displayed poses. Root moved {predicted}, '
          f'hand {hand}, foot {foot}, tip {tip}/{tips}. '
          f'Median hand travel {median(distances or [0]):.3f} cm.')
    return count, predicted, hand, foot, max(portions or [0])


def main(labels):
    if len(labels) < 2:
        raise SystemExit('Give a baseline label and at least one repeated run')
    first = None
    for label in labels:
        frames, state = capture(label)
        if first is None:
            first = state
        diff = [tick for tick, row in state.items() if row != first[tick]]
        assert not diff, f'{label}: authority or event count differs at {diff[:8]}'
        extra, root, hand, foot, frac = report(label, frames)
        if extra and frac > .01:
            assert root and hand > extra / 3 and foot > extra / 5, 'no live subframe motion'
        if extra and frac == 0:
            assert root == 0, 'whole-pose control advanced the root'
    print(f'PASS {len(labels)} runs, 241 common ticks. Same authority and event counts.')


if __name__ == '__main__':
    main(sys.argv[1:])
