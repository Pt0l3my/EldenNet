# Changelog

All notable changes to LLM Jobrunner. The version is `VERSION` in `llm_jobrunner.py`; the launcher's resources carry
it as 1.13.0.0.

## 1.13 - 2027-01-02

No server waits for another.

- A server that has finished its part of a jobpack starts on the next one in the queue right away, while the other
  servers still work on the one before. Two jobpacks or more can show as running at once. Each server still goes in the
  queue's order: its part of the earlier jobpack is always finished first.
- A jobpack in the queue that has nothing for a free server is passed over by that server, and keeps its place for the
  others. A cloud provider goes through the queue the same way, each jobpack under its own caps and your go-ahead.
- **Pause** holds the jobpack you press it on, and nothing new starts from the queue meanwhile; the other jobpacks that
  run already go on. **Resume** puts it back where it stood, not at the end of the queue.
- A queued jobpack's card says what it waits for in the new way. The log says which server started a jobpack.

## 1.12.1 - 2026-12-26

The page stays where you put it.

- With **Running now** in sight and its log full, the page kept jumping upwards while a job ran. Each new run drops the
  oldest one from the log, and the browser took that for a change of the page above what you read. It no longer does.
- While you are scrolled up in Running now, nothing slides away under your eyes: the page holds on to up to 2,000 older
  runs until you jump to the newest. A click on one that the tool itself no longer keeps says where to find it.
- A server taken out of Settings could come back for up to ten seconds, and be given a run, when the save fell into the
  moment the tool reads its servers again. The two wait for each other now.
- A server card with a long name no longer grows and shrinks by a line with every request.

## 1.12 - 2026-12-25

Follow a job as it runs, and read what comes back.

- A running jobpack's **Tasks** and **Items** tables follow the newest done task by themselves; its row is tinted.
  Scroll a table and it stays where you put it, until you press **Follow the newest done** under it.
- **Running now** keeps the last 2,000 runs instead of 400, and each keeps its reply. A run is a small box of two lines:
  its time, server, tokens read and written, speeds, seconds, cache and task on the first, the reply under it. A click
  on the task opens the run's payloads. Its box is taller.
- A jobpack that was done before 1.11 is **blue**: nothing was noted of downloads then, so those count as downloaded.
- A press on a button of a running jobpack is never lost any more. The card was drawn again every second, also in the
  middle of a press; it waits for the button's release now.

## 1.11 - 2026-12-25

What is left to do, seen at a glance.

- Each jobpack's border has the colour of its state: **amber** while it is not done yet (ready, queued, running, paused
  or stopped), **green** once it is done, **blue** once it is done and you have downloaded its zip. A line above the
  jobpacks says which is which, and a downloaded one says "downloaded" beside its state too.
- The tool remembers a download over a restart. A Retry makes the jobpack amber, then green again, since the zip you
  have lacks its new results. What you downloaded before 1.11 was not noted, so those start out green.

## 1.10 - 2026-12-25

A log of everything the tool does, and one column a server.

- **Download logs**, at the top of the page: every log in one `.7z`. The tool now keeps `logs/jobrunner.log` beside
  itself: its start, stop, updates and faults, each server as it changes, each jobpack, each run as it is sent and as
  it ends, and each button pressed, every line with its time to the millisecond. No prompt, reply, chat text, key,
  address or folder is in it. A file is 4 MB at most, and the last six are kept. An update leaves the folder alone.
- A jobpack dropped before a server's model was read showed that server twice in its Tasks: its waiting runs under
  "server (2)", its finished ones under the model's name. The runs that wait now take the model's name as soon as it is
  read, so a server has one column. Until then they say "server 3" for the third card on the page, where "server (2)"
  read as the page's second server.
- The same jobpack forgot, over a restart or an update, which replies it had, and sent those runs again. They are kept
  now, also for a jobpack that 1.9.2 or an older version left part way.
- A task's labels stand in one order: done, failed, running, queued, skipped.

## 1.9.2 - 2026-12-23

One jobpack at a time.

- **Start** on a jobpack while another runs puts it in the queue, and it starts by itself the moment the one before it
  has finished or is stopped. Before, both ran at once and shared the servers. Resume, Run again, Retry and a file
  dropped again wait their turn the same way.
- The queue goes in the order you pressed Start, not the order the files were dropped. A queued card says so: its number,
  and which jobpack runs now. **Leave the queue** takes it out; Stop and Remove work on it as on any other.
- **Pause** on the jobpack that runs holds the queue with it. **Start now**, which a queued card shows then, goes ahead of
  the paused one. A paused jobpack whose last run has ended is done, where it stayed paused.
- **Check servers** still goes at once, beside whatever runs.
- Cloud requests are asked for as you press Start, as before. If a queued jobpack's servers change so that more would go
  to a cloud model than you agreed to, it leaves the queue at its turn and waits for you.
- A restart empties the queue: its jobpacks come back paused, as the one that ran does.
- A drop's notice says "checked and added", as a jobpack is in the queue only once you press Start.

## 1.9.1 - 2026-12-22

- **Queue and results** shows the newest job at the top, where it was at the bottom. A job dropped, made by Check
  servers or Run again, or brought back by dropping its file again, comes first, and the files of one drop stand with
  the last one first. The queue itself is as it was: the jobs you start still run oldest first.
- After a restart the jobs stand in the order they were added; before, their folders' names decided it.

## 1.9 - 2026-12-20

PandorumLLM's server list. PandorumLLM 3.98 patch60 is to serve a read-only list of its servers (`GET /fleet.json` on
its panel's port, format `pandorum-fleet/1`); 1.9 reads it, and changes nothing while it is not there.

