**New:**

- **Input Lag**, on the Graphics tab. **Reduced**, the default, shows each frame at the screen's next refresh after the game has drawn it: in minigames on a 60 Hz screen, what you press now shows on screen a median of 14 ms after the game reads the controller, where it took 37 ms. The game still runs at its own 30 frames a second. **Original** keeps the console's waits for its screen refreshes.

**Fixed:**

- When the minigame roulette's hand wraps from the last name back to the first, it and the green highlight now jump straight there, instead of sliding up the list and stopping for a moment over the middle name. A step of one name still glides. Checked through a whole spin on Chilly Waters: on v0.2.52, all 6 frames drawn during a wrap had the hand and the highlight on the middle name, and with this fix, all 8 had them on the first name.
