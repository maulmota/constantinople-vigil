"""Verify a completed -Mode Drill proof. Uses only the Python standard library.

The controller records socket positions after animation, equipment and IK.
Project those positions into the corresponding captures without opening the
editor, changing the images or writing to the profile.
"""
import argparse
import math
from pathlib import Path
import re
import struct
import sys

ROLES = ("martim", "toxotes", "kandelaptes", "varangian", "spatharios", "melodos", "alchemist")
SKILLS = ("shield_rush", "plant_standard", "harvest", "roll_shot", "mark", "rain",
          "spill_oil", "gold_leaf", "raise_dome", "keel_splitter", "iron_oath", "shipbreaker",
          "needle_step", "mirror_guard", "silk_cut", "peal", "vespers", "great_bell",
          "brine", "flashpoint", "wildfire")
STATES = {**dict.fromkeys(("roll_shot", "mark", "rain", "vespers", "brine", "flashpoint"), "drowned"),
          **dict.fromkeys(("spill_oil", "shipbreaker", "wildfire"), "burning")}
# FName display case can change between editor and cooked builds.
CAMERA = re.compile(r"(\d+-wave)  camera X=(\S+) Y=(\S+) Z=(\S+)  rotation P=(\S+) Y=(\S+) R=(\S+)  HFOV (\S+)", re.I)
SOCKET = re.compile(r"     (\w+)  X=(\S+) Y=(\S+) Z=(\S+)")


def records(report):
    sample, frame, sockets, local = {}, None, {}, False
    for line in report.splitlines():
        if line.startswith("t="):
            sample = dict(item.split("=", 1) for item in line.split() if "=" in item)
        elif match := CAMERA.fullmatch(line):
            if frame:
                yield frame
            sockets, local = {}, False
            frame = match[1], sample, tuple(map(float, match.groups()[1:])), sockets
        elif match := SOCKET.fullmatch(line):
            if local:
                sockets[match[1]] = tuple(map(float, match.groups()[1:]))
        elif line.startswith("  ") and line.lstrip()[:1].isdigit():
            actor = line.split()
            local = actor[0] == sample.get("id")
            if local and (len(actor) < 3 or actor[1].lower() != sample["hero"].lower()):
                raise ValueError("Socket owner does not match the local fighter")
    if frame:
        yield frame


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def delta(a, b):
    return tuple(x - y for x, y in zip(a, b))


def project(camera, image, point):
    with image.open("rb") as stream:
        header = stream.read(24)
    if not header.startswith(b"\x89PNG\r\n\x1a\n") or len(header) < 24:
        raise ValueError(f"{image.name} has no PNG header")
    w, h = struct.unpack(">II", header[16:24])
    pitch, yaw, roll, fov = map(math.radians, camera[3:])
    cp, cy, cr = map(math.cos, (pitch, yaw, roll))
    sp, sy, sr = map(math.sin, (pitch, yaw, roll))
    forward = cp * cy, cp * sy, sp
    right = sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp
    up = -cr * sp * cy - sr * sy, -cr * sp * sy + sr * cy, cr * cp
    v = delta(point, camera)
    depth = dot(v, forward)
    if depth <= 0 or w * h == 0 or not 0 < fov < math.pi:
        raise ValueError(f"{image.name} has no visible weapon tip")
    scale = .5 * w / (depth * math.tan(fov * .5))
    x, y = round(w * .5 + scale * dot(v, right)), round(h * .5 - scale * dot(v, up))
    return f"{x},{y}" if 0 <= x < w and 0 <= y < h else "outside"


def captures(root):
    report = (root / "Play.txt").read_text(encoding="utf-8-sig")
    complete = re.search(r"VIGIL_PROOF_COMPLETE frames=\d+ captures=(\d+)", report)
    shots = list(records(report))
    if not complete or int(complete[1]) != len(shots):
        raise ValueError("Missing, incomplete or non-combat captures")
    return shots


