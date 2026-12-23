"""Offline drift check for the native wire tables. No Unreal install required."""

import itertools
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "Source" / "Vigil"
RULES = ROOT / "Content" / "Rules"
WIRE = (SOURCE / "VigilWire.cpp").read_text(encoding="utf-8-sig")
ECONOMY = (SOURCE / "VigilEconomy.cpp").read_text(encoding="utf-8-sig")
TYPES = (SOURCE / "VigilTypes.h").read_text(encoding="utf-8-sig")


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def contents(source, marker, end="};"):
    return source.split(marker, 1)[1].split(end, 1)[0]


def names(source):
    return re.findall(r'TEXT\("([^"]+)"\)', source)


def table(name):
    return json.loads((RULES / name).read_text(encoding="utf-8-sig"))


def modifiers(source, obj):
    assignments = re.findall(rf"\b{obj}\.(\w+)\s*=\s*([^;]+);", source)
    aliases = {"M": "Might", "V": "Vigour", "F": "Fervour", "G": "Grace", obj: "Build"}
    return {key: re.sub(r"\b[MVFGB]\b", lambda m: aliases.get(m[0], m[0]), re.sub(r"\s+", "", value))
            for key, value in assignments if key not in ("Hero", "Look", "Perks", "Tier")}


def check():
    hero_ids = names(contents(TYPES, "bool Hero(", "}"))
    profiles = [names(line) for line in contents(ECONOMY, "FHeroRule Heroes[]").splitlines() if "TEXT(" in line]
    options = [names(line) for line in contents(WIRE, "TArray<FLookSlot> Table").splitlines() if "TEXT(" in line]
    require(hero_ids == [row[0] for row in profiles], "Hero order differs from profile")
    require(options[0][1:] == [row[2] for row in profiles] + ["Aquiline", "Broad"], "Face table changed")
    require([row[0] for row in options] == names(contents(ECONOMY, "LookKeys[]")), "Look keys changed")
    for row in options[1:]:
        line = next(line for line in ECONOMY.splitlines() if f'if (Key == TEXT("{row[0]}")) return {{' in line)
        choices = names(line) + (names(contents(ECONOMY, "Silks[]")) if row[0] == "dye" else [])
        require(row == choices, f"Options changed for {row[0]}")
    for profile in profiles:
        for row, value in zip(options, profile[2:], strict=True):
            require(value in row[1:], f"{profile[0]} has an unknown {row[0]} default")

    rules = table("talents.json") | table("more_talents.json")
    hero_rows = re.findall(r'\{TEXT\("(\w+)"\), (\w+), (\w+), \{(.*?)\}\}',
                           contents(WIRE, "TArray<FHeroRule> Table"), re.S)
    require([row[0] for row in hero_rows] == hero_ids, "Wire hero order changed")
    talents = 0
    for hero, _, _, paths in hero_rows:
        expected = rules["kontaratos" if hero == "martim" else hero]
        actual = [names(line) for line in paths.splitlines() if "TEXT(" in line]
        require(actual == [[tile["id"] for tile in p["tiles"]] for p in expected], f"{hero} talent path changed")
        flat = list(itertools.chain.from_iterable(actual))
        require(len(actual) == 3 and all(len(p) == 5 for p in actual) and len(set(flat)) == 15,
                f"Malformed or ambiguous talent path for {hero}")
        talents += len(flat)

    slots = names(contents(ECONOMY, "const TCHAR* Slots[]"))
    grades = names(contents(ECONOMY, "const TCHAR* Grades[]"))
    traits = names(contents(WIRE, "FName Traits[6][2]"))
    primary = [int(n) for n in re.findall(r"\d+", contents(WIRE, "int32 Base[]"))]
    main = contents(WIRE, "EAttribute Main[] = {").replace(" ", "").split(",")
    other = contents(WIRE, "EAttribute Other[] = {").replace(" ", "").split(",")
    items = table("items.json")
    require(len(items) == (len(hero_ids) + len(slots) - 1) * 4, "Unexpected item count")
    by_id = {item["id"]: item for item in items}
    symbols = [s.lower() for s in names(contents(WIRE, "TArray<FName> Table"))]
    require(len(set(symbols)) == len(symbols), "Duplicate fixed symbol")
    require(set(by_id).issubset(symbols), "Missing fixed item symbol")
    expected_modifiers = modifiers(contents(ECONOMY, "FVigilBuild FVigilProfile::ComputeStats(", "return Build;"), "Build")
    actual_modifiers = modifiers(contents(WIRE, "void Expand(", "    };"), "B")
    require(len(expected_modifiers) == 11 and actual_modifiers == expected_modifiers,
            "Wire modifier formulas differ from FVigilProfile::ComputeStats")
    checks = 0
    for (hero, weapon_main, weapon_other, _), profile in zip(hero_rows, profiles, strict=True):
        local_main = [weapon_main.lower()] + [attr.lower() for attr in main[1:]]
        local_other = [weapon_other.lower()] + [attr.lower() for attr in other[1:]]
        pieces = {}
        for i, slot in enumerate(slots):
            for grade in range(4):
                item = by_id[(profile[1] if i == 0 else slot) + str(grade)]
                expected = {local_main[i]: primary[grade]}
                if grade:
                    expected[local_other[i]] = grade + 1
                require(item["slot"] == slot and item["grade"] == grades[grade] and
                        item.get("hero", hero) == hero and list(item["stats"].items()) == list(expected.items()) and
                        item.get("trait") == (traits[2 * i + grade - 2] if grade >= 2 else None),
                        f"Wire mismatch for {item['id']}")
                pieces[i, grade] = item

        # Enumerate rank alternatives by independent stat. Rank contributes
        # only to the primary and grade zero can represent an empty slot.
        for gear in itertools.product(range(4), repeat=6):
            for attr in ("might", "vigour", "fervour", "grace"):
                legal = {0}
                lower = upper = 0
                required_primary = False
                for i, grade in enumerate(gear):
                    stats = pieces[i, grade]["stats"]
                    if local_main[i] == attr:
                        upper += primary[grade] + 3
                        if grade:
                            required_primary = True
                            lower += primary[grade]
                    if local_other[i] == attr and grade:
                        lower += grade + 1
                        upper += grade + 1
                    if attr not in stats:
                        continue
                    ranks = range(4) if next(iter(stats)) == attr else [0]
                    choices = {stats[attr] + rank for rank in ranks}
                    if not grade:
                        choices.add(0)
                    legal = {a + b for a in legal for b in choices}
                allowed = set(range(lower, upper + 1))
                if not required_primary:
                    allowed.discard(lower + 1)
                require(legal == allowed, f"Rank bound mismatch for {hero} {gear} {attr}")
            checks += 1
    print(f"Matched {len(hero_rows)} heroes, {talents} talent IDs, {len(items)} items, {len(options)} look slots.")
    print(f"Checked {len(symbols)} fixed symbols and {len(actual_modifiers)} profile formulas.")
    print(f"Checked rank bounds for {checks:,} hero/gear combinations ({4 * checks:,} attribute ranges).")


if __name__ == "__main__":
    check()
