**Added:**

- The game takes a ROM given on its command line as `--rom=<path>`, checked and stored as **Load ROM** does, so its menu offers **Start Game** straight away. A file that isn't the USA ROM is refused, and the menu asks for one as before.
- `recomplauncher.json` asks for the ROM in RecompLauncher's Easy Setup and passes it to the game that way. The launcher checks the cartridge's code (`NMVE`) when you pick it, and marks a copy that matches the known good dump (CRC32 `b7445ddc`) as verified ([#377](https://github.com/n64hub/mario-party-3-recomp/issues/377), thanks to Francoporto).
