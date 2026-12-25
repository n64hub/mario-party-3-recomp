**New:**

- **Fast-Forward, a button to hold**: the right bumper, or Tab on the keyboard, plays the game three times as fast while it is held, its sound too, for the computer players' turns or an event seen many times. It can be bound to another button on the Controls tab, and does nothing in online play.
- **Fast-Forward Speed and Fast-Forward Button, on the General tab**: how fast it is, 2x, 3x, 4x or 5x, and whether the button is held (Hold) or pressed once to turn it on and again to turn it off (Toggle).

**Changed:**

- **The pad's B is the game's B**: it was the pad's X, as B sits on the N64's pad; the two have traded places, so X is C Right. The right bumper, a second C Down before, is Fast-Forward. A player who has played before keeps their bindings: Reset to defaults, on the Controls tab, gives these.

**Fixed:**

- **Online play doesn't repair a match that needs no repair** (online play is shown only with `MPNET_ONLINE=1`): now and then the game found the two PCs different in the middle of a match and copied a few bytes from one to the other, though they were in step. A sound had ended a moment earlier on one PC, and the game had left its list of the sounds playing in memory the check reads. It no longer leaves it there.
