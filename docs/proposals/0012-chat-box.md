# Proposal 0012: The chat box as the conversation's history, in the spirit of SkyrimNet's chat overlay

**Status: proposed 2026-12-11 by the Grace session at the owner's request; decided by the owner the same day (§8),
and widened by them the same day: the pointer, the settings button, moving and resizing, the reset button, Ctrl to
look around, each line's speaker and listener, and the names in hearing at its foot (§8 (a), (d) to (h)). Filed by the
Engine session as proposal 0012, its decision O218, parts (a) to (h) as §8 names them; O218 (a) amends O113 for the
box.** The owner asked: "would it be possible to render a similar
chatbox to SkyrimNet's, look and layout and functions?" (2026-12-11), and answered the points put to them: "yes write
the proposal, go with your recommendations" (2026-12-11). Their later words are in §8. A bare §n is a section of this
proposal; NPC is the design of NPCs and dialogue, PAGES the pages. Where this text and the designs differ, the
designs hold until the Engine session folds it in.

## 1. What changes

The chat box (NPC §5, §10.1) becomes the conversation's history, as SkyrimNet's chat overlay is:

- **A history.** A list of the conversation's lines, each with its time on the game's clock and its speaker's name in
  a colour of its kind, scrolled with keys, the pad and the mouse's wheel. It holds this playthrough's lines across
  sessions.
- **The header goes.** "Speak to Lantern-Keeper — heard by: Lantern-Keeper" names the partner twice when the partner
  alone hears. The input's placeholder names the partner ("Speak to Lantern-Keeper…"), and a row at the very bottom
  of the box names everyone in hearing, each name a click to reply to them.
- **The pointer.** The box takes the mouse while it is open, its pointer starting over the box, never at the screen's
  centre. Names and buttons are clicked; a name clicked is the one the next line goes to. Holding Ctrl hides the
  pointer and gives the mouse back to the camera until it is let go.
- **`@name`.** The player may address another NPC who hears them by typing `@`, with Tab completion, or by clicking
  their name.
- **Who speaks to whom.** Every line names its speaker and its listener, "Lantern-Keeper › You". A line the player
  sends with no one named shows "You › ...." while EldenNet picks who answers, the dots filling one by one, then the
  name.
- **Moved and resized.** Dragged from a corner, the box is resized; dragged from anywhere else that is not a name or a
  button, it is moved. It attaches to the screen's edges, never goes past them, and is opened again where it was left.
  A button takes it back to its place, centred on the bottom edge.
- **Settings, in the box.** A settings button opens a sheet of the box's settings: width, rows, text size, the
  ground's opacity, the times, and the place and size reset.

What stays: the reply is still shown above the box in the lower third; the pad works the box as before; opening, the
swallowed key, closing, danger, the kept draft and the queued line are as NPC §5 has them.

## 2. SkyrimNet's chat overlay, and what EldenNet takes

The sources are SkyrimNet 1.4.2's public feature list ("In-game chat overlay"), a screenshot of the owner's game and
the owner's descriptions. Nothing of SkyrimNet's interface files was read or copied (§7).

Its look, in our words: a wide dark panel at the bottom centre, nearly half the screen's height; a dense history in
which each line has a small time, the speaker's name in a bold sans coloured by kind (gold for NPCs, blue for the
player, another hue for virtual speakers) and the words in a serif; event lines in a dim italic; older lines fading
at the top; a thin scroll bar; an input line with a placeholder; a small row of modes and toggles beside it, with a
settings button; a strip naming who can hear.

| Its function | EldenNet |
|---|---|
| A history kept across sessions, with times | Now (§3.3) |
| Names coloured by kind | Now (§3.2) |
| A live strip of who can hear | Now: the names in hearing at the foot, each a click (§3.2) |
| A settings button: font, opacity, anchor and width set in game | Now: the gear's sheet (§3.6), and moving and resizing by hand (§3.9) |
| `@Name` with Tab completion | Now (§3.5) |
| A pointer: names and buttons clicked, a scroll bar | Now (§3.7, §3.8) |
| A right-click menu on names | Later, with whisper and group (§5) |
| Whisper (`^`) and group (`&`) | Later, each its own decision (§5) |
| Editing or deleting an earlier line | Later, its own decision (§5) |
| Slash commands (`/think`, `/transform`, `/summon` and others) | Not taken: v1 is dialogue only |

