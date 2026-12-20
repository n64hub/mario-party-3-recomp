**Fixed:**

- **Messy Memory's items sit on their shelves in a widescreen window** ([#479](https://github.com/n64hub/mario-party-3-recomp/issues/479), thanks to clintosfan for the report): the room is zoomed to fill the window, but the items on its shelves and floor, their shadows and the players' gloves were still drawn at their 4:3 places, so the items stood lower than the shelves and nearer the middle of each quarter, and grabbing one felt off. They are now zoomed with the room. The black bars past an aspect of 1.45 are unchanged: past that the zoom would cut the players and the cards at the front of the room.

**Changed:**

- **Picture Imperfect fills more of a widescreen window** ([#478](https://github.com/n64hub/mario-party-3-recomp/issues/478), thanks to clintosfan for the screenshots): with 2D Backgrounds on Zoom to Fill it was zoomed only to 1.45, which left wide black bars beside it in a 16:9 window. It now zooms to 1.55, as Pipe Cleaners does, held toward the top so the top quarters' ! blocks stay whole; only the picture's top border and the brick base under the bottom pipes fall past the window's edges, and the players stay on their pipes in all four quarters.
