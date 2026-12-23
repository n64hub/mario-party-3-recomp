**Fixed:**

- **The Bowser Event's green bar steps from row to row** (found with [#218](https://github.com/n64hub/mario-party-trinity-recomp/issues/218)): as Bowser's list of minigames spun, the bar, the highlighted name and the hand were drawn between two rows in the frames between the game's own, at 60 Hz and above. They now stand only on the rows. The minigame roulette's bar did the same again from v0.2.116 on, and doesn't any more.
- **Mario's Puzzle Party's clouds stay in their own places** ([#414](https://github.com/n64hub/mario-party-3-recomp/issues/414)): a cloud in the sky could again be drawn sliding across from where a tiny one had been, for a frame or two at a time.

**Improved:**

- **The renderer and the engine Mario Party 2's black lines were fixed in** ([#327](https://github.com/n64hub/mario-party-trinity-recomp/issues/327)): a background drawn in strips that shakes, scrolls or zooms is matched strip by strip in the frames drawn between the game's own. The scenes of this game that were compared, the party setup and three minigames among them, look as they did.
