# B215: what the scrolls and prayer books hold

Written on 2027-01-01 for `knowledge/lore/powers/writings.toml` on feat/lore. Three sorcery scrolls and eight prayer
books can be brought to a teacher, who then teaches what stands in them. The library said that some teachers can read
one, and nothing of what any of them holds. So whoever was asked what stands in the fire monks' book had its name to
go by, and made the rest up, as V123 showed for the lessons.

## The lines

One line to a scroll or book: its name, and what each of its lessons does. The name of the book finds it, and so does
the name of each lesson. None of these lines counts among the words that find other lines (`by_name`).

| Line | Level | Who holds it | Text |
|---|---|---|---|
| `scrolls#royal_house` | 0 | sorcery, learned (rumour), tarnished (rumour) | The royal house scroll holds two Carian sorceries. Glintblade phalanx sets a row of bright blades in the air above the caster, where they wait until a foe is near. Carian slicer gives the caster a sword of light for one fast cut after another. |
| `scrolls#academy` | 0 | sorcery, learned (rumour), tarnished (rumour) | The academy scroll holds two sorceries. Great glintstone shard throws a bigger bolt than the pebble does. Swift glintstone shard is quicker to cast than the pebble, and strikes less hard. |
| `scrolls#conspectus` | 0 | sorcery, learned (rumour), tarnished (rumour) | The conspectus scroll holds two hard sorceries. Glintstone cometshard is one heavy bolt, far stronger than the pebble, and stronger still when it is held back. Star shower lets six stars loose at once, and they follow wherever a foe goes. |
| `books_of_fire#fire_monks` | 0 | faithful, tarnished (rumour) | The fire monks' prayer book holds two prayers. O, flame lets one burst of fire out of the hand, and the longer it is held back, the bigger. Surge, o flame pours out fire for as long as the prayer is kept up. |
| `books_of_fire#godskin` | 0 | faithful, tarnished (rumour) | The godskin prayer book holds two prayers of the apostles. Black flame throws a ball of black fire, and black flame blade wraps a weapon in it. Whoever it strikes goes on losing strength for a moment after. |
| `books_of_the_fingers#two_fingers` | 0 | faithful, faction:two_fingers, tarnished (rumour) | The Two Fingers' prayer book holds two prayers that help friends close by as well as the one who prays. Lord's heal mends even grave wounds. Lord's aid cures poison, and eases what would bring on bleeding or sleep. |
| `books_of_the_fingers#assassins` | 0 | faithful, faction:two_fingers, tarnished (rumour) | The assassin's prayer book holds two prayers. Assassin's approach makes footsteps silent, and a fall lighter. Darkness spreads a dark veil, and whoever it touches loses sight of the one who prays for a while. |
| `books_of_the_capital#principia` | 0 | faithful, faction:golden_order, home:leyndell, learned (rumour), tarnished (rumour) | The Golden Order Principia is a hard book, and its two prayers ask for a scholar's learning. Radagon's rings of light sends out a golden ring that strikes many foes at once. Law of regression ends every ailment and every spell on whoever is near, and shows what goes in disguise. |
| `books_of_the_capital#dragon_cult` | 0 | faithful, faction:golden_order, home:leyndell, learned (rumour), tarnished (rumour) | The dragon cult's prayer book holds three prayers. Lightning spear is thrown, honed bolt comes down on a foe's head, and electrify armament puts lightning on a weapon for a minute and a half. |
| `hidden_books#giants` | 1 | the two who read any prayer book, each by a tie; from `reached('mountaintops')` | The giant's prayer book holds two prayers of the fire giants, and hardly a cleric knows that there is such a book. Giantsflame take thee throws one great ball of fire. Flame, fall upon them throws a dozen small ones at once. |
| `hidden_books#ancient_dragons` | 1 | the two who read any prayer book, each by a tie; from `reached('farum_azula')` | The ancient dragon prayer book holds two prayers of red lightning. Ancient dragons' lightning spear goes into the earth, and the lightning runs out from it on every side. Ancient dragons' lightning strike reaches farther the longer the prayer is held back. |

## What was weighed

- **Two books hardly anybody knows of.** One lies in the giants' mountains and the other in the dragons' city. Their
  lines go to the two people who can read any prayer book, and only once the Tarnished has stood in that land, since
  nobody can bring either book before. Asked earlier, they have the line that some teachers can read a book brought to
  them, and no more.

- **The law of regression undoes disguises.** The line says so, because that is what the prayer does. Where that
  matters is nobody's to tell, and stands in no line here.

- **Who can read which** isn't said by the lines: each teacher's own list says already whether a scroll or a book is
  read there (B95).

- **A book without a name.** "What's in this book?" brought nothing. It now brings the line that some teachers can
  read one.

- **The old notes** that a merchant sells had no line of their own. Now one says what such a note is good for.

## Checks

- The usual 21,740 turns: one changed, and harmlessly.

- Four test talks (`b215-books-*`: Corhyn, Sellen, Kalé, Miriel) find the right scroll or book, and no neighbour's.

- The whole run is the one of B220's sheet: core tests, lint, every test talk.

Put to no model: it is the same kind of line as the lessons', and V123 had 96 of 96 of those right.