### The list
- A new setting, **PandorumLLM's server list**: `http://HOST:PORT/fleet.json`, on this PC or the home network, checked
  as a server's address is. Blank: on the PC where PandorumLLM runs, its panel's port 50607 is looked at by itself while
  its folder is read (not with This PC's PandorumLLM servers set to Never).
- Read every 10 s with the folder, and again when Settings are saved; 256 KB at most, 64 servers, read only. Keys it does
  not know are left, and a value of the wrong kind is dropped, never guessed.
- Each server of the list joins its card: a folder's server by its id and port, else the card at its address (a line of
  Settings gets PandorumLLM's label and id). From another PC, a server with no card gets one when PandorumLLM forwards
  its port to this PC and it is not stopped; on PandorumLLM's own PC, when it is not stopped.
- With the list switched off (404), refused (403), not answering, or not in that format (a PandorumLLM before patch60),
  the cards are 1.8's, exactly (a test compares them), and Settings says why it was not read. One missed look keeps
  the list's last word for 35 s, so no card flickers.

### Cards
- While a server runs the model the list names, the card is headed by the model's own name, as PandorumLLM read it from
  the file, with the file's name on hover; its engine (llama.cpp or Basalt), family and size are chips, and a drafter or
  a decision model says so as PandorumLLM's word (its Text or Decision chip stays Jobrunner's own). The title everywhere
  else (results, Chat, Payloads, Running now) and the tag stay the file's, as 1.8 reads them.
- A server that does not answer shows PandorumLLM's state: "starting, says PandorumLLM" (with the model it is starting),
  "failed, says PandorumLLM" or "stopped in PandorumLLM".
- An `--alias` that is only the model file's name (a server started without one) is no longer shown as another name, so
  PandorumLLM's label shows under the title instead.
- With This PC's PandorumLLM servers on Auto, only servers on this PC fold away; a server of another PC's list never
  does.

## 1.8 - 2026-12-20

Every name a server has is read, none typed. 1.7 titled a card by the model it had loaded, but the chips jobpacks use
were still the names typed in Settings, so a server set up as `example26b` kept that chip, and took that jobpack's runs,
after it loaded another model.

### Tags
- Each card's blue chip is its tag: the short name of the model it has loaded, read with the model at every look (every
  2 seconds, and before every request). It is the model's family, size and fine-tune, without its quantisation or
  format, in lower case with dashes: the name is cut at the first quantisation word after its size (`Q4_K_M`,
  `IQ4_NL`, `i1`, `NVFP4`, `F8`, `BF16`, `UD`...), or after its first word when it gives no size. Two quantisations of
  one model share a tag.
- A jobpack's `server` is a tag (whichever server has that model loaded and is up; the first card's when two have it),
  a card's title (that model file; case and spaces aside), PandorumLLM's id (that server, whatever it holds), a cloud
  model's name, or `"*"`.
- A run named for a model is never sent to another model. When no server up has it, the run waits, saying "nothing
  answers to ... now", and goes as soon as a server loads it; a server that loads another model while a job runs
  leaves that job's runs named for the model before waiting. A name nothing answers to when a file is dropped is taken
  and waits the same way, where 1.7 refused it.
- Each queued run's server is looked up again whenever a server's model or state changes, not only when Settings do.

### Settings
- A server line is its address alone. The names typed in Settings are let go when 1.8 first reads the file, and the
  start log says how many; Find servers adds an address alone. The name box is gone from the server list.
- A cloud model keeps the name you give it: its card is that one model, so its name cannot go stale.

### Titles
- A title drops any extension of letters alone, not only `.gguf`, so a model kept in another format is titled without
  it, and the `--alias` it repeats no longer shows twice under the title.
- While no model is read, the title is PandorumLLM's label, else the `--alias`, else the port: never a typed name.

### Samples
- `samples/sample.jobpack.json` runs on every text server that is up (`"*"`); the README's example names tags.

## 1.7 - 2026-12-20

Server names that always match the model loaded. A card was titled by the name given in Settings, then PandorumLLM's
label, then the server's `--alias`, and only then its port, so a server that loaded another model kept the name of the
model before: a slot set up for one model and now running another still showed the first. And a run recorded the model
the card had last seen, up to 30 seconds old.

### Titles
- A card's title is the model the server has loaded now: the model file's name without `.gguf`, and without a split
  file's part (`-00001-of-00003`). The same title names it in Chat, Terminal, Payloads, Running now, Check servers'
  rows and a `"*"` jobpack's results.
- While no model is read (the server down, or not looked at yet) the title is as before: the name in Settings, else
  PandorumLLM's label, else the `--alias`, else its port.
- The smaller line under the title is the `--alias` the server was started with, else PandorumLLM's label, when it is
  neither the title nor PandorumLLM's id. It may name a model the server had before, and its tooltip says so.
- The names jobpacks use (Settings' names and PandorumLLM's ids) stay on the card as chips and route as before: a
  jobpack naming `writer` still goes to that address, whatever model it holds now.
- Two servers holding the same model both say so ("same name as ...").
- A card reads its server's model at each look (every 2 seconds, one `/props`), so a model loaded without a restart
  shows at the next look, not up to 30 seconds on; its kind, vision and context are then looked at again.

### The model each run records
- Before every request to a llama-server the tool reads the model it has loaded (`/props`, else `/v1/models`), beside
  the busy check it already made. A run's `model` is the model it was sent to, never one loaded since.
- A server that loaded another model since its last look is looked at again (its kind, vision and context) before
  anything is sent to it, and its queue is picked again for the new model.
