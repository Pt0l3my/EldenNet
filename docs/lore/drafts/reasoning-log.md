# Entries for the reasoning log

Drafts by Lore for `docs/REASONING.md`, which the Engine alone writes and numbers. An entry goes from here once it is
numbered there.

### A bare word such as "castle" belongs to the land that was written first

`2026-12-26` · FACT · `#library` `#talk` · refs: B140, unit_select.cpp

The first lands' places answer to one plain word ("castle", "storm", "soldiers"), because nothing else stood in the
library when they were written. In a later land the same question then gave the first land's line, and the right line,
though it was there, stayed away. A check that counts "a line was found" doesn't see it: of 139 talks in the later
lands, 37 held another land's place and 27 a place of the land at hand. Count whether the line is of the right place.

### A lookup that writes to a shared table changes what others read from it

`2026-12-26` · FACT · `#library` `#method` · refs: B140, unit_select.cpp

The pick keeps the search words it has matched, and reads from the same table whether the question names a thing.
When the rule for the land at hand looked its own words up there, a smith asked "Did you ever have knights of your
own?" lost his notes on himself, since "knights" was now a thing named. The counts by land didn't show it; reading
every turn that had lost a line did. The rule keeps a table of its own.
