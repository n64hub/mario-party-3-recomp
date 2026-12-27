"""Download the character mods the Additional Mods tab offers from where their makers publish them, and install them
(tools/mods/character_pack.py) into the character_mods folder beside the game's saves.

Usage:
  python -I tools/mods/get_mods.py --rom MP3.z64 --out CHARACTER_MODS [--archive FILE] [--only rosalina ...]

Each mod is fetched from GameBanana's public API (its file list, then the file), and used only if its size and MD5 are
the ones GameBanana lists for it. --archive uses a copy already downloaded instead, checked the same way. Nothing in
an archive is run: tools/mods/character_pack.py reads it.

The mods are their makers' work under their own terms (WolfGC64's Character Modpack: CC BY-NC-ND 4.0), which is why
this program downloads them for each player rather than coming with them. After installing, turn on Party Extras and each
of them in the game's Additional Mods tab; they play from the next start."""
import argparse
import hashlib
import json
import os
import subprocess
import sys
import tempfile
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
API = "https://gamebanana.com/apiv11/Mod/%d?_csvProperties=_sName,_aFiles"

# id: (GameBanana mod, the archive's file name, the pack's folder for the character, its name in the game's tab)
MODS = {
    "toad": (491140, "mp3_wolf_s_character_modpack_201.rar", "Toad over Mario", "Toad"),
    "rosalina": (491140, "mp3_wolf_s_character_modpack_201.rar", "Rosalina over Peach", "Rosalina"),
    "koopa_kid": (491140, "mp3_wolf_s_character_modpack_201.rar", "Red Baby Bowser over Luigi", "Koopa Kid"),
    "baby_bowser": (491140, "mp3_wolf_s_character_modpack_201.rar", "Baby Bowser over Luigi", "Baby Bowser"),
    "battle_t": (491140, "mp3_wolf_s_character_modpack_201.rar", "Battle T over Luigi", "Battle T"),
    "game_guy": (491140, "mp3_wolf_s_character_modpack_201.rar", "Game Guy over Mario", "Game Guy"),
}


def get(url):
    request = urllib.request.Request(url, headers={"User-Agent": "mario-party-3-recomp mod installer"})
    with urllib.request.urlopen(request, timeout=60) as response:
        return response.read()


def listed(mod, file_name):
    """GameBanana's entry for the mod's file: (download url, size, md5)."""
    data = json.loads(get(API % mod))
    for f in data.get("_aFiles") or []:
        if f.get("_sFile") == file_name:
            return f["_sDownloadUrl"], int(f["_nFilesize"]), f["_sMd5Checksum"]
    sys.exit("GameBanana no longer lists %s for mod %d" % (file_name, mod))


def checked(path, size, md5):
    with open(path, "rb") as f:
        data = f.read()
    if len(data) != size or hashlib.md5(data).hexdigest() != md5:
        sys.exit("%s is not the file GameBanana lists (size or MD5 differ)" % path)


def install(a, which):
    with tempfile.TemporaryDirectory() as work:
        archives = {}
        for ident in which:
            mod, file_name, folder, name = MODS[ident]
            if (mod, file_name) not in archives:
                url, size, md5 = listed(mod, file_name)
                if a.archive:
                    path = a.archive
                else:
                    path = os.path.join(work, file_name)
                    print("downloading %s (%.1f MB) from GameBanana" % (file_name, size / 1e6))
                    with open(path, "wb") as f:
                        f.write(get(url))
                checked(path, size, md5)
                archives[(mod, file_name)] = path
            subprocess.run([sys.executable, "-I", os.path.join(HERE, "character_pack.py"), "--rom", a.rom,
                            "--pack", archives[(mod, file_name)], "--character", folder, "--name", name,
                            "--id", ident, "--out", a.out, "--source", "https://gamebanana.com/mods/%d" % mod],
                           check=True)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--rom", help="your Mario Party 3 (USA) ROM, to install with")
    p.add_argument("--out", required=True, help="the character_mods folder beside the game's saves")
    p.add_argument("--archive", help="an archive already downloaded, used in place of downloading")
    p.add_argument("--only", nargs="*", choices=sorted(MODS), help="install only these")
    a = p.parse_args()

    if not a.rom:
        p.error("--rom is needed to install")
    install(a, a.only or sorted(MODS))
    print("Installed. Turn Party Extras on in the game's General tab and each of them in its Additional Mods tab, start "
          "it again, and pick them on the character select with Z or L.")


if __name__ == "__main__":
    main()