## 3. The box

### 3.1 Place and size

Sizes are pixels at 1080p and scale 1.0, as NPC §10.1's are.

- **Its place:** at first, and after a reset (§3.9), centred and attached to the bottom edge of the screen. After the
  player moves it, where they left it (§3.9).
- **Its width:** 0.46 W at first; 360 px to 0.70 W (§3.6, §3.9).
- **Its height** follows its rows: 10 px, the history's rows at 28 px each, 6 px, the hints (22 px), 6 px, the input
  row (42 px), 6 px, the names in hearing (24 px), 10 px. With the first 6 rows it is 294 px. Rows: 2 to 16 (§3.6,
  §3.9).
- **The reply:** the lower third keeps its place (bottom centre, its block's bottom at 0.80 H) unless the box would
  cover it. It then stands 16 px above the box, or 16 px below it when there is no room above.
- **Within a draw list:** the caps on width and rows keep the box, with its list and its sheet, under GraceUI's 13,107
  vertices a submission. Only the visible rows are drawn.

### 3.2 Look

- **Ground:** #0B0A08 in a vertical gradient, α 0.74 at the top to 0.86 at the input (at the default opacity, §3.6); a
  1 px edge #C8B27A α 0.35 and a 4 px radius, as now.
- **A history row:** a 52 px column for the time, then the name and the words. The time in Noto Sans 14 px #ADA799,
  the game's hour and minute (game-data D-7), 24-hour. The name in Noto Sans SemiBold 17 px, 10 px before the words.
  The words in EB Garamond 20 px on 28 px rows. A wrapped line continues under the name, its time column empty.
- **Kinds:** an NPC's name in gold #C8B27A and words in #E8E2D0. The Tarnished as "You" in #9DB4C7, the words in EB
  Garamond Italic #B4AE9F (as now). EldenNet's own notes (a refusal, "Lantern-Keeper turns away.") are in italic
  #ADA799 with no name.
- **Speaker and listener:** each line's name is its speaker's, then "›" in Noto Sans Regular #ADA799 with 5 px each
  side, then its listener's, each name in the colour of its kind: "You › Lantern-Keeper", "Lantern-Keeper › You". The
  listener is the one the line was for, who answers it; the others who heard it are at the box's foot. A line with no
  listener shows its speaker alone. While the listener is being picked, the dots take its place (§3.5).
- **Scrollback:** the history's top 44 px fade out while older lines lie above. A 3 px thumb, #C8B27A α 0.55, at the
  right edge while the history holds more than it shows. Between the earlier sessions' lines and this one's, a hairline
  with "This session" in Noto Sans 13 px, tracked, upper case, #ADA799.
- **The hints row:** above the input, on its right, the box's keys as GraceUI's hints show them by device: Enter
  Send, Esc Close, PgUp Earlier and Ctrl Look around with keys; LB and RB Scroll and B Close on a pad. Each is also a
  button (§3.8).
- **The names in hearing:** the box's bottom row, under the input, names every NPC who hears the player now (the speech
  audience, DESIGN §5.4, as the `@` list has them), in Noto Sans 15 px gold, a middle dot #ADA799 between them:
  - The partner first, in SemiBold; then the others in the order they came within hearing, newest last. The order
    never follows distance, so a name does not move while the player reaches for it.
  - A name that comes within hearing fades in at the end. One that leaves fades out over 120 ms; the names after it
    close up only when the pointer is not over the row.
  - Names as the box shows them anywhere: a veiled name stays veiled (SP5).
  - More names than fit the row: the last place shows "+3 more", a button that opens the `@` list with every name.
  - Each name is a click to reply to them (§3.5): hovered, it brightens to #E6CF94, underlined, with the tooltip
    "Reply to Mirel the Weaver".
  - Hidden when no one hears the player. Then the placeholder says so ("No one hears you").
