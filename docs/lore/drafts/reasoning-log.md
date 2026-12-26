# Entries for the reasoning log

Drafts by Lore for `docs/REASONING.md`, which the Engine alone writes and numbers. An entry goes from here once it is
numbered there.

### Whoever has as many standing lines as a turn holds is told nothing

`2026-12-26` · FACT · `#pick` `#knowledge` · refs: KN14, KN21, B142, B149, V76

A turn holds ten lines of knowledge, and those that always stand are counted first. One person had six and four more
from a certain step on: from then on the library never told them anything, whatever a question named, and no test
showed it, for a missing line looks like a person who does not know. It was found by a reader who asked when the list
can be empty. The lint counts them now (KN21): a character's `knows` and `knows_when` are at most six together. The
same empty list was read at its end and stopped the process.

### Blind lines say how often a word list is right, and a reader who tries to trip it says why it is wrong

`2026-12-26` · METHOD · `#talk` `#method` · refs: B148, B150, B152

The signs for an asked deed had been tried on 600 lines of ordinary talk that nobody had read, and took 3 wrongly. A
reader who knew the list and wrote lines to trip it found 13 at once, and the 54 sayings I then wrote in the same
manner were taken 26 times. Neither figure is wrong: the first says what players mostly type, the second shows which
causes are left (verbs that take any part of the body, sayings that begin as an asking does). One wants both, the blind
lines for the figure and the tripping ones for the mend. A third reading, blind again, showed what neither had: the
commonest asking of all, the hurt told first and the help asked after it, was not known. Two of the 420 askings of the
first sets had been of that kind, and were passed over as two misses among fifty. A miss is worth reading for its kind,
not only for the count. After the fourth reading the work was ended: seven gaps mended by cause found 2 of 12 new
askings, as many as before the mend.

### A refusal in the talk holds by itself

`2026-12-26` · FACT · `#prompt` `#talk` · refs: V75

Asked to come along or to lend a weapon, refused, and asked once more by a line that names no deed ("why not? it isn't
far"), nobody gave in: 0 of 96 replies on two models, though that turn had no sentence on the deed. The person's own
refusal stands in the talk, and the model keeps to it. So the sentence is needed once, on the turn that asks.

### A line kept from somebody because it is their own makes the prompt deny it

`2026-12-26` · FACT · `#knowledge` `#prompt` · refs: B133, B151

For a name that nothing in the prompt speaks of, the prompt says that the person knows nothing of it. A line about
their own kin, told as strangers tell it, is rightly kept from them, and with it goes the last mention of the name. A
mother was so told that she knows nothing of her son. Asking every title of the encyclopedia of everybody, with the
engine's own code, showed all such cases at once. Whoever keeps such a line away has to look whether the file itself
still names the person or the place.
