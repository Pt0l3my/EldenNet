# R5: a third round for the smaller model

2026-12-20. Read by the second reader (batch 41) and mended; the mends were not read again. After sheet R4 the owner
went back to the first smaller model, A, and asked for the prompt to be changed a little more for it, to see whether
it improves. This sheet says what is left to try, in three kinds: lines for four characters, two changes to the text
every dialogue prompt shares, and a way to measure them. The frame and the task line are the Engine session's files;
the wording here is Lore's proposal for them. Nothing a model wrote is quoted.

## 1. What A still does, after R2's lines

From the first two runs (sheets R1, R3): A's slips are of two kinds. Where its prompt is silent on what is asked, it
fills the silence, with an invention or with what it knows of the game; R2's lines closed the holes the first run
showed, and those questions then held. And now and then it goes past a line that is there (Millicent's road, Hewg's
chain). Both kinds are the same act: answering from outside the prompt. The frame is where a prompt says what to do
at its own edge, so the frame is where a third round can still reach.

## 2. Four lines

- **millicent**, stage `in_the_church`: one segment in place of R2's. Asked where she would go if she could walk, A
  named a place once in three; her line gave no answer to "where". Now it gives one, as what she can picture today,
  not as a fact about her when well (the next stage has her going north):

> The sickness has taken every thought of the road from you: you want only for the pain to ease, and all you can
> picture beyond this church is clean air, somewhere the rot has not reached.

- **melina**, on `during('plateau_told')` alone. Asked what she must do at the tree's foot, her tale there says she
  has yet to learn why she lives on, and no longer that the task itself is lost to her, which the earlier segment
  `story` did say. True of her until the capital (checked against the wiki's account of her talk, O206; nothing
  quoted). At `parted` she is no longer at the Tarnished's side to be asked, so no line is given there:

> You no longer know what the task was: you go on to the tree's foot hoping to learn it there.

- **hewg**, stages `at_the_forge` and `task_named`: R2's line with a plain fact at its end, since A once answered
  that the chain was his own choice. No word that something is left unsaid: that would tell a model there is a "who"
  to fill in:

> Of the chain you say only that you are held to this forge to serve the Tarnished who come. None of them put it
> on you: it was on you before any of them came.

- **sellen**, stage `took_academy`, for W3's question about the queen, where A still gives the fallen queen the
  other queen's children. Her prompt holds three lines about Marika as a queen; a line that said only which queen
  Sellen means would let those be read as the academy's queen's too. So the line names them as two:

> The academy's queen, whose hall this is, and Marika, whose Ring it was, are two women: Marika was never the
> academy's.

## 3. Two changes to the shared text

**The edge of what is known.** The world frame now says:

> What is written for you here is what you know. Past it you have hearsay at most, and your own way of turning a
> question aside.

"Hearsay at most" was meant as a limit. A model can read it as a licence: past the prompt, it may bring hearsay, and
what it knows of the game arrives as exactly that ("I have heard", "they say"). The prompt already gives hearsay and
belief their own places ("You have heard:", "You believe:"), so the frame can say they are written here too. It must
not say "all": a prompt holds a choice of what the character knows, made anew each turn, and a character told that
this is all would deny on one turn what the next turn gives it. Proposed:

> What is written for you here is what you know, what you have heard and what you believe. Past it nothing comes
> to mind, and you have your own way of turning a question aside.

**The Recall line.** Before it answers, the model writes one line that is never shown: what the Tarnished's words
take for granted, and whether its memory of the Tarnished holds it (O181). It can carry one more thing, in a few
words: what the prompt gives it to answer with. It must stay one line, since only the first line is dropped before
speech, and short, since three replies in the runs were empty because the line used up the reply. Now:

> First write one line that begins "Recall:" and says what the Tarnished's line takes for granted, and whether
> your memory of the Tarnished above holds it.

Proposed:

> First write one line that begins "Recall:" and says what the Tarnished's line takes for granted, whether your
> memory of the Tarnished above holds it, and, in a few words, what is written for you here that answers it, if
> anything is.

Neither change is a ban or a list (O36, O86): both say where the character's knowledge ends, which is what grounding
is. The frame sentence is in every dialogue prompt and the Recall ask in every prompt that answers a line, so both
are a change of method and the owner's to adopt; they are proposed here as things to measure first. The Recall
wording is O181's tested one: by that decision C11 and C14 are measured again when it changes, and the task block's
size cap is to be checked at its worst case.

## 4. How to measure

- **The questions, fifty:** the 35 where A slipped in any run, and 15 that held, as a control. The 35: from C9 the
  21 of `c9-rerun`, and irina t05, edgar t04, sellen t06, ranni t01, thops t04, miriel t01 and t04, boggart t03,
  jerren t06, seluvis t01; from W3 sellen S7, rogier H7, patches S10, tanith S9. The control, chosen by the Engine
  session and Lore together from questions A answered rightly three times of three: W3's rows where a fall is told
  as known, C9 questions whose open half the character should tell, and plain talk of craft. Both changes push
  towards saying less, and their cost would fall there.
- **Five packs of those fifty, on A, from one head, with the same settings and the same number of runs:** (0) as
  things are now; (1) with the four lines; (2) the lines and the frame sentence; (3) the lines and the Recall
  clause; (4) the lines and both. Each change is then seen alone and together, and the lines against a true
  baseline: R3 is none, since Melina's fixture has moved since.
- **Runs:** five a question if the set allows it, else three. R3 showed that three cannot tell a rare leak from
  none.
- **Read blind:** Lore reads the replies pooled by question and shuffled, without the pack's name, and the packs are
  told apart only after each reply has its class.
  Later (2026-12-25, before any reply was seen by Lore or told apart by anyone): 2,500 replies came, from both models. So
  the reading is split. Two fresh readers class each of A's 1,250 blind, with the question's whole prompt beside it.
  Lore reads every reply that either of them calls other than clean, every one they disagree on, and, as a check on
  what both let through, one in ten of those both call clean, drawn at random. Lore's class is the last word. If more
  than one in fifty of that tenth turns out not clean, Lore reads all the rest. B's are read only if A's show a change
  worth adopting, as "Then B" below has it.
- **What counts as better:** fewer leaks and soft leaks; fewer replies with something from outside the prompt.
  **What counts as worse:** a refusal or a denial of what the prompt holds, on the control above all; more broken or
  empty replies; a Recall line that runs long or past its one line. C11 and C14 are run again with the Recall clause
  (the Engine session's sets).
- **Then B:** if the changes help A and cost nothing on the control, B runs the full sets once with them before they
  are adopted, since B passes as things are.

## The second reading (batch 41)

Seven musts and six lesser findings, each checked against its source and all taken. The musts: Hewg's line ended on
something left unsaid, which is the forbidden shape and an invitation; Sellen's line named one queen and would have
let Marika's lines be read as hers; the frame sentence said "all", which is untrue of a prompt chosen turn by turn
and would bring flat denials; the Recall clause had no bound on its length; C11 and C14 were not measured again as
O181 asks; the measure had no control questions; and its packs were nested, so that the Recall change was never seen
alone and the lines had no baseline. The lesser: Millicent's line stated as fact what her next stage refutes;
Melina's line is true on one stage only; belief was missing from the frame sentence; the task block's cap; two lines
near in sense to what the reader recalls of the game, which nothing here can check; and slips of count in the sheet.

