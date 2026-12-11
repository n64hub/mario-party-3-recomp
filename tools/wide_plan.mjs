// Prints a plan that plays the minigames it is given, by their overlays, and takes ten shots of each: what the
// Widescreen column of docs/minigames.md is read from.
//   node tools/wide_plan.mjs 0x0E 0x10 > plan.txt
// N64Recomp-browser's tools/frame_dump.mjs plays it on the Linux build, through tools/remote_frame_dump.sh, at the
// widest window the column speaks of, 32:9 (the shots are <overlay>-<seconds>.png):
//   tools/remote_frame_dump.sh <game dir> MarioParty3Recompiled marioparty3.n64.us.1.0 <rom> plan.txt <out> \
//     --window 1704x480 --no-dump
// Computer players play all four. The log's peek before each shot gives the overlay the game was on: a short minigame's
// later shots can be of the scene after it. Where the picture ends short, N is twice the distance from the window's
// middle to that end, over the window's height. A scene that patches/widescreen.c holds at 4:3 or caps shows no more
// than that: to see where its picture ends, take it off its list in a build to look at.
//
// The first minigame is asked for in place of the board a new party goes to, the next ones in place of wherever each
// minigame's way out leads (patches/survey.c). tools/soak_plan.txt's header says how the menus before it are passed.
import fs from 'node:fs';

const { sections } = JSON.parse(fs.readFileSync(new URL('shader_plan.json', import.meta.url), 'utf8'));
// A minigame's overlay and its players' sides, from the sections that record its shaders.
const minigames = sections.flatMap((s) => s.steps.map(String).flatMap((step) => {
  const go = step.match(/go\([^,]+, (0x\w+), [^,]+, [^,]+, [^,]+, \[([\d, ]+)\]/);
  return go && +go[1] <= 0x46 ? [{ overlay: +go[1], sides: go[2].split(',').map(Number) }] : [];
}));

const picked = process.argv.slice(2).map((arg) => {
  const minigame = minigames.find((m) => m.overlay === Number(arg));
  const known = minigames.map((m) => hex(m.overlay)).join(' ');
  if (!minigame) throw new Error(`${arg}: no minigame's overlay. They are: ${known}`);
  return minigame;
});
if (!picked.length) throw new Error('usage: node tools/wide_plan.mjs <overlay>... > plan.txt');

function hex(n) { return '0x' + (n >>> 0).toString(16).toUpperCase().padStart(2, '0'); }

// The overlay the game is on.
const OVERLAY = '0x800CE200';
const ALL_COMPUTERS = 0x8000000F;
const sidesWord = (m) => m.sides.reduce((word, side) => word * 256 + side, 0);
const plan = ['0 find survey 0x4D505254,0x53525659 90'];
let t = 0.5;
const line = (text) => plan.push(`${t.toFixed(2)} ${text}`);
const until = (overlay, seconds, key, every) =>
  line(`until ${OVERLAY} 0xFFFFFFFF ${hex(overlay)} ${seconds} ${key} 150 ${every}`);
// Word 8 is what asks, so it is written last.
const survey = (words) => {
  const offsets = Object.keys(words).map(Number).sort((a, b) => (a === 8) - (b === 8) || a - b);
  for (const at of offsets) line(`poke survey+${hex(at)} ${hex(words[at])}`);
};
// The next minigame is asked for early in this one, whose way out takes it, however soon it ends.
const shots = (m, next) => {
  const start = t;
  for (const seconds of [1, 2, 4, 6, 9, 12, 16, 20, 25, 30]) {
    t = start + seconds;
    line(`peek ${OVERLAY}`);
    line(`shot ${hex(m.overlay)}-${String(seconds).padStart(2, '0')}`);
    if (seconds === 4 && next) ask(next, -1);
  }
  t += 0.5;
};
const ask = (m, from) => survey({
  0x0C: from, 0x10: m.overlay, 0x14: 0, 0x18: 0x14, 0x28: sidesWord(m), 0x2C: ALL_COMPUTERS, 0x08: 1,
});

until(0x79, 150, 'Enter', 1.5);
t += 3;
until(0x77, 60, 'Space', 1.5);
line('until 0x8010F730 0xFFFFFFFF 0xAC 30 Space 150 2.5');
t += 0.5;
line('until 0x8010F730 0xFFFFFFFF 0x90 10 A 400 1.5');
until(0x78, 30, 'Space', 2.5);
t += 2;
picked.forEach((m, i) => {
  if (i === 0) ask(m, 0x48);
  until(m.overlay, 400, 'Space', 1.5);
  shots(m, picked[i + 1]);
});
line('end');
console.log(plan.join('\n'));
