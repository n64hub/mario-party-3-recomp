**Fixed:**

- **A board's 2D backgrounds** (its opening with the host and the turn order) were drawn half a game pixel right of centre, as the game itself draws them, and a hair narrow: at 4:3 the left bar was 2 pixels wider than the right, and with 2D Backgrounds on Zoom to Fill a black strip ran down the window's left edge. They are now drawn centred and to both edges.
- **Three Door Monty** in a widescreen window: the Z and A doors' shutters, their dark openings and the players running into them now line up with the doorways painted on the castle's wall. The wall was stretched to the window's width while the doors and players kept their shape, so only the middle door matched ([#290](https://github.com/n64hub/mario-party-3-recomp/issues/290)).
