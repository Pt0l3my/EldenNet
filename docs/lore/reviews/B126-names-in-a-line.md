# B126: the names a line may call somebody by

Lore, 2026-12-26, agreed with the Engine session (e594, K965). Found while the scenes of V53 were built.

The model that picks whom a line is for gets no names: a name in the line is put to the label of its person. Two
faults stood in that, both read in the prompts themselves:

- Only the whole name on screen was put to its label. "Nepheli, how is your arm?" went out as it was, since she is
  shown as Nepheli Loux. The model saw a name that none of the sentences on those present holds, and could only guess.
- D's one letter was found inside "I'd" and "you'd".

Now, on `feat/lore-names`, for the Engine session to take alone:

- A person answers to the name on screen, to every name of their road in our own files, and, of a longer name of ours,
  to each capitalised word of five letters or more. Titles, trades and words of kin never count alone.
- What two of those present would both answer to is nobody's.
- A hyphen is as good as a space. A name of one letter counts only as a capital, and never in "I'd" or "D'you".

The other places that read names in a line were looked through as well, and hold no such fault. The knowledge pick goes
by topics, where "Nepheli" alone stands as a topic of its own (V50: 48 of 48 names found, on both models). What a
person remembers of others goes by their ids. The label that a model may set before its answer ("Nepheli:") is taken
off for the whole name only, but in 9,076 replies of our runs no model wrote one.

Over the 3,350 lines of our test sets, the only wrong hit found for a single word is "Haight" in "Fort Haight", which
points at the fort's own lord; it stays. V53 is built with this mend in.
