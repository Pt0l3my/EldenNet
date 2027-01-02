# Entries for the reasoning log

Drafts by Lore for `docs/REASONING.md`, which the Engine alone writes and numbers. An entry goes from here once it is
numbered there.

The last numbered one is WHY 2211 (2027-01-01).

**2027-01-01 · FACT · A line on a death that leaves out who died is taken for any ruler asked about.** `#lore #prompt`
refs: V132, V131, WHY 2211

Since B242 the news names the castle whose lord is dead. That kept it out of questions on the castle in the snow, but
not out of those on a castle in a marsh or on the king: 27 of 50 such replies on A and 17 of 50 on D still gave it. A
place alone isn't enough, since "the one who ruled" fits every ruler. V133 tries the lord's name, and a heading that
says the line is news.

**2027-01-01 · FACT · "Who rules ...?" found the lord of the land at hand, even when it named a castle elsewhere.**
`#lore #search` refs: B245, B241, B232

Words that stand for the land at hand, such as "who rules" and "the gate", are left out once the talk names another
land. A place told by its land alone ("the castle in the snow") has no name in it, so they weren't, and four of five
speakers were given their own land's lord. Such phrases are listed in `whole_names`; one that is a place of another
land now counts as a name.

**2027-01-02 · FACT · Players tell a land by its look, and a search that waits for its name answers with the land at
hand.** `#lore #search` refs: B246, B232, B245

"What is the village in the snow?" found whichever village stood nearest to the speaker. The library's words for what
stands around ("village", "any caves", "merchant") now follow six looks as they follow a land's name: the snow, the
plateau, the red land, the peninsula, the mountain, the lake. The harm is in the sentence before the question ("I spent
a night in the snow. Who rules this land?"), so the look counts only in the sentence that asks.

**2027-01-01 · FACT · A bare word for a place means the one the speaker has just spoken of, not the one at hand.**
`#lore #search` refs: B243, B140, V131

"The castle" means the one that stands in the land where the two are (B140). Whoever has just invited the Tarnished to
a house elsewhere means that house: fifteen of 23 questions put to such a speaker brought the lines on another house of
the same kind, which happens to stand near. The speaker's own standing line tells which is meant, when it holds the
place's name. Over 13,450 other questions nothing changes.

**2027-01-02 · FACT · A speaker with one line on a subject gives it as the answer to any question on that subject.**
`#lore #prompt` refs: V133, B247, B182, V95, V94

Asked who lives in a castle he has no word on, a speaker who had heard of one castle's dead lord gave that lord in 60 of
60 replies of two models. Naming the lord, or calling the line news, changed nothing. Where the speaker had a line of
their own on the place, the name did help: 2 of 10 became 9 on the smaller model. So the wording of the line isn't the
fault. The prompt has to say that the thing asked about is unknown, as it already does for a name nobody knows.