def audit(root):
    shots = captures(root)
    scenes, spans, offhands = set(), {}, {}
    print("shot  tick  role           skill              pose               span  base Z   tip Z   tip px   offhand px")
    for i, (name, sample, camera, sockets) in enumerate(shots, 1):
        tick, role = int(sample["tick"]), sample["hero"].lower()
        scene = (tick - 1) // 360
        if not 0 <= scene < len(SKILLS) or ROLES[scene // 3] != role or name.lower() != f"{i:02d}-wave":
            raise ValueError(f"{name} unexpected drill scene or actor at tick {tick}")
        skill = SKILLS[scene]
        if sample["state"].lower() != STATES.get(skill, "gilded"):
            raise ValueError(f"{name} wrong arena state for {skill}")
        if (tick - 1) % 360 >= 59:
            scenes.add(scene)
        base, tip = sockets["weaponBase"], sockets["weaponTip"]
        axis = delta(tip, base)
        length = math.hypot(*axis)
        if not 5 < length < 450:
            raise ValueError(f"{name} implausible weapon length {length:.2f} cm")
        # The bow limbs flex during the draw. Other weapons are rigid.
        if role != "toxotes" and abs(spans.setdefault(role, length) - length) > .5:
            raise ValueError(f"{name} changed the length of {role}'s weapon")
        hands = ("handL",) if role == "toxotes" else ("handR", "handL") if role == "alchemist" else ("handR",)
        for hand in hands:
            grip = delta(sockets[hand], base)
            t = dot(grip, axis) / length**2
            offset = math.dist(grip, tuple(t * x for x in axis))
            # A bow curves around the grip and an axe tip is on the cutting edge.
            limit = {"toxotes": 35, "varangian": 7, "spatharios": 4}.get(role, 3)
            if not 0 < t < 1 or offset > limit:
                raise ValueError(f"{name} check the {hand} grip at {t:.2f} along the weapon, offset {offset:.1f} cm")
        image = root / (name + ".png")
        pixel = project(camera, image, tip)
        second = "-"
        if role in ("martim", "spatharios", "melodos"):
            # Shield boss or votive bell. Martim's shield is anchored directly on the hand.
            separation = math.dist(sockets["handL"], sockets["shield"])
            if separation > 34 or abs(offhands.setdefault(role, separation) - separation) > .5:
                raise ValueError(f"{name} offhand anchor moved away from the left grip")
            second = project(camera, image, sockets["shield"])
        if role == "alchemist":
            if math.dist(sockets["handR"], sockets["handL"]) < 18:
                raise ValueError(f"{name} lance grips collapsed")
            second = project(camera, image, sockets["handL"])
        print(f"{i:4} {tick:5}  {role:14} {skill:18} {sample['action']:16} {length:6.1f} "
              f"{base[2]:7.1f} {tip[2]:7.1f}  {pixel:9} {second}")
    if len(scenes) != len(SKILLS):
        missing = ", ".join(s for i, s in enumerate(SKILLS) if i not in scenes)
        raise ValueError(f"Missing post-cast captures for {missing}")
    print(f"VIGIL_DRILL_AUDIT_PASS {len(shots)} captures across all 21 skill scenes")


def armament_dimensions(name, kind, sockets):
    """Measure the actual bound joints. Units here and in Play.txt are cm."""
    right, left = sockets["handR"], sockets["handL"]
    base, tip = sockets["weaponBase"], sockets["weaponTip"]

    def bounded(label, value, lo, hi):
        if not lo <= value <= hi:
            raise ValueError(f"{name} {kind} {label} = {value:.2f} cm, expected {lo:.2f} to {hi:.2f}")
        return value

    def rigid(label, a, b, length):
        return bounded(label, math.dist(a, b), length - .6, length + .6)

    if kind == "mattock":
        # The adze face is 26.9 cm off the haft. Measure the sliding left
        # hand against the haft itself, never against the diagonal to the adze.
        fore = sockets["support"]
        rigid("adze", base, tip, math.hypot(134.6, 26.9))
        rigid("butt to grip", base, right, 17.2)
        rigid("butt to forward wrap", base, fore, 60.5)
        span = rigid("grip to forward wrap", right, fore, 43.3)
        axis = tuple(v / span for v in delta(fore, right))
        grip = delta(left, right)
        d = bounded("forward hand along shaft", dot(grip, axis), 18, 84)
        error = bounded("left hand off shaft", math.dist(grip, tuple(v * d for v in axis)), 0, 2)
        return tip, left, error, d
    if kind == "crossbow":
        muzzle, latch, handle = sockets["muzzle"], sockets["boltNock"], sockets["leverGrip"]
        rigid("stock", base, muzzle, math.hypot(81.7, 7.8))
        rigid("grip to stock", right, base, math.hypot(25.1, 3.7))
        rigid("grip to muzzle", right, muzzle, math.hypot(56.6, 11.5))
        rigid("foregrip", right, sockets["support"], math.hypot(2.5, .3, 25))
        bounded("displaced muzzle", math.dist(muzzle, tip), 0, .3)
        travel = bounded("nock to muzzle", math.dist(latch, muzzle), 20.4, 52.1)
        rigid("string on rail", right, latch, math.hypot(11.5, 56.6 - travel))
        # The reload lever moves with the left hand. The static foregrip
        # would give a false positive through most of the reload.
        error = bounded("left hand off lever", math.dist(left, handle), 0, 2)
        return muzzle, latch, error, travel
    # The glass boards and leaves pivot. Use the spine and two points
    # on one rigid leaf instead of treating the whole codex as a solid.
    a, b, muzzle = sockets["pageL"], sockets["pageR"], sockets["muzzle"]
    rigid("spine", base, sockets["shield"], 29.3)
    error = abs(rigid("brass handhold", left, base, math.hypot(7.9, 15)) - math.hypot(7.9, 15))
    rigid("right leaf", tip, b, math.hypot(8.1, .1, 8.5))
    for corner in (a, b):
        bounded("leaf to spine", math.dist(corner, base), 30.2, 39.6)
    bounded("fingertip to palm", math.dist(muzzle, right), 1, 23)
    opening = bounded("page spread", math.dist(a, b), .5, 44)
    return muzzle, b, error, opening


def audit_armaments(root):
    shots = captures(root)
    # Verify coverage by simulation ticks, independent of presentation
    # frame rate. Catch a missing reload, ignition, contact or hero change.
    windows = {
        "shoulder_break": (72, 7), "mattock_1": (149, 8), "mattock_heavy": (255, 7),
        "pinning_roll": (447, 6), "windlass": (463, 9), "bolt_1": (503, 6), "quarrel": (615, 6),
        "illuminate": (794, 7), "ignition": (824, 7), "glyph_1": (864, 7), "palimpsest": (975, 5),
    }
    seen, rail = set(), []
    previous = 0
    print("shot  tick  weapon       action           grip cm   span cm    end Z      end px  second px")
    for i, (name, sample, camera, sockets) in enumerate(shots, 1):
        tick, action = int(sample["tick"]), sample["action"].lower()
        scene = (tick - 1) // 360
        if (not previous <= tick <= 1080 or scene < 0 or name.lower() != f"{i:02d}-wave" or
                sample["hero"].lower() != ROLES[scene] or
                sample["state"].lower() != ("drowned" if scene == 1 else "gilded")):
            raise ValueError(f"{name} unexpected armament scene, arena or actor at tick {tick}")
        previous = tick
        kind = ("mattock", "crossbow", "codex")[scene]
        end, other, error, span = armament_dimensions(name, kind, sockets)
        if kind == "crossbow":
            rail.append(span)
        image = root / (name + ".png")
        point, second = project(camera, image, end), project(camera, image, other)
        for cue, (contact, tolerance) in windows.items():
            if abs(tick - contact) > tolerance:
                continue
            if action == cue or cue == "ignition" or (cue == "windlass" and action == "pinning_roll"):
                if point != "outside" and second != "outside":
                    seen.add(cue)
        print(f"{i:4} {tick:5}  {kind:12} {action:16} {error:7.2f}  {span:8.2f} {end[2]:8.1f}  {point:10}  {second}")
    if len(seen) != len(windows):
        raise ValueError("Missing visible contact samples for " + ", ".join(k for k in windows if k not in seen))
    if max(rail) - min(rail) < 14:
        raise ValueError("No visible crossbow string travel across release and reload")
    print(f"VIGIL_ARMAMENT_AUDIT_PASS {len(shots)} captures across all three weapon sets")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("proof", type=Path, help="Directory containing Play.txt and the -Mode Drill captures")
    parser.add_argument("--armaments", action="store_true", help="Check -VigilDrill=armaments instead of the 21 base skills")
    try:
        args = parser.parse_args()
        (audit_armaments if args.armaments else audit)(args.proof)
    except (KeyError, ValueError, OSError, OverflowError) as exc:
        sys.exit(f"VIGIL_DRILL_AUDIT_FAIL {exc}")
