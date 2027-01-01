# Minigames

Every minigame in this recomp, by overlay: how it fills a window wider than 4:3, how far it has been played, and its
issues.

- **Widescreen**, with Aspect Ratio Expand, as played in a 32:9 window from a plan `tools/wide_plan.mjs` prints. Work
  that changes what a minigame draws at the sides plays it that way again and corrects its row in the same commit.
  `tools/ci/check_repo.py` holds each cell to one of these, and *narrower*, *zoomed to*, *curtains* and *4:3*
  to `patches/widescreen.c`'s `short_scenes`, `zoomed_scenes`, `curtain_scenes` and `overlays_4x3`, whose comments give
  each one's reason in full. N is a window's width over its height: 16:9 is 1.78, 21:9 is 2.33 and 32:9 is 3.56.
  - *fills*: the picture reaches the sides of a 32:9 window, its 3D by showing more of the stage, never stretched, with
    a backdrop as wide as the screen stretched with it, or held at its 4:3 size with its pattern carried on past it.
  - *fills to N: what ends*: in a window wider than N:1, what is named ends before the window's sides, in all of the
    minigame or a part of it, and black or the stage's clear color shows past it. Nothing in the recomp holds it there.
  - *narrower: N*: the stage's 3D ends short, so it is drawn out to an aspect of N:1, with black past it.
  - *zoomed to N: what is cut*: a 2D picture the size of the screen, which the 3D stands on, is zoomed with the 3D
    about the screen's middle until both reach the window's sides, the top and bottom cut, up to an aspect of N:1 with
    black past it, a window narrower than N:1 cutting less; N is as far as the players, the scores and what they play
    on still show. At 2D Backgrounds' Original it is drawn at 4:3.
  - *curtains: why*: drawn at 4:3 whole, nothing cut, between two red stage curtains that fill the window's sides at any
    width (`patches/game_guy_curtains.c`). At 2D Backgrounds' Original the sides are black.
  - *4:3: why*: not widened yet: still drawn at 4:3 with black at the sides. The goal is a picture to the window's
    sides in every scene, so a row here is work still to do, not a choice; the reason given is what widening it has to
    solve (what a stretch would distort, or where the stage ends), and the row says what was tried.
  - *not seen: why*: nobody has looked at it in a wide window.
- **Played**: *played*, someone played it in the recomp, to check a fix; *auto*, only the page's shader recording,
  where computer players play it to its end and nobody looks at the picture; *none*, neither. The work that first
  plays a minigame moves it up.
- **Issues**: this repo's issues that name it, open and closed. A reporter may name it otherwise.

