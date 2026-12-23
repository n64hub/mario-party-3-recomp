**Fixed:**

- **The Party Mode menu slides evenly again** (thanks to clintosfan for [the report and clips](https://github.com/n64hub/mario-party-trinity-recomp/issues/334)): since v0.2.125, at 60 Hz and above, the castle behind the menu stood still and leapt by turns as you moved from one star to the next. It now moves by even steps, as it did in v0.2.124.
- **Ridiculous Relay's button bubble hops cleanly** (the same report): the A or B bubble was drawn halfway between its two places on every hop. A picture that changes as it moves is no longer drawn on the way there.
- **Thwomp Pull's ropes stay whole**: at 60 Hz and above, a rope still came apart for a moment at each pull, the middle one into crooked pieces or the left one with a gap. All three now stay in one piece from the Thwomp to the player's hands.
- **Quitting is safer**: the game's own threads could still be running as the program closed, and could crash it on the way out. The program now ends before anything they use is taken away. We saw the crash in quick start-and-quit tests of other recompilations built the same way, on Linux, and have not looked for it in this game itself.