- A `"*"` run takes its server name as it is sent: the card's title then. So the runs a newly loaded model answers
  carry that model's name, never the name of the model before, and a second server of that name in the job gets (2).
  Check servers keeps its rows' names; a row's model is the one its checks were sent to.
- `summary.json`: a server name whose runs went to more than one model (a jobpack's name for a server whose model was
  changed during the job) lists each model with its runs under `models`; `model` stays the first run's.

### Tests
- The cards' titles: the model first, a split model file, an alias left from the model before shown only under the
  title, a server not looked at and one down, the names jobpacks use still routing, two servers of one model, and a
  card following a model loaded without a restart at its next look (its vision with it).
- A model loaded while a job runs, with the port never down: the runs sent after it record the new model, a `"*"` run
  named for the old model is sent under the new one's name, the card follows at once, and the summary lists both
  models of the named server with their runs.
- The stand-in llama-server's model file follows its alias unless a test names one, so the routing and kinds tests
  keep their names. 209 tests.

## 1.6 - 2026-12-07

Jobpacks from a folder or an archive. The drop zone took `.json` and `.jsonl` files one by one; a folder of jobpacks,
or a zip of them, had to be opened and its files dropped by hand.

### Folders
- **Choose folder**, beside Choose files, takes a whole folder, and a folder dropped on the drop zone is taken too.
- The page looks through it: its subfolders to 8 levels down, and at most 500 files. Hidden and system files and
  folders are skipped: a name starting with a dot, `__MACOSX`, `Thumbs.db`, `desktop.ini`.
- Each job file in it is checked and queued as a file dropped alone is, under its own name. An archive in it is
  opened as an archive dropped. Other files are counted as skipped.

### Archives
- A zip, 7z or tar archive dropped or chosen is opened by the tool in memory, by its first bytes, not its name. Each
  `.json` or `.jsonl` file in it (any case, at any depth, hidden and system files skipped) is checked and queued as if
  dropped alone, under its own file name. Nothing in it is written to disk, used as a path or run.
- A zip: stored, or packed with deflate, bzip2 or LZMA. An encrypted file in it is refused, saying so.
- A 7z: Copy, LZMA, LZMA2, Deflate or BZip2, solid or not, its list of files packed or not, read by the tool's own
  reader. Any other method is refused, naming it: "repack it as a zip, or as 7z with LZMA2". An encrypted 7z is
  refused, saying so. Every CRC is checked.
- A tar, plain or compressed with gzip, bzip2 or xz: its plain files only; links, folders and devices carry nothing.
- One job file compressed alone: `.json.gz`, `.jsonl.bz2`, `.json.xz` and so on.
- Anything else, a RAR among them, is refused, naming what is taken. An archive inside an archive is not opened, and
  the notice names it. An LLM Jobrunner release zip is refused ("an LLM Jobrunner update: use Update"), and so is a
  job's results zip ("the results of a job, not jobs").
- Caps: an archive of 128 MB at most (refused before it is read), 10,000 files in it and 512 MB unpacked in all; each
  job file within the file cap (Settings, 2 MB), by its stated size and again as it unpacks; at most 200 job files
  from one drop. A damaged archive, or a damaged file in it, is refused with its reason. Nothing about an archive's
  contents is written to the log.

### One notice for each drop
- A drop, or a folder chosen, gets one notice: how many jobpacks were queued (or seen before), each file refused and
  why (one reason once, with the files it refused), what was skipped, and what was not taken over a cap. One job file
  dropped alone gets 1.5.1's own notice. Several files dropped at once now get one notice, not one each, and go one
  after another.
- The drop zone says what it takes: "Drop jobpack files, a folder or an archive here", and under it ".json or .jsonl
  files, a folder, or a zip, 7z or tar archive holding them".

### Also
- `VERSION` 1.6; the launcher's resources 1.6.0.0.
- Tests: 25 more (207): zips, tars, single compressed files, 7z archives made by 7-Zip 23.01 (`tests/fixtures/`, with
  the commands that made them) and three of our own making (two of them encrypted), every refusal and cap, some
  32,000 damaged copies refused or read right, and the endpoint (413 before an archive over 128 MB is read). The page
  in Chromium: 19 checks of a folder chosen, a zip, a 7z and a RAR dropped, one file alone and a job run
  (`tools/e2e/drop.e2e.js`, new, not part of a release). `samples/jobrunner-jobs.png` shows the new drop zone.

## 1.5.1 - 2026-11-29

