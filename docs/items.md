# Party items

Items this program adds beside the game's own, in a Battle Royal on any of the six boards. **Party Extras** on the
General tab covers them, and the Items tab has **Party Items**, the switch for all of them, Off by default, and one for
each, On by default. With either switch over them Off, the game's items, shops and choices are its own.

| Item | What it does | Rarity | Price | How often a COM player that can use it does, ahead / behind |
|---|---|---|---|---|
| Dash Mushroom | Adds 5 spaces to this turn's roll | Common | 10 | 50% / 50% |
| Warp Pipe | Takes its player to the space of another, drawn at random | Common | 10 | 25% / 45% |
| Gold Flower | Three numbers of 1 to 10 are drawn, and it gives as many coins as they make | Uncommon | 15 | 60% / 60% |
| Super Warp Block | Its player trades places with one they pick | Rare | 25 | 15% / 50% |
| Custom Dice Block | Its player picks this turn's roll, 1 to 10 | Rare | 25 | 30% / 50% |

Ahead is 1st and 2nd place, behind 3rd and 4th.

## Where they are found

- **An item space, when Toad has it.** What he offers is drawn from his own eight and these: a common one is as likely as
  one of his, an uncommon one half as likely. A rare one is among his rare items, as likely as each of those.
- **Toad's shop.** Its list is the first three of what the game would sell, then two of these. Baby Bowser's shop and his
  item spaces, the item minigames and the hidden blocks are the game's own.

An item switched off isn't found. One already held, in a match saved before, still works. An item this version doesn't
have, in a match saved by another, is gone from its player's hand when the match goes on. Versions before the items came
don't do that.

## Online

A match goes by its host's switches, for every player (`src/game/netplay.cpp`). What an item keeps from its use to the
roll is part of the match's own state (`NETPLAY_STATE`).

## Adding one

1. Its number, at the end of the list in `patches/party_items.h`: a saved match holds these numbers, so none moves.
2. Its picture in `tools/item_icons.py`, drawn from plain shapes, and the tool run again.
3. Its entry in `items` in `patches/party_items.c`, with its words, its rarity and what it does.
4. Its switch in `src/game/party_items.cpp`, in the same order, and in `recomplauncher.json`.
5. Its row in the table above.
