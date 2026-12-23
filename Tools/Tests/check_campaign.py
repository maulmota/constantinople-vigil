"""Check a complete unattended night from Watch I, using only game output."""
import argparse
from pathlib import Path
import re

LOGS = Path(__file__).resolve().parents[2] / "Saved" / "BuildLogs"
FIRST = {"martim_base", "toxotes_base", "kandelaptes_base"}
WARDEN = "chain_warden"
BOSSES = {3: {WARDEN, "bellfounder"}, 6: {"porphyry_empress", "sounder"},
          9: {"quadriga", "horologist"}, 12: {"echo", "keeper"}}


def parse(text, tag):
    for line in text.splitlines():
        if tag + " " in line:
            payload = line.split(tag + " ", 1)[1]
            fields = dict(re.findall(r"(\w+)=([^\s]+)", payload))
            fields["event"] = payload.split()[0]
            yield fields


def check(label, expect):
    path = Path(label)
    if not path.is_file():
        path = LOGS / f"{label}.log"
    content = path.read_text(encoding="utf-8-sig")

    def need(ok, reason):
        if not ok:
            raise ValueError(f"{path.name}: {reason}")

    def one(tag):
        items = list(parse(content, tag))
        need(len(items) == 1, f"expected 1 {tag}, saw {len(items)}")
        return items[0]

    opened = one("VIGIL_OPEN")
    receipt = one("VIGIL_RESULT")
    one("VIGIL_PROOF_COMPLETE")
    mode = opened["format"]
    original = mode == "original"
    cap = 9 if original else 12
    need(mode in ("original", "expanded") and opened["online"] == "0", "wrong game mode")
    need(not expect.format or mode == expect.format, f"unexpected format {mode}")
    need(not expect.state or opened["state"] == expect.state, "unexpected nave state")
    need(not expect.hero or opened["hero"] == expect.hero, "unexpected hero")
    for watch, options in BOSSES.items():
        value = opened[f"watch{watch}"]
        need(value == (WARDEN if watch <= 9 else "none") if original else value in options,
             f"incorrect declared boss {value} on Watch {watch}")
    outcome = receipt["event"]
    end = int(receipt["watch"])
    need(1 <= end <= cap, f"receipt outside night {end}")
    need(outcome in ("dawn", "rang_out", "fell"), f"invalid outcome {outcome}")
    need(receipt["disk"] == receipt["saved"] == "1" and receipt["interrupted"] == "0",
         "no durable receipt")
    need(not expect.outcome or expect.outcome == outcome, f"unexpected outcome {outcome}")
    if outcome == "dawn":
        need(end >= 9, "premature dawn")
    if expect.full:
        need(outcome == "dawn" and end == cap, f"expected final dawn, got {outcome} on {end}")

    phases = list(parse(content, "VIGIL_PHASE"))
    need(phases and phases[-1]["event"] == "over" and int(phases[-1]["watch"]) == end,
         "did not finish on the recorded Watch")
    need([int(p["tick"]) for p in phases] == sorted(int(p["tick"]) for p in phases),
         "simulation clock regressed")
    for phase in ("breath", "wave", "boon", "choice"):
        actual = [int(p["watch"]) for p in phases if p["event"] == phase]
        last = end if phase in ("breath", "wave") or outcome == "rang_out" or (
            outcome == "dawn" and end < cap) else end - 1
        target = list(range(1, last + 1))
        need(list(dict.fromkeys(actual)) == target and actual == sorted(actual),
             f"missing or disordered {phase} Watches: {actual}")
        if phase in ("boon", "choice"):
            need(actual == target, f"duplicate {phase} step")
    samples = [s for s in parse(content, "VIGIL_SAMPLE") if "earned" in s]
    need(samples and samples[-1]["phase"] == "over", "run with -VigilExitAtResult")
    gear, party = samples[0]["gear"], int(samples[0]["party"])
    need(1 <= party <= 4 and (not expect.party or party == expect.party), "unexpected party")
    need(not expect.gear or expect.gear == gear, f"unexpected gear {gear}")
    fights = {}
    for sample in samples:
        w = int(sample["W"])
        need(sample["format"] == mode and sample["state"] == opened["state"],
             "changed route or state")
        need(sample["gear"] == gear, "overwrote equipped refit in profile")
        need(sample["kit" + sample["id"]] == opened["hero"] + "_" + ("base" if original else gear),
             "wrong active kit")
        if original:
            kits = [v for k, v in sample.items() if re.fullmatch(r"kit\d+", k)]
            need(len(kits) == party and set(kits) <= FIRST, f"invalid original kits {kits}")
        if sample["phase"] == "wave":
            need(int(sample["boons"]) == int(sample["oaths"]) == int(sample["drops"]) == w - 1,
                 f"wrong hand, oath or drop count on Watch {w}")
        if "boss" in sample:
            need(w in BOSSES and sample["boss"] == opened[f"watch{w}"], f"wrong boss on Watch {w}")
            fights[w] = sample["boss"]
    final = samples[-1]
    cleared = end - int(outcome == "fell")
    need({w for w in BOSSES if w <= cleared} <= fights.keys(), f"missing boss proof: {fights}")
    need(int(final["drops"]) == cleared, "missing Watch drop")
    need(final["earned"] == receipt["xp"], "XP disagrees with ledger")
    expected = "lost" if outcome == "fell" else "bank"
    other = "bank" if expected == "lost" else "lost"
    need(receipt[expected] == final["haul"] and receipt[other] == "0", "purse disagrees with ledger")
    if outcome == "dawn":
        need(any(s.get("paid") == "1" and float(s.get("dawnSeconds", -1)) >= 5 for s in samples),
             "Dawn did not reach a paid tableau")
    print(f"{path.stem} {mode} {opened['state']} {party}p {opened['hero']} ({gear}) "
          f"{outcome} W{end} {final['earned']} XP {final['haul']} {expected}, "
          f"{final['drops']} drops, {final['boons']} boons, {final['oaths']} oaths | "
          + ", ".join(f"{n} {b}" for n, b in fights.items()))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", help="Playtest labels or log paths")
    parser.add_argument("--full", action="store_true", help="require a final Watch clear")
    parser.add_argument("--format", choices=["original", "expanded"])
    parser.add_argument("--outcome", choices=["dawn", "rang_out", "fell"])
    parser.add_argument("--party", type=int)
    for key in ("hero", "gear", "state"):
        parser.add_argument("--" + key)
    args = parser.parse_args()
    for log in args.logs:
        check(log, args)