Redo a stopped or failed job, and follow its tasks. Looking at a 1.4 job in 1.5 (360 runs: 240 done, and 5 failed and
115 skipped on a decision server), a stopped or failed job could not be reset or run again but by dropping its file
again; five started jobs showed "Chat tasks → writer, judge ⚠, scribe" with no picker (1.5's picker closed at Start),
the decision server counted in each plan; and Running now's cards came and went, moving the page up and down.

### Retry and Run again
- **Retry failed and skipped (N)**, on a job that has stopped or finished with failed or skipped runs: exactly those
  runs go back into the same job and start, routed by its Tasks as they are now (the picker opens for this: untick a
  server, tick another, first). Each goes again on its own server if it is still in the plan; else it moves to a
  server of the plan that has not done its task; one with no place left leaves the job, its task done on every
  server of the plan (the 120 decision-server runs of a job like the owner's). A done run is never sent again. A
  retried run's new result replaces its old one in `results.jsonl` and the zip: one result a run. The counts and the
  bar follow; the card says when it was retried (a time of day, on the page only) and what went where; `run.log` says
  so too, and `summary.json` gains `retries`, a count (never a time). Stop, Retry again and Remove work as for any
  job.
- **Run again**, on a job that has stopped or finished: a new job from the same file, as dropping it again makes one
  (its `"*"` on the servers up now, a folder of its own, `(2)`), with the old job's picks (a server no longer set left
  out), started at once; the old job and its results stay as they are. Each job keeps its id in `state.json`, so both
  come back after a restart; dropping the file again resumes its newest job.
- What Retry and Run again need is in the job's own folder: Retry reads its `jobpack.json` there, after a restart as
  before it, and says so if that file is gone ("drop the file again"). A job made by 1.4 or 1.5 is retried the same
  way. Cloud requests they would send go through the spending guard first.
- A job loaded from its folder counts its skipped runs as skipped, finished or stopped (1.5 showed a finished job's
  skipped runs as queued); the newest line of a run counts, should a file hold two.

### A job's Tasks
- Each card has a **Tasks** section that folds and unfolds as DataPiler's cards do: unfolded until the job has stopped
  or finished, folded after, your own fold or unfold kept in the browser and winning, Fold all and Unfold all reaching
  it. Its line names each kind and its servers: "Chat: writer, scribe · Decision: judge".
- Unfolded: each kind's line with its picker, and each task with its kind and, for each server, its runs' states there
  (queued, running, done, failed, skipped), so you see which model each task went to. A run out of the job's plan is
  dimmed, and its server named "out of the plan" on the line.
- **Change** works at any time but a job's last moments: before Start (as in 1.5); while it runs or is paused, when a
  change applies to its runs not yet sent (a run done or under way stays as it is, and a task already sent gets no
  new run); and once it has stopped or finished with failed or skipped runs, when it is kept for Retry. None ticked
  now means its tasks wait for a pick (**Back to the file's own servers** is the way back). What cannot change is
  locked, and the section says why.

### A kind known: the wrong server left out
- When a server's kind becomes known or changes (Check servers, a look at it, the switch, or a request answered with a
  decision model's error), every started job's `"*"` tasks of the other kind leave that server's share of its plan at
  once: its runs there not yet sent leave the job, never sent and not counted (a task's last run waits for a server of
  its kind instead). Runs already sent stay as they are, out of the plan, for Retry to send elsewhere. The job's kept
  `"*"` servers take the kind, so neither a restart nor a Retry routes them back. A server its file names, or one you
  picked, keeps its tasks (skipped with the reason, as in 1.5) and its ⚠. In the case of 1.5's run-time test, 24 runs
  became 13: 12 done, and the one sent to the decision server skipped.
- Detection before routing: a dropped file is routed on kinds that are known. A server whose kind has not been looked
  for, for the model it has now, is looked at first (its `/props`, and the empty `POST /v1/systemone` when that said
  nothing), and no job's run goes to a server before its look, so a decision server is found before a chat run reaches
  it.

### Running now
- One box of fixed height (drag its corner to make it taller), so the page never moves as runs start and end: a log in
  a terminal's style, newest at the bottom. Each run's line: its time, its server (a chip), its job, its task and its
  kind; a running reply streams on its line with its time and speed; a finished run keeps its line with its outcome
  (done with its time and speed, failed and why, skipped and why, or back in the queue and why).
- It follows the newest line unless you scroll up, says so ("not following: you scrolled up"), and **Jump to newest**
  follows again. It keeps the last 400 lines, in the tool's memory only: never written anywhere, gone at Quit, and
  holding no address, prompt or reply text but the reply streaming now. A reply in Chat shows as "answering in Chat".

### Also
- `VERSION` 1.5.1; the launcher's resources 1.5.1.0. The release zip is also the update for 1.5's Update pop-up, which
  accepts it and installs it.
- Tests: 16 more (182; DPAPI itself runs on Windows only, and two run only when given 1.4's tool, one with old
  jobpacks too): Retry, its results, a changed pick, a run left waiting, Stop and Remove, a restart, a job folder as 1.4
  writes them and one 1.4 makes itself, Run again, the picker while a job runs and in its last moments, kinds known after
  Start, a look before routing, and Running now's log; 1.5's run-time and card tests follow 1.5.1's rules. The page in
  Chromium: 43 checks of 1.5.1's Tasks, Retry after a pick, Run again, Running now (one height while runs start and
  end, scrolling, following and not), a running job's picker and switch, and a decision server that comes up late
  (`tools/e2e/redo.e2e.js`, scene `redo`), and 1.5's four runs again (19, 17, 23, 21). `samples/jobrunner-tasks.png`
  and `samples/jobrunner-running.png` are new.
- The Items table and the Tasks grid keep their scroll as the card repaints; the card's "their server is no longer
  set" warning no longer counts tasks that wait for a server of their kind.

## 1.5 - 2026-11-29

Text and decision models: each server's kind is known, each task of a jobpack has one, and each goes to a model of
its kind. On a fleet of two text models and a decision model (System One), a `"*"` jobpack's 120 chat items went to
the decision model too, which answered each "This model is a decision model without text generation, use
/v1/systemone": 5 failed there, and 115 were skipped.

### A server's kind: Text or Decision
- Each card has a chip, **Text** or **Decision**, its tooltip naming the signal that decided, found with no generation
  spent when the server comes up or loads another model, every 30 s and at Check servers: its `/props` naming System
  One or a decision type (a key, or a text value such as a template named `systemone`); else `POST /v1/systemone`
  with an empty object, a validation error being a decision server's answer and 404, 405, 501 or "not a decision
  model" a text server's. Nothing either way is Text, as before. The start log says which signal it was, never what
  `/props` held nor a path.
- At run time, a chat request answered with a decision model's error marks its server Decision at once: that task and
  every other chat task queued for it, in every job, are skipped with the reason, never failed and never sent. A
  System One request answered 404 or "not a decision model" marks it Text the same way.
- A switch beside the chip: **Auto**, **Text** or **Decision**, your word over every signal, kept in the settings for
  the server's address and the model file it has loaded (another model there is Auto again).
- A cloud model is Text, unless its provider's list says it is a decision model: OpenRouter's, by the output
  modalities its list gives (decisions). Such a model is asked through OpenRouter's System One route (`{base}/systemone`),
  with the key rules, the spending guard (its estimate: the state and questions at about 4 characters a token, the
  answer free), the caps, the retries and the costs it reports, as for chat.
- Chat lists text models only, and refuses a message to a decision model, saying so.

### A task's kind in a jobpack
- `jobpack/1` takes an optional `"kind"` on the defaults and on each item: `"chat"`, the default (every older jobpack
  is all chat, and loads and runs as before), or `"systemone"`: a `state` (text, an object or an array, 256 KB at most)
  and `questions` (1 to 64 ids to typed questions), checked against System One's reference: a Choice's 2 to 255 named
  options, a Score's 2 to 10 levels, a Noul's optional true and false; instructions, options and levels as text or JSON,
  16 KB each. A Box question needs an image, which a jobpack does not carry yet: refused, saying so. A malformed item is
  refused alone, with its reason; a field it does not know is ignored and reported, as an item's.
- A System One task is sent as `POST /v1/systemone` (the model, the state, the questions), not streamed, its answer
  read whole (8 MB at most) and type-checked. Its answers are saved as they came, under each question's id: the type,
  the option, score or Noul value, the probabilities, the legend and the confidence; a refusal as it is. A question
  left unanswered fails the run, naming it, and keeps the rest. The queue's rules hold: the busy check, Pause while I
  play, auto-pause, retries, the time limit, Stop.

### Routing by kind, and the job card
- `"*"` sends a chat task to every text server up and a System One task to every decision server up. A named server
  of the other kind is a warning on the card, never refused silently.
- The card says where each kind runs from the moment a file lands: "Chat tasks → ..." and "Decision tasks → ...",
  only the kinds it has, a server of the other kind marked ⚠ with a warning under the line.
- **Change**, on each line, until the job starts: tick the servers that kind of task goes to (one run of each task
  on each), whatever the file names, a server of the other kind with its warning; **Back to the file's own servers**
  undoes it. The choice is kept with the job, and set once it starts.
- Until it starts, a job's `"*"` tasks follow the servers' kinds, so a kind found or switched after the drop counts.
- When no server of a kind is up, its line says so and its `"*"` tasks wait, as any task whose server is down, until
  one is: a server of that kind coming up takes them, started or not. (1.4 refused a `"*"` item when no server was up.)

### Results and Check servers
- Each result line names its `kind`. A decision task's line holds its answers, usage and timing, and its state and
  questions with the messages' setting; the Items table shows its kind and its answers in a few words. `summary.json`
  adds `tasks` (each kind's runs, those done and their servers) for a jobpack with decision tasks. Nothing local, as
  before: no address, path, machine or user name, or key.
- Check servers gives each decision server one System One task (a Noul, a Choice and a Score, in our own words) in a
  Decision column; its chat checks say "a decision model", a text server's Decision cell "a text model". With no
  decision server up, the check and its card are as they were.

### Also
- `samples/sample-mixed.jobpack.json`: three chat tasks and two decision tasks, for `"*"`; `samples/jobrunner-kinds.png`.
- 1.4's settings, keys and job folders carry over, every switch on Auto. `VERSION` 1.5; the launcher's resources
  1.5.0.0. The release zip is also the update for 1.4's Update pop-up, which accepts it and installs it.
- Tests: 23 more (166; DPAPI itself runs on Windows only, and one runs only when given old jobpacks and 1.4's tool:
  their counts must match 1.4's and they must run whole), against stand-in text and decision llama-servers and a
  provider with a System One route. The page in Chromium: 21 checks of the cards, the lines, the pickers, the switch,
  a run of both kinds and Check servers, and 1.4's three runs again. A race in an update test's own helper fixed.

## 1.4 - 2026-11-16

Cloud providers with an OpenAI-style API - NanoGPT and OpenRouter first, and any other you add - beside your own
servers, with keys that are written once and a spending guard.

### Providers
- **Settings, Cloud providers**: a name, a base URL and a key, with quick picks for NanoGPT
  (`https://nano-gpt.com/api/v1`) and OpenRouter (`https://openrouter.ai/api/v1`). Added by you, by hand, and saved at
  once. Each takes 2 requests at a time by default (1 to 8).
- **The address**: `https` and a public host name - never an IP address, `localhost` or a name of this PC or a home
  network (`.local`, `.lan`, `.home.arpa`, `.internal`...). Each time it is reached, every address the name leads to
  must be on the public internet, and the connection goes to that very address, its certificate checked against the
  name: a name that leads home is never sent a request. The rule for your own servers is as it was.
- The tests alone may point a provider at a fake on this PC over plain http, by a switch no setting, page, file,
  argument or environment variable reaches.

### Keys, write-only
- Typed once and never shown again: the row says "a key is set", with Replace and Remove.
- Kept with Windows' DPAPI for your Windows account (`CryptProtectData` and `CryptUnprotectData` through ctypes,
  `crypt32.dll` loaded from the system folder), each bound to its provider and host, in `llm_jobrunner.keys.json`
  beside the settings, written atomically. An update never touches it; a copy taken to another account or PC does not
  read, and says so. Off Windows LLM Jobrunner keeps no key at all.
- Never in the settings, the page, `run.log`, the payload log, results, zips, exports, error texts or the start log.
- Sent only to its own provider's host, in the Authorization header; no redirect is followed. What a provider sends
  back passes a filter that takes out any key, even one split across two pieces of a stream.

### Cloud models as servers
- From a provider's `/models` list - searchable, its prices shown where the list gives them (NanoGPT's with
  `?detailed=true`, OpenRouter's per token), and "price not given" where it does not - you add a model with an
  optional name. It becomes a card: a cloud badge, the provider's name and the model, its list prices, no port or PC.
- Usable by its name in jobpacks (one namespace with the servers' names), in Chat (images only where the list says the
  model reads them) and in Check servers and a jobpack's `"*"`, when its card is ticked.
- Requests as for your servers: streamed, with time to first token, tokens per second (from the usage the provider
  reports) and Stop closing the request upstream; the time limit of Settings; OpenAI's fields alone (and OpenRouter's
  usage accounting). A 429 or 5xx answer, or a network fault, is sent again after `Retry-After` or 2 s and then 5 s:
  three sends at most; a `Retry-After` past 120 s fails the item, saying so.
- Usage is recorded, and the cost wherever the provider reports it (OpenRouter's `usage.cost`, NanoGPT's
  `x_nanogpt_pricing`): `cost_usd` on the result line, summed per server and for the job in `summary.json`, and shown
  under a chat reply. A price is never guessed.
- A cloud item's result names its provider by your name for it and its model, never its URL or key.

### The spending guard
- Before Start, Resume, Allow cloud or Check servers sends anything to a cloud model, the page shows how many requests
  go to which provider and an estimate where every price is known, and asks to go on; Cancel sends nothing. The
  server sends no more than the count you agreed to: a jobpack that would send more asks again.
- Caps in Settings, Cloud caps: a jobpack or a press of Check servers (100 requests and US$1.00 by default) and the
  session (300 requests and US$3.00); 0 turns one off. Money counts the costs providers report. At a cap, cloud items
  wait, and their card says why; raise the cap and they go on.

### The game
- Pause while I play holds cloud work too: nothing new starts. A cloud request under way finishes, as it holds none of
  the game's servers and cutting it would pay for it twice. The busy check and auto-pause stay with your own servers.

### Paste into Chat
- Ctrl+V (or the browser's Paste) in the Chat tab, wherever its focus is: an image on the clipboard - a screenshot, a
  snip from Windows' Snipping Tool (Win+Shift+S), an image copied in another program - is attached as one dropped or
  chosen with Attach is, with the same checks (PNG, JPEG, WebP or GIF, 8 MB each, 4 a message, only for a model that
  reads images), named "pasted image 1.png" and so on in the conversation. A copied file keeps its own name; text
  pastes into the composer as before. Nothing pasted is written to disk.

### Also
- A new conversation in Chat starts from its card, so Send is ready at once after a switch (it waited up to 2 s).
- 1.3.1's settings carry over with no provider and the caps at their defaults; its job folders load, their cloud
  counts at nought. `VERSION` 1.4; the launcher's resources 1.4.0.0. The release zip is also the update for 1.3.1's
  Update pop-up, which accepts it and installs it.
- Tests: 46 more (143; one, DPAPI itself, runs on Windows only), against fake providers in OpenRouter's and NanoGPT's
  ways. The page in Chromium: a provider added, two models put on the page, chat with a picture pasted, Check servers
  with a cloud card through the guard (23 checks), and the first run's 19 and the gaming PC's 17 again.

## 1.3.1 - 2026-11-16

Two fixes from the first run of 1.3 over 1.2, on a gaming PC whose servers run on the AI PC.

### This PC's PandorumLLM servers: Auto, Always or Never
- 1.2 did not read this PC's PandorumLLM folder while Servers on another PC was on: those servers are not theirs. 1.3
  turned that mode into address lines but dropped the rule, so a PandorumLLM folder found beside or inside the tool's
  folder on such a PC showed its servers as dead cards ("not running", "nothing listens at 127.0.0.1:1236 on this
  PC").
- A setting beside the PandorumLLM folder in Settings. **Auto**, the default: its servers show only while at least one
  of them answers on this PC; otherwise they fold into one quiet line, "PandorumLLM on this PC: 3 servers, none
  running", which opens to show them (your choice is kept in the browser). **Always**: shown running or not, as 1.3
  did. **Never**: the folder is not read, as 1.2 did for servers on another PC. A server a line of Settings lists is
  always shown.
- A 1.2 settings file with Servers on another PC on carries over as Never; a 1.3 file gets Auto, which folds such dead
  servers away with nothing to change.
- Check servers and `"*"` pick only servers that are up, and Check servers' card has no row for a server folded away.
  A dropped jobpack naming one of them (`slot1`...) is refused, saying they are not running; runs already queued keep
  their server and wait for it, as for any server that is down.

### Card titles
- A card's title is the name you gave the server in Settings; else PandorumLLM's label, for this PC's servers; else
  the name the server reports (its `--alias`); else "port N". When the title is not the server's own reported name,
  that name shows as a smaller line under it. 1.3 titled cards by the reported name, with yours only as a chip, so
  two servers started with names beginning "Server 2: ..." showed as "Server 2" twice although your names for them
  were unique.
- Two cards of the same title still both say so, now by title; a note names only cards on show.
- The same order wherever a server is named: Chat's list, its header and its export, the Terminal tabs, the Payloads
  tab, Running now, Check servers' rows and the result zip of a `"*"` jobpack (its result lines and `summary.json`),
  where "server" stands in for a port, as results hold none. A named jobpack's results keep the jobpack's own names.
- Check servers' rows and their runs share one name for two servers of the same title, the one that is up taking the
  plain name (1.3 could give the row of a server that was down the runs of one that was up).

### The header
- It names where the servers on show are, plainly, this PC and each other host once each: "on this PC and on
  192.168.x.y" (1.3 said "on this PC, 192.168.x.y", which read as one place).

### Also
- `VERSION` 1.3.1; the launcher's resources 1.3.1.0. The release zip is also the update for 1.3's Update pop-up, which
  accepts it (its name, a newer version, its manifest) and installs it.
- Tests: 15 more (97): the three modes against a stand-in PandorumLLM folder whose ports answer or not, both settings
  carried over, the title order, the reported name's line, twins, and the names in Chat, Payloads, Check servers and
  a result zip. The page in Chromium: a gaming PC's scene (17 checks), and the first run's 19 checks with 1.3.1's
  cards, whose screenshots are the samples again.

## 1.3 - 2026-11-16

### Servers
- **Servers by address.** Settings lists servers as `http://HOST:PORT`, each with an optional name jobpacks use, on
  any number of PCs. HOST is an IP address on this PC or your home network (127/8, 10/8, 172.16/12, 192.168/16,
  169.254/16, ::1, fc00::/7, fe80::/10) or `localhost`; anything else is refused with the reason, so the tool talks to
  your own machines only. "Servers on another PC" and its one address are gone: 1.2's settings carry over without
  loss - the AI PC's address and each name and port become lines of the list (on this PC when Servers on another PC
  was off, as 1.2 used them), and the address becomes Find servers' host. A setting this version does not know is
  left out at start, with a line in the start log.
- **Find servers**, in Settings and on the empty Servers card: it asks each port of a host (by default the last host
  used, ports 1200 to 1299; 200 ports a scan at most, 4 at a time, 1 s each, Cancel stops it) for a llama-server
  (`/props`, else `/v1/models`) and lists what answers with its model and context. **Add** puts one on the list at once.
- **Cards** keep everything 1.2 showed and the port on every card; a card shows its PC when the servers are on more
  than one; when two servers report the same name, both cards say so ("same name as the server at :1238").
  PandorumLLM's id for a server (slot1...) shows as a chip too.
- On the PC where PandorumLLM runs, its servers are still read from its folder every 10 s, and need no line.

### The Chat tab
- A tab beside Jobs, Terminal and Payloads: pick a server that is up; one conversation per server, kept in the tool's
  memory while it runs (a page reload keeps it; Quit forgets it), never written to disk, never in `run.log`, the
  payload log or the Payloads tab. **Export** downloads it as Markdown (the server's name and model, never its address
  or port; attachments listed by name); **Clear** empties it.
- Replies stream from `/v1/chat/completions` as the server writes them; **Stop** closes the request, so the server
  stops generating, and keeps what came. A system prompt, temperature, max tokens and thinking on or off for each
  conversation. Under each reply: time to first token, tokens per second and token counts, when the server reports them.
- **Attachments**, dropped on the conversation or chosen with Attach, shown as thumbnails and names before sending
  and removable: images (PNG, JPEG, WebP, GIF by their bytes; 8 MB each, 4 a message) go as `image_url` parts with a
  data URL, and only to a server whose model has vision - otherwise Attach says why; text files (UTF-8: txt, md,
  json, jsonl, csv, log, xml, yaml, toml, ini and source code; 512 KB each) are inlined as a fenced block under their
  name. Anything else is refused with the reason.
- **Game safety, as for jobs.** Pause while I play holds chat too: the composer says so and sends nothing, and a reply
  under way is cut and waits. A server seen busy with a request the tool did not send, or auto-paused, makes a
  message wait, visibly, with Cancel. A chat message goes before that server's next queued job item and never cuts
  one that is running.
- Replies and attachments are data: drawn as text, with light Markdown (paragraphs, lists, emphasis, code blocks)
  made from the text itself, never HTML; an image is shown only from the bytes you attached.

### Check servers, and the server "*"
- **Check servers** in the Jobs tab builds a jobpack in memory and queues it, started at once, on every server that is
  up: a greeting (time to first token), a short JSON answer (`response_format` json_object), a reasoning question with
  thinking on, a longer answer of about 300 tokens (tokens per second) and, for each server with vision, a picture the
  tool draws itself to describe. Its card has one row per server: up, each check passed or failed and why, the timings.
  The zip's `summary.json` carries the rows.
- A jobpack may name `"server": "*"`: every server that is up when the file is dropped, one run per server and item;
  an item with an image goes to those with vision. The servers are kept with the job, so a restart resumes the same
  runs. `samples/server-check.jobpack.json` is the same check, to drop as a file.

### From DataPiler
- **Install an update from a file** (DataPiler's DP32 and its update helper): the header's **Update** button opens a
  pop-up with a drop box, "Drop an LLM Jobrunner update here", and **Add file**, in every state. A zip is checked whole
  before anything is written: one `LLMJobrunner` folder, every name a path inside it (no `..`, no drive, no device
  name, no link, no encrypted entry), sizes capped, `manifest.sha256.txt` listing every file and each file matching
  its SHA-256, `llm_jobrunner.py` naming the tool and a version newer than this one, and no file an update never
  touches (the settings, the port file, the start log, the update and output folders). The pop-up shows its version,
  size and SHA-256 and what Install would replace, add and remove. **Install and restart** writes the files to
  `update\new\`, checks them again, stops the tool and runs this version's own update helper, which backs up every
  file it replaces or removes, puts the new ones in place (the script last), starts the new version on the same
  address and waits for it; if it does not come up within 45 s, every file is put back and this version starts
  again, saying why. The page reloads by itself; a swap cut off part way is put back at the next start. Nothing in
  the zip runs before it is verified and installed, and there is no online check.
- **The install check**: at each start, this copy's files against its own manifest, said in the Update pop-up (a
  statement, never a repair). `python llm_jobrunner.py --check-zip FILE` checks a zip as the pop-up does, and
  `--pack-release FILE` makes one (BUILD.md).
- **Job cards**: an **About** block (the jobpack's name and its `description`, which format 1 may now carry: 1 to 600
  characters, a newline starts a line); finished jobs fold to their title row, but those finished since the tool
  started stay open, and your own fold or unfold is kept in the browser; **Fold all** and **Unfold all**. Pause and
  Resume per job (the item in flight finishes, the rest waits); **Stop** (was Cancel) asks first. The drop zone keeps
  its Choose files button in every state.
- **The header** shows the full version. **Quit** asks the browser to close its tab. A page that loses the tool says
  so and carries on by itself if it comes back.
- **The page's server**: a refused request gets its answer, then the rest of its body is read and dropped before the
  connection closes; a request with no length or a `Transfer-Encoding` is refused; off Windows the port can be taken
  again past `TIME_WAIT`, so the page that asked for an update gets its address back.
- **The launcher**, as DataPiler's (adapted from 1.2's): Python looked for in PATH's own folders only; a start while an
  update runs only says so.

### The 1.2 review's 23 items
1. A server's address and port never reach a result: a failed run says "refused", "no answer within N s", "the
   connection broke" or "the stream ended early", and run.log names the jobpack's server name; only the card says
   where. Every error in a result passes the path-and-address cut as well.
2. A stream that ends before `[DONE]` or a finish reason is sent again (six faults at most), never saved as a success;
   a cut between or inside chunks is caught.
3. The monitor and every worker catch any fault, say it on the card or the start log, and carry on; a run in hand
   goes back to the queue. A server's odd JSON is type-checked; a lone surrogate in a reply becomes U+FFFD; new
   settings are swapped in whole.
4. A refused request closes its connection after its body is drained; no length or a Transfer-Encoding is refused;
   connections time out after 30 s; Fetch Metadata is checked, and every answer has Cross-Origin-Opener-Policy.
5. After a change of Settings, queued runs look their server up again; a run whose server is no longer set waits,
   and its card says so, until it is set again or the job is stopped.
6. A dropped file's name loses lone surrogates (U+FFFD) and control, format and line-separator characters.
7. Settings are type-checked whole (true is not a number); a settings file that does not read, of any kind, is logged
   and the defaults used; odd request bodies get a 400.
8. Every run and result line carries its item's place in the file (`item`), and resume keys on it, so a refused
   duplicate id never takes another item's result.
9. After a restart, a finished run keeps the parameters it was sent with.
10. A request's time limit counts from the start, before the first byte too, and a request already sent is never
    sent again ("stopped at N s").
11. Pause while I play cuts the request in flight: the run goes back to the queue, its attempt not counted, and the
    server is free for the game at once. The same holds for chat.
12. Every request asks for its usage (`stream_options.include_usage`); a server that sends none has it filled from its
    own counts (`prompt_n`, `predicted_n`).
13. JSON Lines: split on `\n` only (U+2028 and U+0085 stay inside strings), a one-item file without a header reads,
    and a first line with no `id` and a header's key is the header.
14. A folder name that is a Windows device name (NUL, CON, AUX, PRN, COMn, LPTn, before the first dot) gets a `_`;
    the `(2)` loop stops at 999.
15. Results describe an image by its type, size and SHA-256 instead of repeating its base64 on every run; the zip is
    built from a copy taken under the lock.
16. Two drops at once: each folder is claimed atomically, and the same file twice makes one job.
17. Stored jobs load with the caps that let them in and the server names they had; a folder that does not load is
    said in the start log; a folder whose jobpack does not write is removed; a failed write leaves no temp file.
18. The card, the folder and the zip carry one name (the page reads the zip's UTF-8 name); control and format
    characters such as the right-to-left override are dropped.
19. The launcher loads DLLs from the system folder only, looks for Python in PATH's own folders alone (never its own
    folder or the current one), and starts it isolated (`-I`).
20. Numbers from a server reach the page only as numbers, and the page draws them with `Number()`; every text is
    escaped.
21. The page and its API need a cookie that only a one-time ticket in the port file gets (HttpOnly, SameSite=Strict),
    so another program on the PC cannot read the token from the page. LLMJobrunner.exe opens the page with it.
22. Superseded by the address rules above: home networks only, by the address's own bytes.
23. Every reply is held to the time limit by a timer that closes its socket, and to 8 MB; Stop and Cancel close it at
    once, so the server stops generating.

### Also
- A title drops `.jobpack` from the file's name (`c14-probes.jobpack.json` is "c14-probes 2026-11-16").
- The defaults name no server: the list starts empty, and examples use invented names (writer, judge, seer).
- Tests: standard library only, fake llama-servers on loopback (`python -I -m unittest discover -s tests`), and the
  page driven in Chromium end to end.

## 1.2 - 2026-11-07

- Servers on another PC: the servers are the AI PC's, at its address, named by the `--alias` PandorumLLM started them
  with. Results named by the file's title and the day. The Terminal tab (each server's log) and the Payloads tab (every
  request this session sent). 1.0's settings carried over as jobpack names. Reviewed read-only on 2026-11-07: 23 items,
  all fixed in 1.3.
