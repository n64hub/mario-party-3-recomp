**Fixed:**

- **Baby Bowser Bonkers' score boxes sit in a widescreen window's corners** ([#406](https://github.com/n64hub/mario-party-3-recomp/issues/406), thanks to clintosfan): in a window wider than 4:3, the two players' score boxes at the top stayed inside the 4:3 middle. Each now sits at its own side of the window, as in the other minigames whose HUD goes out to the edges.

- **Silly Screws' wall reaches the left of a widescreen window** ([#407](https://github.com/n64hub/mario-party-3-recomp/issues/407), thanks to clintosfan): with the camera on the leftmost screws, at the start and when a player stood on them, the left half's bottom-left corner showed black past the end of the checkered wall. The wall now goes on past it.

- **Curtain Call fills a widescreen window** ([#410](https://github.com/n64hub/mario-party-3-recomp/issues/410), thanks to clintosfan): Curtain Call was drawn narrower than 16:9, with black bars at both sides, so that the Goombas, Boos and Koopas waiting in the wings stayed out of sight. The red side curtains now reach the window's sides instead, so the picture fills the window and the wings stay hidden until each enemy walks on.
