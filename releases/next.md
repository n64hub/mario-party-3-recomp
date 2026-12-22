**Fixed:**

- **Log Jam's background has no lines across it in widescreen** ([#466](https://github.com/n64hub/mario-party-3-recomp/issues/466), thanks to clintosfan for the report and screenshot): zoomed to fill a wide window with smooth texture filtering, the hills, trees, bushes and grass behind the players showed a thin line and a shifted band every few rows. Those rows now join smoothly.

- **No wrong patch of map on a board for a frame**: a part of a board's background that had just come into view was sometimes drawn for one frame with a piece from another part of the map (in Mario Party Trinity, a column of wrong tiles at Western Land's left edge as the first turn began). Each part is now unpacked before it is drawn.
