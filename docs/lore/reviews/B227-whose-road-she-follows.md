# B227: whose road she follows

2027-01-01, Lore. Found while looking at what Millicent finds on her own matter: "Who is Malenia?" found nothing with
her at any stage. Her own lines name Malenia from the plateau on, as the game has her do, but the library's lines on
Malenia, on the battle in Caelid and on how the rot came were shut to her for good.

They were shut because her tie to Malenia is her road's reveal. That is so of one thing only, that they are of one
blood. Whom she follows, and that she would like to meet her, she says on the Altus Plateau of her own accord, and in
the snows she says where she believes her to be (the wiki's page on her, read today).

## What changed

- **Four ties open at `on_plateau`:** the battle in Caelid, how the rot came, Malenia, and that her knight carried her
  away. That Malenia was born with the rot stays shut: nothing shows that Millicent knows it.

- **Her line for the snows** says by what way she means to go: a fort beyond the valley's ruins, whose master had a
  medallion that opens the way to the Haligtree.

- **That they are of one blood** stays where it was, at the tree, in her note `me_blood`.

## What was looked at beside it

The 35 ties in 13 personas that are shut for good (`when = ["false"]`), each read with its line and its reason. The 29
of the other twelve keep a line told as of a stranger from the one it is about or from somebody near to them, who have
lines of their own for it or keep it to themselves. None of them is a thing that the game has its keeper tell later.

## Checks

- The whole set of 140 tests in an optimised copy of the tree: 139 passed. The 140th (`en_tools_speed_package`) asks git
  for the head, which the copy hasn't; it passes in the real tree.

- Lint: no error over the 14 and the 305 states, 62 warnings of the known kind. Encyclopedia check: no fault.

- New test talks: `b227-her-road`, `b227-in-the-snow` and, for what she does not tell before, `b227-in-the-church`.

- Golden files: `unlock/millicent.txt` alone.