| Minigame | Widescreen | Played | Issues |
|---|---|---|---|
| Hand, Line and Sinker (0x01) | narrower: 2.05 | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Hand%2C+Line+and+Sinker%22) |
| Coconut Conk (0x02) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Coconut+Conk%22) |
| Spotlight Swim (0x03) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Spotlight+Swim%22) |
| Boulder Ball (0x04) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Boulder+Ball%22) |
| Crazy Cogs (0x05) | zoomed to 1.78: the floor's bolted edges past the cog panel | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Crazy+Cogs%22) |
| Hide and Sneak (0x06) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Hide+and+Sneak%22) |
| Ridiculous Relay (0x07) | zoomed to 1.5: the blue band over the course and the waves under it | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Ridiculous+Relay%22) |
| Thwomp Pull (0x08) | zoomed to 1.78: the halves' sky top and the course's near snow | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Thwomp+Pull%22) |
| River Raiders (0x09) | zoomed to 1.78: the river's banks at the top and bottom | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22River+Raiders%22) |
| Tidal Toss (0x0A) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Tidal+Toss%22) |
| Eatsa Pizza (0x0B) | zoomed to 1.55: the table's edges over and under the plate | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Eatsa+Pizza%22) |
| Baby Bowser Broadside (0x0C) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Baby+Bowser+Broadside%22) |
| Pump, Pump and Away (0x0D) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Pump%2C+Pump+and+Away%22) |
| Hyper Hydrants (0x0E) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Hyper+Hydrants%22) |
| Picking Panic (0x0F) | zoomed to 1.78: a strip off the top and bottom of each half, each zoomed about its own middle; each team's fruit counter at its half's top left | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Picking+Panic%22) |
| Cosmic Coaster (0x10) | fills | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Cosmic+Coaster%22) |
| Puddle Paddle (0x11) | zoomed to 1.55: the sand board's rocky top edge | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Puddle+Paddle%22) |
| Etch 'n' Catch (0x12) | zoomed to 1.78: the crayons over the notebook and the desk under it | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Etch+%27n%27+Catch%22) |
| Log Jam (0x13) | zoomed to 1.78: the sky's top and the grass's front | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Log+Jam%22) |
| Slot Synch (0x14) | zoomed to 1.78: the sky over the stands and the stage's front | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Slot+Synch%22) |
| Treadmill Grill (0x15) | narrower: 1.6 | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Treadmill+Grill%22) |
| Toadstool Titan (0x16) | zoomed to 1.78: the top of the back wall and the floor's front border | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Toadstool+Titan%22) |
| Aces High (0x17) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Aces+High%22) |
| Bounce 'n' Trounce (0x18) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Bounce+%27n%27+Trounce%22) |
| Ice Rink Risk (0x19) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Ice+Rink+Risk%22) |
| Locked Out (0x1A) | narrower: 1.45 | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Locked+Out%22) |
| Chip Shot Challenge (0x1B) | fills | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Chip+Shot+Challenge%22) |
| Parasol Plummet (0x1C) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Parasol+Plummet%22) |
| Messy Memory (0x1D) | zoomed to 1.45: the room's window and its floor's front edge | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Messy+Memory%22) |
| Picture Imperfect (0x1E) | zoomed to 1.55: the picture's top border and the brick base under the bottom pipes | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Picture+Imperfect%22) |
| Mario's Puzzle Party (0x1F) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Mario%27s+Puzzle+Party%22) |
| The Beat Goes On (0x20) | narrower: 1.8 | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22The+Beat+Goes+On%22) |
| M.P.I.Q. (0x21) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22M.P.I.Q.%22) |
| Curtain Call (0x22) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Curtain+Call%22) |
| Water Whirled (0x23) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Water+Whirled%22) |
| Frigid Bridges (0x24) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Frigid+Bridges%22) |
| Awful Tower (0x25) | zoomed to 1.78: the tops of the quarters' towers and a strip of the ground under the players | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Awful+Tower%22) |
| Cheep Cheep Chase (0x26) | narrower: 1.8 | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Cheep+Cheep+Chase%22) |
| Pipe Cleaners (0x27) | zoomed to 1.55: the tiled wall's top and bottom bands | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Pipe+Cleaners%22) |
| Snowball Summit (0x28) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Snowball+Summit%22) |
| All Fired Up (0x29) | fills | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22All+Fired+Up%22) |
| Stacked Deck (0x2A) | zoomed to 1.78: the carpet's far band, the ? marks' tops, its near edge | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Stacked+Deck%22) |
| Three Door Monty (0x2B) | zoomed to 1.55: the wall's top over the door signs and the cobbles' front | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Three+Door+Monty%22) |
| Rockin' Raceway (0x2C) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Rockin%27+Raceway%22) |
| Merry-Go-Chomp (0x2D) | fills | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Merry-Go-Chomp%22) |
| Slap Down (0x2E) | fills | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Slap+Down%22) |
| Storm Chasers (0x2F) | fills | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Storm+Chasers%22) |
| Eye Sore (0x30) | fills to 1.95: the rooms' walls, fading to black | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Eye+Sore%22) |
| Vine With Me (0x31) | zoomed to 1.55: the upper view's jungle top and the lower view's bottom | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Vine+With+Me%22) |
| Popgun Pick-Off (0x32) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Popgun+Pick-Off%22) |
| End of the Line (0x33) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22End+of+the+Line%22) |
| Bowser Toss (0x34) | fills to 2.4: the long wall where Bowser lands | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Bowser+Toss%22) |
| Baby Bowser Bonkers (0x35) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Baby+Bowser+Bonkers%22) |
| Motor Rooter (0x36) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Motor+Rooter%22) |
| Silly Screws (0x37) | narrower: 1.78 | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Silly+Screws%22) |
| Crowd Cover (0x38) | zoomed to 1.62: the desk over and under the paper | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Crowd+Cover%22) |
| Tick Tock Hop (0x39) | zoomed to 1.78: the clock's wooden case over and under its face | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Tick+Tock+Hop%22) |
| Fowl Play (0x3A) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Fowl+Play%22) |
| Winner's Wheel (0x3B) | zoomed to 1.78: the brick wall's top and the checkered floor's front | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Winner%27s+Wheel%22) |
| Hey, Batter, Batter! (0x3C) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Hey%2C+Batter%2C+Batter%21%22) |
| Bobbing Bow-loons (0x3D) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Bobbing+Bow-loons%22) |
| Dorrie Dip (0x3E) | narrower: 2.55 | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Dorrie+Dip%22) |
| Swinging with Sharks (0x3F) | narrower: 1.65 | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Swinging+with+Sharks%22) |
| Swing 'n' Swipe (0x40) | fills | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Swing+%27n%27+Swipe%22) |
| Stardust Battle (0x41) | narrower: 3.25 | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Stardust+Battle%22) |
| Game Guy's Roulette (0x42) | curtains: a room made for 4:3, drawn whole | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Game+Guy%27s+Roulette%22) |
| Game Guy's Lucky 7 (0x43) | curtains: a room made for 4:3, drawn whole | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Game+Guy%27s+Lucky+7%22) |
| Game Guy's Magic Boxes (0x44) | fills | played | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Game+Guy%27s+Magic+Boxes%22) |
| Game Guy's Sweet Surprise (0x45) | curtains: a room made for 4:3, drawn whole | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Game+Guy%27s+Sweet+Surprise%22) |
| Dizzy Dinghies (0x46) | narrower: 2.4 | auto | [search](https://github.com/n64hub/mario-party-3-recomp/issues?q=is%3Aissue+%22Dizzy+Dinghies%22) |

Not minigames: Story Mode's scenes at the castle (0x6B to 0x6F: a duel's start, its stamp, a loss) are zoomed to 2.2 about a line above the screen's middle, filling a 16:9 window with the Millennium Star at its highest and the players' feet in view, and the opening (0x7A) to 2.0 about a line above the screen's middle, the sky over the castle and the lawn's front cut, the Millennium Star's top point in view, so it fills a window as wide as the title it cuts to. The Stamp Card in them is held at 4:3, its stamps on their slots. The title, the same overlay's other entry, is held at 4:3 whatever 2D Backgrounds says, as a zoom cut the characters at its top and the copyright line at its bottom, and its picture's first and last columns are carried out to the window's sides. The star stage's board and duel results (0x4F, 0x62) are zoomed to 1.78 for the curtain and the cannon, the star over the cannon's top point cut at its highest, the curtain and the spotlight, 2D, drawn on to the cap's sides, and fill the window unzoomed for the cloud ceremony after them, whose 3D a zoom cut (`us.toml`'s hook at its start); the boot logos (0x58), each a 2D picture drawn in the screen's middle over black, are held at 4:3, the black past it going on from the black around them.
