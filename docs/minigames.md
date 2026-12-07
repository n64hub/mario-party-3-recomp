# Minigames

Every minigame's state in this recomp, as of v0.2.59 (2026-12-07): how it fills a window wider than 4:3, its issues here
on GitHub, and what play it has had. Work that changes one (a fix, a widening, a play of it) updates its row in the
same PR.

How to read it:
- **Widescreen**, with Aspect Ratio Expand (`patches/widescreen.c` gives each special case's reason):
  - *fills*: the 3D reaches the window's edges by showing more of the stage, never stretched, and a backdrop as wide
    as the screen is stretched with it. The timer, scores and text stay in the 4:3 middle unless the cell says
    they are placed.
  - *narrower: N*: the stage's 3D ends short, so it is drawn out to an aspect of N:1 and black past it. A 16:9 window
    is 1.78:1 and 21:9 is 2.33:1, so a cap above the window's aspect shows no black.
  - *4:3 held*: drawn at 4:3 with black at the sides, for the reason given: mostly a 2D picture the size of the
    screen, which a stretch would distort and the 3D stands on.
  - *widening filed* / *under way*: work to carry it past 4:3 is planned / in progress.
- **Open issues** and **Fixed**: this repo's issues. "gone": closed because the fault no longer showed.
- **Tested**:
  - *auto-played*: the page's shader recording opens it as a board does, and computer players play it to its end.
    It reaches every frame of it, but nobody looked at the picture: nothing more is on record.
  - *played for a fix (vX)* / *played for #N (vX)*: someone played it in the recomp to check a fix that shipped in
    that release.
  - *no record*: no play of it is on record.

| Minigame | Widescreen | Open issues | Fixed | Tested |
|---|---|---|---|---|
| Hand, Line and Sinker (0x01) | narrower: 2.05 | | #104 | played for #104 (v0.2.27) |
| Coconut Conk (0x02) | fills, ocean carried past 4:3 | | #226 | played for #226 (v0.2.48, v0.2.52) |
| Spotlight Swim (0x03) | narrower: 1.55 | #288 water flickers >30 fps | #227 | played for #227 (v0.2.51) |
| Boulder Ball (0x04) | fills | | #129 (all minigames) | played for #129 (v0.2.36) |
| Crazy Cogs (0x05) | 4:3 held: 2D floor and panel | | #49 | played for #49 (v0.2.8) |
| Hide and Sneak (0x06) | 4:3 held: 2D forest | | | auto-played |
| Ridiculous Relay (0x07) | 4:3 held: 2D course | | #93, #136 | played for #93 (v0.2.24), #136 (v0.2.41) |
| Thwomp Pull (0x08) | 4:3 held: halves' sky ends; widening filed | | | auto-played |
| River Raiders (0x09) | 4:3 held: banks narrower than 4:3 | | #104 | played for #104 (v0.2.28) |
| Tidal Toss (0x0A) | fills | | #130 | played for #130 (v0.2.41) |
| Eatsa Pizza (0x0B) | 4:3 held: 2D plate and table | | #49 | played for #49 (v0.2.8) |
| Baby Bowser Broadside (0x0C) | 4:3 held: lava floor ends; widening filed | | | auto-played |
| Pump, Pump and Away (0x0D) | 4:3 held: 2D sky; widening filed | | | auto-played |
| Hyper Hydrants (0x0E) | 4:3 held: halves' rooms end; widening filed | | #228 | played for #228 (v0.2.48) |
| Picking Panic (0x0F) | 4:3 held: stacked halves; widening filed | #289 line at 4:3 edge | #122, #229 | played for #122 (v0.2.33), #229 (v0.2.47, v0.2.49) |
| Cosmic Coaster (0x10) | 4:3 held: tracks' space ends; widening filed | | | auto-played |
| Puddle Paddle (0x11) | 4:3 held: sand board 4:3 wide | | | auto-played |
| Etch 'n' Catch (0x12) | 4:3 held: 2D notebook | | | auto-played |
| Log Jam (0x13) | 4:3 held: 2D ground and logs | | | auto-played |
| Slot Synch (0x14) | 4:3 held: stage of screen size | | #104 (crowds) | played for #104 (v0.2.27) |
| Treadmill Grill (0x15) | narrower: 1.6 | | | auto-played |
| Toadstool Titan (0x16) | 4:3 held: room of screen size | | #218 | played for #218 (v0.2.47) |
| Aces High (0x17) | 4:3 held: four quarters; widening filed | | | auto-played |
| Bounce 'n' Trounce (0x18) | fills | #294 seams, top bar | #220 | played for #220 (v0.2.47) |
| Ice Rink Risk (0x19) | fills | | #96 | played for #96 (v0.2.26) |
| Locked Out (0x1A) | narrower: 1.45 | | #230 | played for #230 (v0.2.53) |
| Chip Shot Challenge (0x1B) | fills | | | auto-played |
| Parasol Plummet (0x1C) | fills except side vines at 4:3; counters at corners | #262 clouds jitter | #139 | played for #139 (v0.2.37, v0.2.45), #262 (v0.2.57) |
| Messy Memory (0x1D) | 4:3 held: 2D room | | | auto-played |
| Picture Imperfect (0x1E) | 4:3 held: picture of screen size | | | auto-played |
| Mario's Puzzle Party (0x1F) | fills | #295 intro Lakitu, clouds | #134 | played for #134 (v0.2.39) |
| The Beat Goes On (0x20) | narrower: 1.8 | | #221 | played for #221 (v0.2.45) |
| M.P.I.Q. (0x21) | fills | | #104, #217 | played for #104 (v0.2.29), #217 (v0.2.47) |
| Curtain Call (0x22) | narrower: 1.44 (to the curtains) | | #214 | played for #214 (v0.2.46) |
| Water Whirled (0x23) | fills, lap panels at corners | | #222 | played for #222 (v0.2.47) |
| Frigid Bridges (0x24) | fills, quarters widened | #135 a quarter holds a frame | parts of #135 | played for #135 (v0.2.39 to v0.2.56) |
| Awful Tower (0x25) | 4:3 held: four towers | #296 blocks flicker | #122, #223 | played for #122 (v0.2.33), #223 (v0.2.48) |
| Cheep Cheep Chase (0x26) | narrower: 1.8, water carried | #292 right-edge water | #125 | played for #125 (v0.2.36, v0.2.47) |
| Pipe Cleaners (0x27) | 4:3 held: 2D wall | | | auto-played |
| Snowball Summit (0x28) | 4:3 held: ice past 4:3 striped; widening filed | #293 snow puffs flicker | | auto-played |
| All Fired Up (0x29) | fills | | | auto-played |
| Stacked Deck (0x2A) | 4:3 held: 2D carpet; widening filed | | | auto-played |
| Three Door Monty (0x2B) | 4:3 held: 2D wall and doors | #290 doors misaligned | | auto-played |
| Rockin' Raceway (0x2C) | fills, panels at corners | | #128 | played for #128 (v0.2.35) |
| Merry-Go-Chomp (0x2D) | fills | | | auto-played |
| Slap Down (0x2E) | fills | | | auto-played |
| Storm Chasers (0x2F) | fills | | | auto-played |
| Eye Sore (0x30) | 4:3 held: four views; widening filed | | | auto-played |
| Vine With Me (0x31) | 4:3 held: stacked halves; widening filed | #287 vines, scenery, zoom | #133 | played for #133 (v0.2.39 to v0.2.48) |
| Popgun Pick-Off (0x32) | 4:3 held: 2D sky and hills; widening filed | | (#224 not reproduced) | checked for #224 (v0.2.44, v0.2.46) |
| End of the Line (0x33) | 4:3 held: finish shot's black column; widening under way | | #274 | played for #274 (v0.2.59) |
| Bowser Toss (0x34) | 4:3 held: stacked halves; widening filed | | | auto-played |
| Baby Bowser Bonkers (0x35) | 4:3 held: lava pit 4:3 wide; widening filed | | | auto-played |
| Motor Rooter (0x36) | fills, halves widened | | (halves, no issue) | played for its halves (v0.2.43, v0.2.47) |
| Silly Screws (0x37) | fills | | | auto-played |
| Crowd Cover (0x38) | 4:3 held: 2D desk; widening filed | | | auto-played |
| Tick Tock Hop (0x39) | 4:3 held: 2D clock face | | | auto-played |
| Fowl Play (0x3A) | fills, halves widened | | #225 | played for its halves (v0.2.43, v0.2.47), #225 (v0.2.51) |
| Winner's Wheel (0x3B) | 4:3 held: black stage of screen size | #291 plants float | | auto-played |
| Hey, Batter, Batter! (0x3C) | fills | | #231 | played for #231 (v0.2.56) |
| Bobbing Bow-loons (0x3D) | 4:3 held: brick wall 4:3 wide; widening filed | | #137, #220 | played for #137 (v0.2.42, v0.2.55), #220 (v0.2.47) |
| Dorrie Dip (0x3E) | 4:3 held: grass ring ends; widening filed | | | auto-played |
| Swinging with Sharks (0x3F) | narrower: 1.65 | | | auto-played |
| Swing 'n' Swipe (0x40) | fills | | | auto-played |
| Stardust Battle (0x41) | narrower: 3.25 | | | auto-played |
| Game Guy's Roulette (0x42) | 4:3 held: 2D room | | | auto-played |
| Game Guy's Lucky 7 (0x43) | 4:3 held: 2D room | | | auto-played |
| Game Guy's Magic Boxes (0x44) | fills, spotlights corrected | | #160 | played for #160 (v0.2.43) |
| Game Guy's Sweet Surprise (0x45) | 4:3 held: 2D room | | | auto-played |
| Dizzy Dinghies (0x46) | narrower: 2.4 | #297 HUD at 4:3 | | auto-played, not to its end |

Fixes for every minigame at once are not listed per row: the turn wipes (#52, #54), the START letters (#129), the rules
screen's preview frame (#124), the RESULTS rank boxes and portraits (#131, #213), the Mini-Game Records crash (#156).

Other scenes the widescreen code treats specially: a board's results on the star stage (0x4F, 4:3 held, widening filed),
the boot logos (0x58, 4:3), Story Mode's star stamp card (0x6C to 0x6F, 4:3), the opening and title (0x7A,
4:3); the boards and duel boards draw their map past 4:3 (`patches/background.c`, `patches/duel_background.c`).

Open work not on GitHub:
- Widen the split-screen minigames' views to the window's sides: Thwomp Pull, Hyper Hydrants, Cosmic Coaster, Eye
  Sore, Aces High, and the top-and-bottom ones, Picking Panic, Vine With Me and Bowser Toss.
- Carry backdrops past 4:3: Pump, Pump and Away's sky, Baby Bowser Broadside's lava floor, Snowball Summit's ice, Baby
  Bowser Bonkers' lava pit, Dorrie Dip's grass ring, Popgun Pick-Off's sky and hills, Crowd Cover's desk, Stacked
  Deck's carpet, and the board results star stage's sky.
- Bobbing Bow-loons: tile the brick wall out to the window's edges.
- Bobbing Bow-loons: the brick wall's tiles still snap as the camera zooms in the intro and outro (after #137 closed).
- End of the Line: widen its two views and remove the finish shot's black column (in progress).
