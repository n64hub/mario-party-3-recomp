**New:**

- **Input Lag**, on the Graphics tab. **Reduced**, the default, shows each frame at the screen's next refresh after the game has drawn it: in minigames on a 60 Hz screen, what you press now shows on screen a median of 14 ms after the game reads the controller, where it took 37 ms. The game still runs at its own 30 frames a second. **Original** keeps the console's waits for its screen refreshes.

**Fixed:**

- When the minigame roulette's hand wraps from the last name back to the first, it and the green highlight now jump straight there, instead of sliding up the list and stopping for a moment over the middle name. A step of one name still glides. Checked through a whole spin on Chilly Waters: on v0.2.52, all 6 frames drawn during a wrap had the hand and the highlight on the middle name, and with this fix, all 8 had them on the first name.
- In Locked Out with Expand, the Boo that closes and opens the picture between rooms keeps its round outline. It was cut off by straight upright edges as it shrank and grew, since only the shape's 4:3 middle was sized and drawn for the wider window. It is now made larger for the wider window and drawn whole. Checked at 1920x1080 through the wipes of a whole round: on v0.2.50, 10 of 15 frames of the Boo partly closed ended in a straight edge 98 to 322 lines tall (of 540 in the capture), and with this none, the tallest end of the shape 56 lines ([#230](https://github.com/n64hub/mario-party-3-recomp/issues/230), thanks to clintosfan).
