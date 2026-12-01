**Fixed:**

- In Frigid Bridges, a thin dark line showed across the ice bridge where one of its blocks met the next, in frames drawn between the game's, in a window above 30 fps. A block that moved a hair and turned back was taken as having jumped and drawn at its new place while the block beside it was drawn partway, so the two came apart for that frame. The bridge now stays in one piece ([#135](https://github.com/n64hub/mario-party-3-recomp/issues/135)).
- On the RESULTS screen, a thin row of coloured specks showed under the bevel of the 1st to 4th rank boxes at high resolutions. Their bottom edge is now clean ([#131](https://github.com/n64hub/mario-party-3-recomp/issues/131), thanks to clintosfan).
- In Frigid Bridges, in a window wider than 4:3, the line between the left and right players' quarters sat off the window's middle: the right quarters started closer to it than the left ones ended (2 px against 6 at 1920x1080). The line is now centred.
