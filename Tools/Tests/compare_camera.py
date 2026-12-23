"""Measure framing changes at matching simulation ticks in two native lock-on replays."""
from pathlib import Path
import argparse
import math
import re
import statistics
import struct


def frames(root):
    sample = None
    capture = None
    result = {}
    for row in (root / "Play.txt").read_text(encoding="utf-8-sig").splitlines():
        if row.startswith("t="):
            sample = dict(re.findall(r"(\w+)=(\S+)", row))
            capture = None
        elif "  camera " in row:
            stem = row.split()[0]
            values = re.findall(r"(?:[XYZPR]=|HFOV )(-?[\d.]+)", row)
            if len(values) != 7 or sample is None:
                raise ValueError(f"bad camera row {row}")
            image = root / (stem + ".png")
            with image.open("rb") as stream:
                header = stream.read(24)
            if header[:8] != b"\x89PNG\r\n\x1a\n":
                raise ValueError(f"missing PNG header in {image}")
            size = struct.unpack(">II", header[16:])
            key = (int(sample["tick"]), stem)
            if key in result:
                raise ValueError(f"repeated capture {key}")
            capture = (sample, tuple(map(float, values)), {}, size)
            result[key] = capture
        elif capture and re.match(r"^  \d+ ", row):
            fields = row.split()
            capture[2][int(fields[0])] = tuple(fields[1:])
    return result


def position(body):
    # Actor records use transverse X, longitudinal Z in metres. Compare
    # both figures at 1.5 metres above the floor, before any variable headgear.
    return (float(body[5]) * 100, -float(body[4]) * 100, 150.)


def metrics(frame):
    sample, camera, actors, size = frame
    hero = position(actors[int(sample["id"])])
    enemy = position(actors[int(sample["lock"])])
    x, y, z, pitch, yaw, roll, fov = camera
    cp, cy, cr, sp, sy, sr = [func(math.radians(d))
                              for func in (math.cos, math.sin) for d in (pitch, yaw, roll)]
    def screen_x(point):
        dx, dy, dz = point[0]-x, point[1]-y, point[2]-z
        depth = cp*(cy*dx+sy*dy) + sp*dz
        if depth < 1:
            raise ValueError(f"actor behind the camera at tick {sample['tick']}")
        right = cr*(-sy*dx+cy*dy) + sr*(sp*(cy*dx+sy*dy)-cp*dz)
        return size[0] * .5 * (1 + right / (depth * math.tan(math.radians(fov/2))))
    return (math.dist(hero, enemy)/100, abs(screen_x(hero)-screen_x(enemy)),
            math.dist(hero[:2], (x,y))/100)


def compare(first, second):
    a, b = frames(first), frames(second)
    if not a or a.keys() != b.keys():
        raise ValueError(f"unpaired captures {a.keys() ^ b.keys()}")
    rows = []
    for key in a:
        before, after = a[key], b[key]
        if before[2:] != after[2:]:
            raise ValueError(f"actor state or dimensions changed at {key}")
        for name in ("tick", "phase", "state", "id", "hero", "action", "hits", "kills", "lock"):
            if before[0][name] != after[0][name]:
                raise ValueError(f"mismatched {name} at {key}")
        if int(before[0]["lock"]) > 0:
            left, right = metrics(before), metrics(after)
            if left[0] <= 5:
                rows.append((key, left, right))
    if not rows:
        raise ValueError("no paired locked boss views within 5 metres")
    print(f"{first.name} and {second.name}: {len(a)} pairs, {len(rows)} with a close lock")
    for i, label in ((1, "before"), (2, "after")):
        separation = [r[i][1] for r in rows]
        print(f"  {label}: median horizontal gap {statistics.median(separation):.1f} px, "
              f"{sum(v < 40 for v in separation)} under 40 px, "
              f"shortest horizontal camera arm {min(r[i][2] for r in rows):.2f} m")
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    args = parser.parse_args()
    compare(args.before, args.after)
