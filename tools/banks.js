// Evaluated in the page after survey.js by tools/shader_plan.json's bank loads, on a Battle Royale board whose four
// players are the computer's: takes each of the first turn's four players to a bank, for the four things one does, and
// two of them on to an item space, for its two hosts. The first passes the bank with 45 coins in it (a deposit, to 50:
// every pile of coins on it) and lands on the item space for Toad; the second lands on the bank (takes the 50); the
// third passes it with a Koopa Kard (asked, and takes the 45 it holds again) and lands on the item space for Baby
// Bowser; the fourth lands on the bank with nothing in it. The first two go to the board's first bank, the others to
// its second. A computer player gets each host one landing in five and an item minigame the other three, and uses the
// Koopa Kard only as a draw says, so a recording left to itself seldom sees them. banks() says what has happened, and
// is true for `done` once all four have been where they were sent and the game has left the board for the turn's
// minigame.
//
// It writes only what the game reads as the turn goes: before each step, the next space of the player's path (nlink
// and nidx, 0x11 and 0x12 of GwPlayer, 0x800D1108, 0x38 bytes a player), so the step ends there from wherever they
// stand; the dice's decided roll (0x800CDBD0, 0x4C bytes a player: the roll to come at 2), a step for each space they
// are sent to; the bank's coins (GwSystem + 0x5C, 0x800CD0B4); the third player's first item (0x18 of GwPlayer; 0xF
// the Koopa Kard); and the random numbers' seed (0x80097650), kept at one whose next draws are all low while the third
// player holds the card at the bank (the computer's yes), and on an item space, until its host comes, at one whose
// draws all pick that host. The spaces are the board's by type (7 a bank, 6 an item space; their count at 0x80105210,
// their array at 0x80105214, 0x24 bytes each with the type at 1), found on the board's paths (count at 0x80105212,
// array at 0x80105218: a length and a pointer to that many space numbers).
(() => {
  const ITEM = 6, BANK = 7, KOOPA_KARD = 0xf;
  const COINS = 0x800cd0b4, SEED = 0x80097650;
  // The host's model, null until they come (D_80105620 in the decomp's ovl_80_shared_board/10AD50.c).
  const HOST = 0x80105620;
  const ROLES = [
    { does: 'passes with coins', bank: 0, coins: 45, host: 0 },
    { does: 'lands on it full', bank: 0 },
    { does: 'passes with a Koopa Kard', bank: 1, coins: 45, item: KOOPA_KARD, host: 1 },
    { does: 'lands on it empty', bank: 1, coins: 0 },
  ];
  const HOSTS = ['Toad', 'Baby Bowser'];
  const word = (a) => (a & ~3) >>> 0;
  const byte = (a) => (n64r(word(a)) >>> (24 - 8 * (a & 3))) & 0xff;
  const half = (a) => (byte(a) << 8) | byte(a + 1);
  const setByte = (a, value) => {
    const shift = 24 - 8 * (a & 3);
    if (byte(a) !== value) n64w(word(a), ((n64r(word(a)) & ~(0xff << shift)) | (value << shift)) >>> 0);
  };
  const setHalf = (a, value) => { setByte(a, value >> 8); setByte(a + 1, value & 0xff); };
  const pointer = (a) => { const p = n64r(a) >>> 0; return p >= 0x80000000 && p < 0x80800000 ? p : 0; };

  // A seed whose next eight rand8s are all in the host's fifth of a byte's range (the space's choice is MBRand(5), two
  // of them, the first the high one): the game draws one a frame besides, so which two it takes isn't known.
  const seedFor = (host) => {
    for (let seed = 1; ; seed++) {
      let next = seed, i = 0;
      for (; i < 8; i++) {
        next = (Math.imul(next, 0x41c64e6d) + 0x3039) >>> 0;
        const drawn = ((next + 1) >>> 16) & 0xff;
        if (drawn <= host * 51.2 || drawn >= host * 51.2 + 50) break;
      }
      if (i === 8) return seed;
    }
  };
  const seeds = HOSTS.map((_, host) => seedFor(host));

  // [{ space, link, index }], each space of a type: its number and where it is on the board's paths.
  const find = (wanted) => {
    const [spaces, links] = [pointer(0x80105214), pointer(0x80105218)];
    const found = new Map();
    if (!spaces || !links) return [];
    for (let link = 0; link < half(0x80105212); link++) {
      const [length, path] = [half(links + link * 8), pointer(links + link * 8 + 4)];
      if (!path) return [];
      for (let index = 0; index < length; index++) {
        const space = half(path + index * 2);
        if (space >= half(0x80105210) || byte(spaces + space * 0x24 + 1) !== wanted) continue;
        if (!found.has(space)) found.set(space, { space, link, index });
      }
    }
    return [...found.values()].sort((a, b) => a.space - b.space);
  };

  const state = { did: [false, false, false, false], turn: -1, done: false };
  // The board's overlay, not its opening's (0x53), which plays first: the boards are 0x48 on, by current_board_index.
  const onBoard = () => overlay() === 0x48 + byte(0x800cd059);
  const say = (text) => console.log(`bank: ${text}`);
  const coinsNow = () => [0, 1, 2, 3].map((p) => half(0x800d1108 + p * 0x38 + 0xa)).join(' ');
  let banks = [], items = [], step = 'bank';
  const tick = () => {
    if (!onBoard()) {
      if (state.did.every(Boolean) && !state.done) { state.done = true; say('all four done'); }
      return;
    }
    if (!banks.length || !items.length) {
      [banks, items] = [find(BANK), find(ITEM)];
      if (!banks.length || !items.length) return;
      say(`banks ${banks.map((b) => b.space).join(', ')}; item spaces ${items.map((b) => b.space).join(', ')}`);
    }
    const turn = byte(0x800cd067);
    if (turn > 3) return;
    const role = ROLES[turn];
    if (turn !== state.turn) {
      [state.turn, step] = [turn, 'bank'];
      say(`player ${turn} next: ${role.does}; the bank holds ${half(COINS)}, the players ${coinsNow()}`);
    }
    if (state.did[turn]) return;
    const passes = role.host !== undefined;
    const player = 0x800d1108 + turn * 0x38, dice = 0x800cdbd0 + turn * 0x4c;
    if (step === 'host') {
      if (!pointer(HOST)) { n64w(SEED, seeds[role.host]); return; }
      state.did[turn] = true;
      say(`player ${turn} meets ${HOSTS[role.host]}`);
      return;
    }
    // At the bank with the card still theirs: the low draws, Toad's, are the yes to using it.
    if (step === 'item' && role.item !== undefined && byte(player + 0x18) === role.item) n64w(SEED, seeds[0]);
    const to = step === 'bank' ? banks[role.bank % banks.length] : items[0];
    if (byte(player + 0xf) === to.link && byte(player + 0x10) === to.index) {
      setByte(dice + 2, 0);
      if (step === 'bank') say(`player ${turn} ${role.does}: space ${to.space}, it holds ${half(COINS)}`);
      if (step === 'item') { n64w(HOST, 0); step = 'host'; }
      else if (passes) step = 'item';
      else state.did[turn] = true;
      return;
    }
    setByte(player + 0x11, to.link);
    setByte(player + 0x12, to.index);
    if (step === 'item') return;
    setByte(dice + 2, passes ? 2 : 1);
    if (role.coins !== undefined) setHalf(COINS, role.coins);
    if (role.item !== undefined) setByte(player + 0x18, role.item);
    if (passes && half(player + 0xa) < 5) setHalf(player + 0xa, 10);
  };
  clearInterval(window.__banks);
  window.__banks = setInterval(tick, 10);
  window.banks = () => ({ ...state, holds: half(COINS), players: coinsNow() });
  return `banks: seeds ${seeds.join(', ')}`;
})()
