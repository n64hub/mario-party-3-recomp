**Fixed:**

- **Baby Bowser Bonkers' score boxes sit in a widescreen window's corners** ([#406](https://github.com/n64hub/mario-party-3-recomp/issues/406), thanks to clintosfan): in a window wider than 4:3, the two players' score boxes at the top stayed inside the 4:3 middle. Each now sits at its own side of the window, as in the other minigames whose HUD goes out to the edges.

- **Silly Screws' wall reaches the left of a widescreen window** ([#407](https://github.com/n64hub/mario-party-3-recomp/issues/407), thanks to clintosfan): with the camera on the leftmost screws, at the start and when a player stood on them, the left half's bottom-left corner showed black past the end of the checkered wall. The wall now goes on past it.

- **Curtain Call fills a widescreen window** ([#410](https://github.com/n64hub/mario-party-3-recomp/issues/410), thanks to clintosfan): Curtain Call was drawn narrower than 16:9, with black bars at both sides, so that the Goombas, Boos and Koopas waiting in the wings stayed out of sight. The red side curtains now reach the window's sides instead, so the picture fills the window and the wings stay hidden until each enemy walks on.

- **Aces High's hearts and item boxes reach the widescreen edges, and the winner's view stays inside the black line** ([#413](https://github.com/n64hub/mario-party-3-recomp/issues/413), thanks to clintosfan): in a window wider than 4:3, each player's hearts and Bullet Bill box stayed at the edges of the 4:3 middle, over the 3D. They now sit at the window's edges, the same distance in from them. As the winner's view grew to fill the screen, its picture could run well past the black line along its edge, which left a second seam beside the line. The view's edge now stays on the line all the way.

- **Messy Memory's glove cursors stay clean as FINISH shrinks them** ([#409](https://github.com/n64hub/mario-party-3-recomp/issues/409), thanks to clintosfan): at high resolutions, when FINISH was announced and the four glove cursors shrank away, a faint dashed white line showed just right of and below each glove. The gloves now shrink away clean.

- **Game Guy's Roulette's spinning shell goes quiet when it stops** ([#418](https://github.com/n64hub/mario-party-3-recomp/issues/418), thanks to clintosfan): since v0.2.99, the whirring of the spinning Koopa shell kept its pitch as the shell slowed and kept looping after it came to rest, through the results. The whir now winds down as the shell slows and stops when it rests, as on the console.
