**Fixed:**

- On the RESULTS screen, the bevel along the bottom of the 1st to 4th rank boxes is its full height again at resolutions above the console's. v0.2.43's fix for the row of specks under it squeezed each box's picture by a 48th to keep it off the row past its edge, which took about half a texel off the bevel (6 rows of the flat grey at 4K instead of 13). The texture's tile now ends at its last row, so the box is drawn as the game draws it, and the specks stay gone ([#131](https://github.com/n64hub/mario-party-3-recomp/issues/131)).
