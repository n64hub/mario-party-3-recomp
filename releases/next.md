**Fixed:**

- **Online play doesn't repair a match that needs no repair** (online play is shown only with `MPNET_ONLINE=1`): now and then the game found the two PCs different in the middle of a match and copied a few bytes from one to the other, though they were in step. A sound had ended a moment earlier on one PC, and the game had left its list of the sounds playing in memory the check reads. It no longer leaves it there.
