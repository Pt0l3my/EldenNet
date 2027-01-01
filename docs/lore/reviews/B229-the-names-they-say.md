# B229: the names they say

2027-01-01, Lore. B228 showed that "What do you know of the Prince of Death?" finds nothing with Rogier, who uses that
name in the game. So the question was turned round: which names does each character use in the game, and can they say
anything of them with us?

## How

The wiki's pages on 42 characters were read by a script that gives out names alone, no sentence. Each name was put to
its own character as "What do you know of ...?" at every state there is a test talk for: 20,429 questions. Where a
name found nothing at any state, and the character's own notes don't speak of it either, it was looked at by hand. Most
of what was left is the page's own furniture, arms and armour, and names kept back on purpose (B210).

## What changed

- **Who Ranni is** was told by nobody, not even by Blaidd, Iji and Seluvis, who serve her. New entry
  `figures.carian.ranni`, from the meeting in her tower on, where the book gives her true name as well: for her people
  and for Jerren as known, for the learned and the sorcerers by hearsay. It says nothing of her road.

- **The Prince of Death:** a part `title` of the entry on Godwyn, for those who study death, and for the learned by
  hearsay. Fia keeps silent on him until she lies beside him, as before.

- **An Empyrean:** Ranni's note on her past uses the word now, once she has told it. Iji may speak of whom the Fingers
  choose from the stage on where he explains the gaoling by it himself; until then it was shut to him for good.

- **Aeonia** by itself finds the swamp, for Gowry and Millicent. "Lake of Rot" finds that swamp only in Caelid: it is
  the name of another lake, under the earth.

- **The flame of ruin** finds the giants' flame.

- **The furled and the wizened finger:** the line on gold signs says what they are drawn with, and the one on messages
  has the finger's own name.

## Looked at and left

- Names kept back on purpose (B210): Azur, Lusat, Maliketh.
- "Shabriri grapes" with Hyetta: a change to what she says at every meeting, so it has a sheet and a test of its own
  (B230, V126).
- What Enia's page lists: the arms made of remembrances, which she sells by the game's own list.

## Measured

| | Turns | Changed | Questions |
|---|---|---|---|
| The names, each to its own character | 20,429 | 150 | 20 |
| The usual questions | 21,740 | 127 | 18 |
| The newcomer's and the later game's | 7,588 | 43 | 12 |

Two first wordings were changed for what this showed. "General" and "Caria" in Ranni's line made both words so common
in the library that they no longer found Radahn's host and the manor. And a part of its own for the furled finger came
along with every question on the Tarnished; now it is a half-sentence in the line that was there.

## Checks

- The whole set of 140 tests in an optimised copy of the tree: 139 passed. The 140th (`en_tools_speed_package`) asks git
  for the head, which the copy hasn't; it passes in the real tree. B229, B230 and B231 went through it together.
- Lint: 0 errors and 0 warnings over the 14 states; 0 errors and the 62 known warnings over the 307 of the test talks.
- New test talks: `b229-prince`, `b229-her-name` (four speakers) and `b229-by-name` (two).
