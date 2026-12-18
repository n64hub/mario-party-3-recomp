**Fixed:**

- **Swinging with Sharks' shark swims smoothly at high frame rates** ([#415](https://github.com/n64hub/mario-party-3-recomp/issues/415), thanks to clintosfan): at refresh rates above 30 Hz, the shark Baby Bowser rides, and Baby Bowser too, hitched about every quarter of a second. They held still for a few frames, then jumped ahead, each time a ripple of the shark's wake appeared. They now glide on every frame drawn, like everything around them.
