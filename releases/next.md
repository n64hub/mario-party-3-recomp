**Changed:**

- Texture Filtering, on the Graphics tab, is Nearest by default: every texture is drawn sharp, its pixels square, 3D models' too. Original, the default before, draws each texture as the console does, most sprites and backgrounds sharp but some of them, and most 3D models, smoothed.
- Settings are saved only where you changed them, on Windows and Linux as on the web, so a later change to a default reaches you too. A settings file from an earlier version is read with Texture Filtering at Nearest: if you had chosen Original, choose it again on the Graphics tab.

**Fixed:**

- In the Duel minigame End of the Line, no thin line of sky runs across the dirt and rails any more, and no blue band flashes at the top of the screen at START. The track is two pieces that the game moves along and puts back in turn, and each one ended a unit short of the next: on the console that gap is under a pixel, but at a higher resolution it showed as a line, and at START the far piece's end came into view at the top. The pieces now overlap a unit and are put back a little earlier. Checked at 1920x1080: the release drew such a line in 77 of 234 frames of the run and the band for 10 frames at START, and with this change none in 1,200 frames ([#274](https://github.com/n64hub/mario-party-3-recomp/issues/274), thanks to 91-cell).
