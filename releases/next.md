**Fixed:**

- **Sound effects in online play stop and fade on the right voices after a repair** (online play is shown only with MPNET_ONLINE=1): the voice each copy's own sound player started for a sound effect was compared between the copies in a match, so the check flagged a difference that wasn't one, and a repair copied one copy's voices onto another, whose stops and fades then went to the wrong sounds. Each copy now keeps its own.
