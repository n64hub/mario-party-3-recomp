**Fixed:**

- **An arm or leg that swings far moves with the rest of the body** (found with [#312](https://github.com/n64hub/mario-party-trinity-recomp/issues/312)): when a character set off, stopped or turned back in the middle of a swing, a frame drawn between two of the game's own could show an arm or a leg already in the next pose while the body was still on its way there. The whole character now moves together in those frames.