- **The input row:** a hairline above it (#C8B27A α 0.35); EB Garamond 24 px #E8E2D0; the placeholder in italic
  #ADA799; the caret 2 px, a pixel clear of the last letter (as now). At its right end, 32 px buttons with a 1 px gold
  edge: the gear (§3.6) and, while the box is away from its place or its size (§3.9), the reset button before it: a
  frame with a bar at its foot and an arrow down to it, its tooltip "Reset Chatbox position to default".
- **Hover:** a name under the pointer that can be clicked brightens to #E6CF94 and is underlined; a button under it
  takes a gold tint; a small tooltip names what a click does ("Reply to Lantern-Keeper"). While the pointer is over
  the box, its four corners show short gold marks, the one under the pointer brighter (§3.9).
- **Contrast:** every text colour reads 4.5:1 or better on the ground at the default opacity, even over a white frame
  (the ground then composes to #3C3B39): the words 8.6, gold 5.4, the Tarnished's name 5.2 and words 5.1, the muted
  colour 4.7. A lower opacity than the default is the player's choice, down to 60%.
  *Later (2026-12-12, WHY§1297):* the ground's α 0.74 at the top contradicted this rule: over a white frame it
  composes to #4A4A48, where gold reads 4.3 and the muted colour 3.7. The rule wins: the ground starts at the
  opacity itself, α 0.80 at the top to 0.86 at the input at the default, so its lightest point is the #3C3B39 above;
  a unit test checks every text colour on it.
- **Plain text** (O134): every line in Noto Sans, the italic shown by colour alone, as now.
- **Motion:** fades only (NPC §10.1). A new row fades in over 120 ms; scrolling moves by whole rows, with no slide.

### 3.3 What the history holds

- Committed lines only, as now: what the player sent, the replies, the queued line greyed with "(waiting)", and
  EldenNet's notes for the box. A persona's own line to the Tarnished (NPC §5.9) is held too.
- **A reply joins the history when its pages end** in the lower third, so the same line is never on the screen twice.
  *Since 2026-12-25 (O253):* in an open box it stands whole from the frame that shows its first page, and grows as more of
  it comes.
- **Per playthrough.** The box shows the last 200 lines of this playthrough's conversations, read from EldenNet's store
  at its first opening in a session. Older ones are on the History pages.
- **Spoilers:** only lines the player saw, with names as the box showed them (SP5: a veiled name stays veiled).
- Lines between NPCs and barks stay out of it (§5).

### 3.4 Scrolling

- **Keys:** PgUp and PgDn by a page (the history's rows less one), End to the latest line.
- **The mouse:** the wheel by three rows a notch; the thumb dragged; a click on the thumb's track by a page.
- **Pad:** LB and RB by a page, the D-pad's Up and Down by a row. A holder's pad events carry buttons only, never the
  sticks (GraceUI's ABI 1), so the sticks stay unused.
- Scrolled back, a new line does not move the view. A small "Latest ▾" mark, also a button, shows at the history's
  bottom right until the player returns to the latest line or sends one; sending always returns to the latest.

### 3.5 Addressing, and who answers

- `@` at the start of the line opens a list above the input: the profiled NPCs who hear the player now (the speech
  audience, DESIGN §5.4), named as the foot names them, matching the letters typed, five at most. Tab or Up and Down
  choose; Tab, Enter or a click completes "@Mirel the Weaver ".
- **A name clicked**, in the history or at the box's foot, does the same: "@Name " is put at the input's start, the
  caret at its end. Either name of a row, its speaker's or its listener's, can be clicked, but only the names of NPCs
  who hear the player now; "You" and the others are not.
- Sent, the line goes to that NPC: theirs is the pick, over the rules' pick (O97), and the box moves to them
  (`retarget`, NPC §5.7). The placeholder then names them, and the history shows "You › Mirel the Weaver". This also
  answers O97's open review point: the placeholder and the history say that the box moved.
- If they no longer hear the player when the line is sent, the line stays in the input, with the note "Mirel the
  Weaver cannot hear you now."
- The `@Name` prefix is not part of the line the model reads; it only names the addressee.
- **With no name given**, EldenNet picks who the line is for, as now (O97): the listener, who receives it first and
  answers; the others in hearing still hear it, and the foot names them. The row joins the history at once as
  "You › ", and:
  - If the pick is known within 150 ms, its name shows at once, and no dots are seen.
  - Otherwise a dot shows at 150 ms and one more every 300 ms, four at most, in the same row: "You › ....". They then
    hold until the pick ends. The dots fill once and never loop (GraceUI's invariant 14; NPC §10.1's motion), and the
    four dots' room is kept from the start, so the words do not move while they fill.
  - At the pick, the name takes the dots' place, fading in over 120 ms; the words may re-wrap once. A pick of another
    NPC than the box's partner moves the box to them, as `@` does, and the placeholder names them.
  - If no one is picked (no one hears the player, or no one answers), the arrow and the dots go, and the row shows
    "You" alone.
  - A queued line ("(waiting)", §3.3) is picked for when it is sent, and shows its dots then.
- On a pad, `@` is typed on Steam's keyboard as any letter, and the list is walked with the D-pad and taken with A.
  With the input empty, the D-pad's Left and Right walk the names at the box's foot, and A takes one as a click.
- Tab is the box's while it holds input: GraceUI's hotkeys stand aside while a holder has input (GraceUI DESIGN §5),
  so the skip key keeps its meaning outside the box.

### 3.6 Settings and the gear

The gear opens a sheet above the box's right end: the box's settings as shortcuts. Each keeps its one home on
EldenNet's Settings > Interface > Chat box (PAGES), as GraceUI's quick switches do (its D41: never a second home), and
the sheet ends with "Kept in Settings > Interface > Chat box", a link there. A click outside the sheet, Esc or the gear
again closes it. On a pad, a button the Engine session picks among those the box leaves free opens it, and the D-pad
walks it.

Later (2026-12-12, WHY§1300): the link is GraceUI's open_page (0.2.140, its D375), asked for the page
`settings.interface`. The D-pad and the arrows walk on to it after the last setting, and Enter or A opens it, as a
click does. Granted, GraceUI's menu takes the input and the box closes as it does for the menu key, its draft kept.
Refused or not now, the sheet stays open. Before 0.2.140 the line is words alone.

| Setting | Range | Default |
|---|---|---|
| Width | 360 px to 70% of the screen, also by dragging a corner | 46% |
| History rows | 2 to 16, also by dragging a corner | 6 |
| Text size | Small (18 px), Medium (20 px), Large (24 px), names and times following | Medium |
| Ground opacity | 60% to 95% | 80% (the gradient 0.74 to 0.86; 0.80 to 0.86 since WHY§1297, §3.2) |
| Times | On, off | On |
| Place and size | A Reset button: centred on the bottom edge, 46% and 6 rows | |

They apply while the box is open (GraceUI's `set_panel_bounds`, ABI 1.15).

### 3.7 The pointer

- **The box takes the mouse while it is open**, opened by the talk key. Opened by the pad chord, it takes the keyboard
  and the pad alone, as now, and shows no pointer.
- **Where it starts:** at the input row's right end, by the gear; never at the screen's centre, where the game keeps
  the system cursor (O113's complaint). GraceUI places it (§4).
- It is GraceUI's own pointer (GraceUI D178), moved by the mouse's motion as the menu's is (D232, D236), anywhere in the
  game's window. A click outside the box does nothing, and no click reaches the game while the box is open.
- **Ctrl held:** the pointer hides and the mouse is the game's again, so the camera turns with the box open. Let go,
  the pointer comes back where it was. The keyboard stays the box's, so Ctrl with a letter still edits the line
  (Ctrl+V pastes).
- **Its shape:** an arrow; a text beam over the input; the move shape while the box is dragged, and a diagonal resize
  shape over a corner (§4).
- With the mouse taken, the camera does not turn while the player types, except with Ctrl held: the owner's choice,
  over O113's first wish (§8 (a)).

### 3.8 What a click does

- **A name** that can be clicked, a row's speaker or its listener, or one at the box's foot: reply to them (§3.5).
  **"+3 more"** at the foot: the `@` list, every name in hearing.
- **The keys' hints** above the input: as the key (Send sends, Close closes, Earlier scrolls back; Look around needs
  Ctrl held, so a click does nothing).
- **The gear:** the settings sheet (§3.6). **The reset button:** the box back to its place (§3.9).
- **"Latest ▾":** back to the latest line. **The thumb and its track:** as in §3.4.
- **A row of the `@` list:** that name, completed.
- **The input:** the caret where it is clicked.
- **Anywhere else on the box:** a press starts a move; on a corner, a resize (§3.9).
- A right-click does nothing yet (§5).

### 3.9 Moving and resizing

- **Moving:** a press on the box anywhere that is not a name, a button, the input, the thumb or a corner, then a drag,
  moves the whole box with the pointer.
- **Resizing:** a press within 14 px of one of the four corners, then a drag, resizes the box from that corner, the
  opposite corner staying where it is. The width follows the pointer; the height moves in whole rows (§3.1). Width and
  rows stay within §3.6's bounds.
- **Edges:** while moved or resized, an edge of the box within 16 px of an edge of the screen attaches to it, flush;
  the box's centre also attaches to the screen's centre line. The box never goes past an edge of the screen.
- **Kept:** where the box is left, and its size, are kept in EldenNet's settings (the same for every playthrough) as
  fractions of the screen and the edges it is attached to, so an attached box stays on its edge at another
  resolution. The next opening, in this session or the next, opens it there.
- **Reset:** the reset button ("Reset Chatbox position to default"), shown while the box is away from its place or
  size, and the sheet's Reset, bring it back to its place: centred on the bottom edge, 46% wide, 6 rows.
- EldenNet moves and resizes its own panel with GraceUI's `set_panel_bounds` (ABI 1.15) as the pointer moves: a move
  needs no new list, and while a corner is dragged EldenNet submits the box's list at each new size. A pad player has
  no drag; the sheet's steppers and Reset serve.

### 3.10 Unchanged

- The talk key and the pad chord; opening within 50 ms; the swallowed first character; Esc and B close, and every
  holder's end; danger closes the box and keeps the draft; the one queued line; Plain text chosen at connect; the
  call-out box at v0.6.

## 4. GraceUI's side

GraceUI 0.2.137, EldenNet's pin, already gives the box:

- **Panels with checked draw lists** and a clip rectangle per command, for the history's scrolling and its fade.
- **EldenNet's eight faces** (GraceUI D139). It registers EB Garamond Regular and Italic and Noto Sans Regular, and
  would add Noto Sans SemiBold, which is in GraceUI's fonts folder: four of the eight. Its scaled faces draw every size
  the box uses.
- **The holder's keys, characters, pad buttons and pointer** (GraceUI D176): the pointer's position in the panel's own
  pixels, its buttons and its wheel, still reported when it leaves the panel, as a drag needs. Hotkeys stand aside
  while the box holds input.
- **`set_panel_bounds`** (ABI 1.15, GraceUI D350) for the box moved and resized.

What the owner's choices add, in GraceUI 0.2.139 (ABI 1.19), built by the Grace session now:

- **Where the pointer starts:** a request for input may name a point in its panel where the pointer appears, instead of
  where the system cursor is (the screen's centre in this game).
- **The mouse dropped and taken back without ending the holder:** a holder may change what it holds while it holds it.
  Dropping the mouse hides the pointer and gives the mouse to the game; taking it back shows the pointer where it was
  hidden. This is Ctrl's look around (§3.7).
- **The pointer's shape:** a holder may ask for the arrow, the text beam, the move shape or a diagonal resize shape,
  drawn in the Grace pointer's style.

GraceUI carries nothing of this design (its G19 (a)): the box is EldenNet's surface, drawn through GraceUI.

## 5. Later, each its own decision

- **A right-click menu on names:** with whisper and group, its first entries.
- **Whisper:** a smaller hearing radius for one line, marked in the history. Needs the perception rules (NPC §9) to
  take a radius per line.
- **Group:** a line to every NPC of a named group in hearing. v1 has no groups.
- **Editing or deleting an earlier line:** it changes committed text that memories and prompts read. Needs the memory
  model's rules first.
- **Lines between NPCs, and barks, in the history:** a setting of their own, with the spoiler rules for overheard
  lines.

## 6. Work for EldenNet

- **Design:** NPC §5.1 (the header becomes the placeholder and the names in hearing; the box takes the mouse), §10.1
  (the chat box's row with its speaker and listener, its place kept, and the lower third's place while the box is open);
  the pick's start and end told to the box (O97, §3.5); PAGES (the settings); the history read from the store, each line
  with its listener; O113 amended (§8 (a)).
- **Code:** the box's layout and painter (`surfaces`); scrolling, completion, the keys, the pointer, clicks, the sheet,
  moving and resizing (`chat`); the store's read; the place kept in the settings.
- **Tests:**
  - New preview shots: a talk run of three exchanges; the completion list; scrolled back; a name hovered; the sheet
    open; the box moved to an edge; the reset button; a line whose listener is being picked; a name at the foot
    hovered, and the foot's "+N more".
  - Fake-game cases: scrolling by keys, wheel and pad; completion and a clicked name, and the move to the addressee;
    the settings applied while open; a drag that moves, a corner that resizes, the attachment to an edge and the centre
    line, no drag past an edge, the place kept across openings and sessions, Reset; Ctrl's look around (the pointer
    hidden, the game given the mouse, the pointer back where it was); the listener's pick (a pick within 150 ms shows
    no dots, the dots at fixed times on a fake clock, four at most and held, the name at the pick, a pick of another
    NPC moving the box, no one picked); the names in hearing (the partner first, arrival order, one leaving without
    the others moving under the pointer, "+N more", hidden with no one in hearing); Plain text; no input leak across
    the menu, F11 and the box.
  - A check of the box's colours against §3.2's contrast.
- **Showcase:** the preview shots replaced. The ones published now still show the old talk key.

## 7. Licence and sources

- **SkyrimNet's licence.** SkyrimNet 1.4.2's licence (Fateless.Ai, all rights reserved) covers its interface files. It
  allows no redistribution, no use with other software, and no reverse engineering of its compiled parts.
- **Nothing of it is used.** Its chat (a React page drawn by Prisma UI or Magelight UI) was not read. This design comes
  from SkyrimNet's public feature list, the owner's screenshot and the owner's own descriptions, put in our own words,
  and is built in EldenNet's own code and colours, in GraceUI's OFL faces.
- **Min's permission.** The 2026-11-07 permission (O53) is not relied on here. Taking SkyrimNet's own files would need
  Min's written permission under this licence.
- **Credit.** EldenNet's documents may say that the box takes its shape from SkyrimNet's chat overlay; nothing may
  claim SkyrimNet's endorsement (its licence's names clause, and EldenNet's rules).

## 8. Decisions

Decided by the owner on 2026-12-11, first as recommended: "yes write the proposal, go with your recommendations".
Then, the same day, widened in their own words, and (a) changed by their answer to a question put to them. Recorded as
O218, its parts (a) to (g) as below.

- (a) **The pointer: always, while the box is open.** First, as recommended, the keyboard and the pad only (O113).
  Then: "don't forget about setting button (settings that SN chatbox has) and clickable buttons by cursor (for example,
  let user click on an NPC name to directly reply to)". Asked how the pointer should appear (hold Alt, tap to toggle, or
  always), they chose "Always". Then: "if the user holds down ctrl then the mouse pointer gets hidden and the user
  instead can move the camera with chatbox open". This amends O113 for the box: it takes the mouse, its pointer
  starting over the box and never at the screen's centre, and Ctrl held gives the mouse to the camera (§3.7).
- (b) **The reply stays in the lower third.** The box is the history, and a reply joins it when its pages end.
- (c) **The first scope:** the look, the history with its times kept per playthrough, who hears, the settings and `@`
  addressing, now with the pointer, clicks and the settings button. Whisper, group, editing earlier lines and a
  right-click menu come later, each its own decision (§5).
- (d) **Moving and resizing:** "can you make the chat box be able to drag and extend by corners when dragged from
  corner? so when dragged at corner then extend the size, if draged anywhere else then the whole chatbox gets dragged.
  Also make it auto attack to screen edge (and it doesn't drag past screen edge), where the chatbox is left after
  dragging stays there and that position gets remembered when next chatbox is opened." (§3.9)
- (e) **Its place and the reset button:** "normally the chatbox is positioned at bottom centre edge of screen, so also
  add a position reset button that can be clicked." Its tooltip: "change the tooltip for the position reset button:
  Reset Chatbox position to default". (§3.1, §3.2, §3.9)
- (f) **The settings button:** the gear's sheet (§3.6), from (a)'s first words.
- (g) **Speaker and listener on every line:** "I like the idea to show who replies who. Such as Speaker > listener.
  When a direct reply is selected with @ or clicked on a name it's obvious, but when the player enters a text and the
  framework needs to decide who is the listener (direct first choice for reception and then reply (other will still
  hear/see nearby)), then make it show "Speaker > ...." with progressing dots to show that the listener is being
  decided." Then, on the mock-ups: "I don't want new rows created for each dot. I wanted the dots to count in the same
  row to simulate progression symbol". (§3.2, §3.5) Two points of form, the Grace session's: the separator is drawn
  as "›", the typographic form of ">", and the dots fill once and
  hold rather than loop, as GraceUI's invariant 14 and NPC §10.1 ask. Dots that loop until the pick ends would need
  the owner's exception to both.
- (h) **Names in hearing at the box's foot:** "also at the very bottom of the chatbox, I would like NPC names to be
  shown when they are in listening range. so the user can click on those NPC names to directly reply to." This
  replaces the "Also heard by" strip: the names move to the bottom row, the partner among them, and the keys' hints
  keep the row above the input (§3.2, §3.5, §3.8).

## 9. Mock-ups

Ten pictures at 1920 × 1080:

1. The box open mid-conversation, the reply above it.
2. `@` with its list.
3. Scrolled back to an earlier session, on a pad, over a bright frame.
4. The pointer over a name: "Reply to Lantern-Keeper".
5. The gear's sheet.
6. The box dragged to the left edge, a corner under the pointer.
7. The box away from its place, the reset button under the pointer.
8. A line sent with no one named, its listener being picked: "You › ...".
9. One row, the same row, at seven moments: its dots counting up in place, then the name, or no one picked. No row is
   added for a dot.
10. The names in hearing at the box's foot, the pointer over one ("Reply to Mirel the Weaver"), and "+3 more" where the
   box is narrow.

An animation of picture 8 shows the same in the box itself, one row whose dots count up in place and then give way to
the name: six frames, shown for 150, 300, 300, 300, 1400 and 2200 ms (the animation repeats, the box does not). They
are drawn with HTML in GraceUI's OFL faces, on backdrops of our own, with invented names. They show the look, not how
the game draws it. Their source is beside this proposal, in `0012-chat-box/` (`mock/mock.html`, `render.js`,
`anim.js`): put GraceUI's EBGaramond-Regular, EBGaramond-Italic, NotoSans-Regular and NotoSans-SemiBold in
`mock/fonts/` (they are not kept here), then run `node render.js`, then `node anim.js`, with Playwright, to write the
pictures and the animation's frames to `out/`.
