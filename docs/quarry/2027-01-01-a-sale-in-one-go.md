# A sale, in one go: a draft for §12 of the plan for the key

*Quarry, 2027-01-01. On paper. It follows [the plan for the key](../ops/spikes/2026-12-28-a-key-for-the-player.md): its
§11 is a purchase, and this is what a sale does otherwise. What isn't said here is as there: the two looks, the keys held
back, what stops it, the switch that is off. What was seen on the page for selling is from round 74 (package 78), once,
with one piece of a thing that there was more of.*

## What makes a sale harder than a purchase

1. **No trader gives a thing back.** A wrong good costs runes; a wrong sale can cost the one sword there is.
2. **The runes alone don't prove it.** They fall for nothing but a purchase, but they rise for other reasons: something
   dies near by of a wound, or by a summoned spirit. With a sum that happens to fit, a sale that never was would be told
   as done, and a right one with more beside it as a wrong one.
3. **The page has empty places.** Each sort of things begins a row of its own, and the light goes to the empty places at
   a row's end as well. So the third thing needn't stand at the third place.
4. **The order is the player's.** LIKELY the page keeps the order that the player last chose for their things. Nobody has
   looked at that yet.

## What may be sold in the first version

Only what passes all of these, in a look no older than a second:

- it has a sum, more than nothing, that is known for its kind; it isn't worn, and can't be; it was never made stronger;
  its number is its own alone on the page. That is `by_hand` as Engine Support built it;
- **the player has two or more of it,** and one piece is sold for each press. So nothing there is one of can go by our
  hand, and a mistake costs one of several;
- **it is a tool or a material, of the kind that the page opens with.** LIKELY that is the page's first, so that no key
  to change the kind is needed. Whether a weapon brings the box, or a question, nobody has seen.

For everything else the button stays what it is in prealpha.26: the way into the game's own page. Our screen says which
of the two it will be before it is pressed: "Sell one for 100", or "Sell in the shop".

## Step by step, where it differs from §11

1. **Before any key:** the runes are noted, and how many of the thing the player has, from the list of what they carry,
   read whole (WHY§2204).
2. **The way in** opens the page for selling. What tells it from the one for buying is a field of its own (2 and not 1).
   A page for buying that stands there ends it: one press there would buy.
3. **To the thing.** The steps go by places, the empty ones counted: five in a row, each sort beginning a new one.
   - At every thing on the way the game's number has to be ours for that place, and at an empty place there has to be
     none. So a wrong order is found out at the first step, and not at the last.
   - Only if the order is ours. If the page keeps another, the way is to read the page's own list, if package 79 finds
     it. To go along all things until the number fits is the last resort: with forty presses in ten seconds it ends after
     seven rows.
4. **The choice and the box,** as in §11: two looks that say the same, the box says 1, one press of OK. No question with
   yes and no came. If one comes, it is the player's.
5. **It is done when the list says so:** the thing is there with one piece fewer, every other thing is as it was, and the
   runes are at least as many more as the sum. The list is read anew right after the press, and again until it has
   changed, for two seconds at most.

   | The list | The runes | It was |
   |---|---|---|
   | this one fewer | up by the sum or more | sold |
   | this one fewer | up by less, or not at all | sold, and something is wrong: nothing more until the next start |
   | another one fewer | anything | the wrong thing: nothing more until the next start, and our line names it |
   | as before | anything | not sold, and no key is pressed again |
   | can't be read | anything | not known, and our line says just that |

6. **Out again,** as in §11. The thing sold stays lit, and the list behind it has the line lit that opened the page.

## What could go wrong, in plain words

- **The wrong thing is sold.** One piece of something there was more of is gone for its sum. The rule of the number, two
  looks and the empty places that have to be empty stand against it, and one such mistake shuts it until the next start.
- **Something that is needed is sold.** The player pressed the button themselves. A thing that the game itself doesn't
  let go has no sum, and so no button. What is in the quick slots or the pouch keeps its place while one is left.
- **Two at once.** The box opens with 1 and not with all that the player has; if it says anything else, it ends there.
- **The fight, the runes at stake, the player's own key:** as in §11.

## The lock, and the trial

The page for selling has a lock of its own. That the light went right on the page for buying proves nothing here, for
there are no empty places there.

On a character made for tests, the saves copied first:

1. The light goes to a thing in the second row and back, past an empty place if there is one. Nothing is chosen.
2. One piece of something cheap of which there are three or more, sold from our screen. The list and the runes are told
   in the log as yes or no.
3. The same thing with only one left: the button says "Sell in the shop", and nothing is pressed.

## After that, each a step of its own

- **Several pieces:** the number in the box read after each press, as for buying.
- **Single things,** weapons, armour and talismans: once it was seen by hand what comes after the choice, and with a
  second press on our own screen, which names the thing and the sum. The page for these needs two more presses, for the
  next kind and the one before.
- **A weapon made stronger:** once package 79 has told whether it brings more.

## What is needed first

| What | Whose |
|---|---|
| The lit thing's own number, and that an empty place has none | Lodestar: package 79, second job |
| Whether the page keeps an order of the player's own, and where that is told | Lodestar: a question for the package after 79. In 79 a picture of the page is enough, held against our order |
| The sort of each thing, for the rows | Quarry: the count `what=apart` of the owner's next log (y1.236) |
| The list of what is carried, read at once after a press, and told against the one before | Engine Support (`OwnList`), Quarry helps |
| The steps over places with empty ones between, and the proof by the list | Engine Support (`goods_pick`), or Quarry on a branch of its own |
| The button's two words, the switch | Engine |
| The presses | Grace: none more than §11 asks for |

*Later, the same day.* The two pure pieces are built (`src/eldennet/src/sale.cpp`, commit 3d89dca6e; Engine Support joins
them to the steps of a purchase). Two things in them are finer than the table above:

- **A list counts only if its reading began after the choice,** and one that still says "as before" only half a second
  after it. What the list loses between the look before and the choice would count as gone by our hand, so that look is
  taken as late as can be.
- **A wrong thing gone has to be seen by two lists** before it shuts the sale until the next start, as everything that
  ends a purchase for not fitting does. And where the runes can't be read while the list says "this one fewer", it is
  told as sold.
