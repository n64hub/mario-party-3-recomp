**Fixed:**

- Above 30 fps, the camera in Hey, Batter, Batter!'s opening no longer hitches as it sets off: not on the sweep onto the batter, the pan and zoom onto Baby Bowser, or the pullback to the play angle. In a camera's first moving frame, the picture shown between two game frames was the next game frame, so the view held for a frame and then jumped. It is now drawn halfway: at 60 fps, the pan's first in-between moved 44 of its 46 moving parts of the picture partway, where before all 46 held ([#231](https://github.com/n64hub/mario-party-3-recomp/issues/231), thanks to clintosfan).
