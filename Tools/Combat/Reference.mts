// Capture the original simulation directly. No changes to Threejs, no renderer,
// no copied implementations of movement, abilities, contacts or conditions.
import { mkdirSync, writeFileSync } from "node:fs";
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { Button as Key } from "../../../Threejs/src/shared/contracts.ts";
import { range } from "../../../Threejs/src/sim/heroes/fixture.ts";
import { writeEdges } from "./ReferenceEdges.mts";

const modes = [
  "walk", "turn", "sprint", "dodge", "flask", "light", "mouse", "guard",
  "hold", "tap", "early", "windup", "combo", "close", "q", "e", "r",
  "normal", "run_fire",
] as const;
const heroes = ["martim", "toxotes", "kandelaptes"] as const;
const frames = 240;

function input(mode: typeof modes[number], i: number) {
  let keys = 0, mx = 0, mz = 0, aim = 0;
  switch (mode) {
    case "walk":
      if (i <= 45) mx = 1;
      else if (i <= 90) mz = -1;
      else if (i <= 128) mz = 1;
      break;
    case "turn":
      aim = i < 52 ? 3.14 : i < 101 ? -1.2 : 0;
      if (i <= 75) mz = -.68;
      else if (i < 120) mx = .7;
      break;
    case "sprint":
      if (i <= 60) { keys = Key.Sprint; mz = 1; }
      else if (i <= 125) { keys = Key.Guard; mz = -1; }
      break;
    case "dodge":
      if ([1, 27, 54].includes(i)) keys = Key.Dodge;
      mz = i < 77 ? -1 : 0;
      break;
    case "flask": if (i === 1) keys = Key.Flask; break;
    case "light": if (i === 1) keys = Key.Light; break;
    case "mouse": case "windup":
      if (i === 1) keys = Key.Light | Key.HeavyHold;
      else if (i < (mode === "mouse" ? 55 : 24)) keys = Key.HeavyHold;
      break;
    case "guard": case "close":
      if (i === 1) keys = Key.Guard | Key.Light;
      else if (i < (mode === "guard" ? 44 : 42)) keys = Key.Guard;
      break;
    case "hold": if (i < 55) keys = Key.HeavyHold; break;
    case "tap": if (i === 1) keys = Key.Light | Key.HeavyHold; break;
    case "early": if (i === 1) keys = Key.HeavyHold; break;
    case "combo": if ([1, 28, 60, 112, 141, 172].includes(i)) keys = Key.Light; break;
    case "q": if (i === 1) keys = Key.SkillQ; break;
    case "e": if (i === 1) keys = Key.SkillE; break;
    case "r": if (i === 1) keys = Key.SkillR; break;
    case "normal":
      if (i === 1 || i === 49) keys = Key.Light;
      if (i > 16 && i <= 20) keys = Key.Dodge;
      if (i > 90 && i < 123) keys = Key.HeavyHold;
      break;
    case "run_fire":
      if (i <= 112) mx = .7;
      if ([1, 35, 64, 102].includes(i)) keys = Key.Light;
      break;
  }
  return [keys, mx, mz, aim] as const;
}

const lines: string[] = [];
for (const kind of heroes) {
  for (const mode of modes) {
    const melee = kind === "martim" && ["light", "mouse", "guard", "hold", "normal"].includes(mode);
    const distance = melee || mode === "close" || mode === "combo" ? 1.7 : mode === "dodge" ? 16 : 8;
    const t = range(kind);
    const { s, p, b } = t;
    b.z = b.oldZ = distance;
    p.hp = 55;
    p.fervour = ["q", "e", "r"].includes(mode) ? 100 : 0;
    lines.push([kind, mode, distance, p.fervour].join("\t"));
    for (let i = 1; i <= frames; ++i) {
      const controls = input(mode, i);
      // An impact normally makes a training target resume its AI after recovery.
      // Keep it idle throughout. Its physics, statuses and health still update.
      b.act(s.tick, "idle", 100000);
      t.cmd(...controls);
      lines.push([
        s.tick, ...controls, p.action, p.actionTick, p.windup, p.active, p.recovery,
        p.x, p.z, p.vx, p.vz, p.yaw, p.stamina, p.charge, p.fervour, p.shield,
        p.flasks, p.combo, p.hp, s.shots.length, b.hp, t.hits().length,
        s.zones.length, p.conditions, b.conditions, b.stagger,
      ].join("\t"));
    }
  }
}
const out = process.argv.slice(2).find(a => !a.startsWith("--"));
const target = out ? resolve(out) :
  fileURLToPath(new URL("../../Saved/CombatReference.tsv", import.meta.url));
mkdirSync(dirname(target), { recursive: true });
writeFileSync(target, lines.join("\n") + "\n", "utf8");
console.log(heroes.length * modes.length * frames, "reference frames written to", target);
writeEdges(target+".edges");
if (process.argv.includes("--contrasts")) writeEdges(target+".contrasts",true);
