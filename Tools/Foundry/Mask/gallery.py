"""Assemble the finished three-light views and local references, without copies."""
from html import escape
from hashlib import sha256
import json
from pathlib import Path
import re

from PIL import Image


HERE = Path(__file__).resolve().parent
OUT = HERE.parents[2] / "Saved/Next/Foundry/Mask"
ART = HERE.parents[4] / "Game idea"
STATES = ("gilded", "drowned", "burning")
TITLES = {
    "actor": ("Bellfounder", "Check the silhouette, the exposed tongue below the bell and the hand around the clapper hammer."),
    "face": ("Votive mask", "Look for the black recesses around both eyes, the blue-green patina and the gaps between the spokes."),
    "lip": ("Fracture", "The mouth of the crack exposes the furnace. Its branches taper across the casting and stop under the raised arches."),
    "combat": ("Combat distance", "From a melee fighter’s locked camera four metres away. The field of view is 56° vertically. The floor, player and combat effects are hidden."),
    "nave": ("Nave silhouette", "The light probe is also visible behind the character. A temporary floor receives the shadow. This is an offline contrast test using the four-metre combat camera."),
    "sample": ("Trial casting", "The turned sample pairs a rough bronze skirt with chased shoulders, gilt beads and recessed iron."),
    "detail": ("Tool marks", "Look for overlapping hammer marks, isolated pits, and the darker vertical trails where oxidation spread."),
}
REFERENCES = [
    ("Art/Enemies/sheet-bronze-sentinel.png", "Bronze Sentinel", "Raised rims, patches of oxide and almond eyes"),
    ("World references/Nave89.png", "Dome of the nave", "Concentric rings, repeating arches and narrow rays"),
    ("World references/DawnInside.png", "The baker’s oven", "Deep shadow around an incandescent opening"),
]


def pictures(study):
    expression = re.compile(
        r"(?P<study>study-)?(?P<clip>(?:foundry_[a-z]+|idle|walk|spawn|staggered)-\d+-)?"
        r"(?P<focus>actor|face|lip|sample|detail|combat|nave)-gilded-(?P<yaw>-?\d+)\.png"
    )
    chosen = []
    for path in OUT.glob("*gilded-*.png"):
        match = expression.fullmatch(path.name)
        if not match:
            continue
        info = match.groupdict()
        label = info["focus"]
        if label not in ("sample", "detail") and bool(info["study"]) != study:
            continue
        files = [path.name.replace("-gilded-", f"-{state}-") for state in STATES]
        if not all((OUT / p).is_file() for p in files):
            continue
        checks = set()
        shapes = set()
        for name in files:
            with Image.open(OUT / name) as image:
                shapes.add(image.size)
                checks.add(sha256(image.tobytes()).hexdigest())
        assert len(shapes) == 1 and len(checks) == 3, files
        title, caption = TITLES[label]
        yaw = int(info["yaw"])
        camera = f"{yaw:+d}°" if yaw else "Front"
        camera = camera.replace("-", "−")
        if info["study"]:
            title = "Early " + title.lower()
        if info["clip"]:
            action, tick = info["clip"].rstrip("-").split("-")
            action = action.removeprefix("foundry_")
            if action != "idle":
                title = action.capitalize() + " · " + title.lower() + " · " + str(round(int(tick) / 60, 2)) + " s"
            elif label == "actor" and abs(yaw) >= 125:
                title += " · Rear"
                caption = ("The back of the sunwheel carries a second medallion. A hairline fracture "
                           "crosses the arches and meets the molten seam under the bell.")
            elif label == "actor" and abs(yaw) >= 75:
                title += " · Profile"
                caption = ("The mask hangs forward of the sunwheel. From the side, the crescent of "
                           "open air under the jaw separates the face from the casting.")
            caption = "Frame " + tick + " of the 60 Hz animation. " + caption
            if action == "echo" and label == "combat" and tick == "72" and yaw == 25:
                caption = ("The mallet crosses the mask on the upswing. From this angle the rim of the sunwheel "
                           "stays visible behind it. The face clears again before contact.")
        priority = list(TITLES).index(label)
        if info["clip"]:
            priority = 0 if action == "idle" and label == "actor" else 1 if label == "nave" else 5
        if label in ("sample", "detail"):
            priority += 8
        if info["study"]:
            priority += 6
        record = dict(name=title + " · " + camera, caption=caption, files=files, wide=label in ("combat", "nave"))
        chosen.append(((priority, abs(yaw), yaw, path.name), record))
    return [record for _, record in sorted(chosen)]


