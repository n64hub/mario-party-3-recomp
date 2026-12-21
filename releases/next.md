**New:**

- **Console Grain**, on the Graphics tab ([#426](https://github.com/n64hub/mario-party-3-recomp/issues/426), thanks to 91-cell for the report). A console or an emulator draws a fine grain over some 3D and effects, such as the Millennium Star's burst in the opening story. The recomp drew those smooth. **On** draws the grain as the console does: one console pixel big, in each colour, new every frame, as strong as an emulator draws it. **Off**, the default, keeps the smooth picture.

**Fixed:**

- **Bowser Toss fills a widescreen window without cutting anything off** ([#474](https://github.com/n64hub/mario-party-3-recomp/issues/474), thanks to clintosfan for the clip): since v0.2.114 it was zoomed to fill a 16:9 window. The zoom cut off the sky over Mario's half, with Bowser in it as he was spun, and the pipe under Luigi. The castle start showed a light-blue strip at the left edge and a black bar right of the red tower, and in flight the sky and clouds stopped short of the window's sides. Both halves are now shown whole, as on the console, and the sky and clouds go on to the window's sides throughout, past the castle's gate tower before the throw and all through the flight.

- **Messy Memory's split-screen bars no longer leave a dashed line** ([#500](https://github.com/n64hub/mario-party-3-recomp/pull/500), thanks to clintosfan for the fix and clips): since the room was zoomed to fill a widescreen window, the blue bars between the four players' views stayed at their old size. After the preview in the middle disappeared, a dashed blue line ran beside the bars, and with Texture Filtering at Original the bars shifted slightly and went soft. The bars now zoom with the room and stay sharp and still.