def render(study=False):
    sets = pictures(study)
    if not sets:
        raise RuntimeError("Render at least one matched view in all three naves.")
    refs = []
    for name, title, description in REFERENCES:
        path = (ART / name).resolve()
        assert path.is_file()
        relative = path.relative_to(ART.parent).as_posix().replace(" ", "%20")
        link = "../../../../../../" + relative
        assert (OUT / link.replace("%20", " ")).resolve() == path
        refs.append(f'<a href="{link}"><img src="{link}" alt="{escape(title)}" loading="lazy"><b>'
                    f'{escape(title)}</b><span>{escape(description)}</span></a>')
    materials = []
    reports = ("study-tiles.json" if study else "actor-tiles.json", "tiles.json")
    report = next((OUT / name for name in reports if (OUT / name).exists()), None)
    if report is None:
        raise RuntimeError("Run verify.py before assembling the gallery.")
    metrics = json.loads(report.read_text(encoding="utf8"))
    for key, title in (("patinated", "Cast bronze"), ("chased", "Chased gold")):
        images = []
        for kind, text in (("base", "Albedo"), ("orm", "Occlusion · roughness · metal"), ("normal", "Tangent normal")):
            path = key + "-" + kind + ".png"
            assert (OUT / path).is_file()
            images.append(f'<a href="{path}"><img src="{path}" loading="lazy" alt="{title} {text}">'
                          f'<span>{text}</span></a>')
        material = metrics[key]
        coverage = material["oxidised_fraction"] * 100
        roughness = material["roughness_after_060"][1]
        pigment = material["reference_tint_srgb"]
        materials.append(f'<h3>{title} <small>#{pigment} · {coverage:.1f}% oxide · {roughness:.2f} median roughness</small>'
                         f'</h3><div class="grid maps">{"".join(images)}</div>')
    document = (HERE / "gallery.html").read_text(encoding="utf8")
    document = document.replace("{{SETS}}", json.dumps(sets, ensure_ascii=False))
    document = document.replace("{{REFERENCES}}", "".join(refs))
    document = document.replace("{{MATERIALS}}", "".join(materials))
    document = document.replace("{{DATA}}", report.name)
    audit = OUT / report.name.replace("tiles", "apertures")
    summary = ""
    visibility = ""
    if audit.is_file():
        info = json.loads(audit.read_text(encoding="utf8"))
        if info["glb_sha256"] == metrics.get("model", {}).get("sha256"):
            summary = (f'<a href="{audit.name}">Eye visibility · {len(info["poses"])} poses · '
                       f'{info["camera_positions"]} views</a>')
            contacts = info.get("contact_frames", {})
            clear = sum(all(q["exposed_fraction"] >= .995 for q in
                            info["poses"][f"{clip}-{tick}"]["0"].values())
                        for clip, tick in contacts.items())
            if contacts:
                visibility = (f'<p>At a four-metre lock-on, both eyes were clear of the hammer in '
                              f'{clear} of {len(contacts)} frontal attack contacts. The collision check '
                              f'casts a ray to the centre of every glowing eye triangle.</p>')
    document = document.replace("{{VISIBILITY}}", summary)
    document = document.replace("{{CONTACTS}}", visibility)
    assert "{{" not in document
    destination = OUT / "index.html"
    destination.write_text(document, encoding="utf8")
    print(destination, len(sets), "matched trios, 3 references and 6 source maps")


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("--study", action="store_true", help="Display the unpublished model studies")
    render(parser.parse_args().study)
