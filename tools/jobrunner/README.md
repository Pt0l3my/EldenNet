# LLM Jobrunner 1.13

LLM Jobrunner runs jobpacks of prompts on your llama-servers, and on cloud models at the providers you add, and lets
you chat with each of them, from a page in your browser. Since 1.5 it also tells a text model from a decision model
(System One), and sends each task of a jobpack to the kind of model it is for. Since 1.5.1 a stopped or finished job's
failed and skipped runs can go again (Retry) or the whole file run again (Run again), each job's Tasks show which model
each task went to and can be changed at any time, and Running now is a log of recent runs. Since 1.6 the drop zone
also takes a folder of jobpacks, or a zip, 7z or tar archive holding them. Since 1.7 a server is titled by the model
it has loaded, and each run records the model it was sent to, read just before. Since 1.8 every name a server has is
read, none typed: its tag, the chip jobpacks use, is the short name of the model it has loaded, and follows it. It is
separate from PandorumLLM. It needs Python 3.10 or newer on PATH, standard library only.

## Where its servers come from
- **On the PC where PandorumLLM runs**, its servers are read from PandorumLLM's folder (`fleet-config.json`, read only)
  every 10 s: put the LLMJobrunner folder beside PandorumLLM's folder or inside it, or set the folder in Settings.
  They need no line in the server list, and their logs show in the Terminal tab. **This PC's PandorumLLM servers**
  (Settings, beside the folder) says when they show: **Auto**, the default, only while at least one of them answers on
  this PC, and otherwise they fold into one quiet line ("PandorumLLM on this PC: 3 servers, none running") that opens
  to show them; **Always**, running or not; **Never**, and the folder is not read.
- **On another PC** (the gaming PC, with the servers on the AI PC), PandorumLLM's folder is not there to read:
  **Find servers** and the server list in Settings replace it. List each server as `http://HOST:PORT`, such as
  `http://192.168.x.y:1236` with the AI PC's address, or press Find servers, give the AI PC's address, and Add what it
  finds. Any number of servers, on any number of PCs.
  - PandorumLLM's servers listen on 127.0.0.1 only. PandorumLLM on the AI PC opens each server's port on its own
    address to one PC: the one it names as its Remote PC (Proxy Setup, PC IP Addresses). That must be this PC.
  - These requests pass straight to the server, with no provider's settings applied and no record kept there.
  - The servers' logs stay on the AI PC, so the Terminal tab is for the PC PandorumLLM runs on.
  - A PandorumLLM folder beside or inside the tool's folder on this PC too is not where these servers run: with Auto
    its servers fold away while none of them answers, and Never leaves the folder alone.
- **PandorumLLM's server list** (1.9, from PandorumLLM 3.98 patch60): PandorumLLM can serve a read-only list of its
  servers at `http://HOST:PORT/fleet.json`, on its panel's port (50607 unless that was taken when it started). It is off
  in PandorumLLM until its Settings, Permissions, Remote Access, **Server list** is on, and another PC reads it only
  while Remote Access is on and lets that PC in. Give its whole address in Settings (**PandorumLLM's server list**); on
  the PC where PandorumLLM runs, a blank setting looks at its panel's port 50607 by itself while the folder is read.
  It is read every 10 s with the folder, and adds to each card: PandorumLLM's label and id, its state (starting,
  failed, stopped), its engine (llama.cpp or Basalt), and, while the server runs the model the list names, the model's
  own name as the card's heading, with its family and size. From another PC, a server of the list gets a card of its
  own when PandorumLLM forwards its port to this PC and it is not stopped, with no line in the server list.
  - The list never names a card for jobs or results: the title (the model file) and the tag stay as 1.8 reads them
    from each server, and so do results, Chat and Payloads. The heading shows only on the card.
  - **With the list off, refused, not answering, or from a PandorumLLM before patch60, nothing changes:** the cards are
    read as 1.8 reads them (the folder, the server list, each server's loaded model), and Settings says why the list
    was not read ("its Server list is off", "Remote Access is off, or does not let this PC in", "nothing answers
    there"). One missed look keeps the list's last word for 35 s, so no card flickers.
- A server's address is an IP address on this PC or your home network (127/8, 10/8, 172.16/12, 192.168/16, 169.254/16,
  ::1, fc00::/7, fe80::/10) or `localhost`. Anything else is refused: the tool talks to your own machines, and to the
  cloud providers you add, only.

## Cloud providers
Cloud models with an OpenAI-style API run beside your servers: NanoGPT and OpenRouter first, and any other such
provider you add.
- **Adding one:** Settings, Cloud providers. A quick pick fills NanoGPT's address (`https://nano-gpt.com/api/v1`) or
  OpenRouter's (`https://openrouter.ai/api/v1`), or give your own under Other; give it a name, type its key and press
  Add. Each change here is saved at once.
  - Its address is `https` and a public host name: never an IP address, `localhost` or a name of this PC or a home
    network (`.local`, `.lan`, `.home.arpa`, `.internal`...). Each time it is reached, every address its name leads to
    must be on the public internet, or nothing is sent. Providers are added only by you, by hand.
  - **Models**, beside it, reads its list of models: search it by name or id; its prices show where the list gives
    them (US dollars a million tokens), and "price not given" where it does not. **Add** a model, with a name if you
    like: it becomes a card on the Jobs tab, with a cloud badge, the provider's name and the model, and no port or PC.
  - A card is used by its name in jobpacks (the same names as your servers', so one name means one card), in Chat
    (images only where the provider's list says the model reads them) and, when its **Check servers** box is ticked,
    in Check servers and a jobpack's `"*"`.
  - Each provider takes 2 requests at a time (1 to 8, beside its name). A 429 or 5xx answer, or a dropped connection,
    is sent again after the provider's `Retry-After` or 2 s and then 5 s: three sends at most. The time limit is
    Settings' seconds a request. Stop closes the request, so the provider stops generating.
  - Thinking on asks OpenRouter's and NanoGPT's models to reason; off asks nothing, so a model's own way holds.
- **Keys:** typed once and never shown again. The row says only "a key is set", with **Replace** and **Remove**.
  - Kept with Windows' DPAPI for your Windows account, in `llm_jobrunner.keys.json` beside the settings; never in plain
    text. An update never touches that file. Taken to another account or PC, a key does not read there: set it again.
    On any system but Windows, LLM Jobrunner keeps no key, so its providers cannot be used there.
  - Never in the settings, the page, `run.log`, the payload log, a result, a zip, an export or an error's text.
  - Sent only to its own provider's host, in the Authorization header; no redirect is followed. Anything a provider
    sends back is cleared of keys before it is shown or kept.
- **The spending guard:** before Start, Resume, **Allow cloud** or Check servers sends anything to a cloud model, the
  page shows how many requests go to which provider, an estimate where its list gives every price (each prompt at
  about 4 characters a token and each reply at its max tokens), the retries and the caps, and asks to go on. Cancel
  sends nothing; Go on sends no more requests than it showed.
  - Caps, in Settings, Cloud caps: a jobpack or a press of Check servers (100 requests and US$1.00 by default) and
    this session (300 requests and US$3.00). 0 turns one off. At a cap, cloud items wait, and their card says why;
    raise the cap, and they go on. A line under the cards gives the session's cloud requests and reported costs.
- **Costs:** recorded only as a provider reports them - OpenRouter's usage accounting, NanoGPT's pricing - never
  guessed from a list price. Each such result line carries `cost_usd`, `summary.json` sums them, and a chat reply shows
  its own. With a provider that reports none, only the request caps apply.
- **The game:** Pause while I play holds cloud work too: nothing new starts. A cloud request under way finishes, as it
  holds none of the game's servers and cutting it would pay for it twice. The busy check and auto-pause are for your
  own servers only.
- **Results** name a cloud item's provider by your name for it, and its model: never its address or key.

## Text and decision models
A llama-server holds either a **text model**, which answers chat, or a **decision model** (System One, such as an LFM2
"d1"), which writes no text: it takes a state and typed questions at `POST /v1/systemone` and answers with the option
or score it picks, its probabilities and its confidence. A chat request sent to a decision model only gets an error
back, so LLM Jobrunner keeps them apart.
- **Each card says which it is**: a chip, **Text** or **Decision**, whose tooltip says what told it so. It is found
  with no generation spent, whenever the server comes up or loads another model, every 30 s, and at Check servers:
  - its `/props` naming System One or a decision type, by a key or a text value (a template named `systemone`, a
    decision type);
  - else an empty request to `POST /v1/systemone`: a decision server answers that the request is not valid; a text
    server answers 404 (no such route) or that it is not a decision model;
  - and, at run time, a chat request answered with a decision model's error ("...a decision model without text
    generation, use /v1/systemone") marks the server Decision at once. A System One request answered "not a decision
    model" (or 404) does the same the other way.
  - Nothing either way is Text, as every server was before 1.5. Only which signal decided is written in
    `llm_jobrunner-start.log`, never what `/props` held, nor a path.
- **A kind known leaves the wrong server out (1.5.1).** When a server's kind becomes known or changes (Check servers,
  a look at it, or a request's answer), every started job's `"*"` tasks of the other kind leave that server's share at
  once: its runs there not yet sent leave the job, never sent and not counted (a task's last run waits for a server of
  its kind instead). Runs already sent (the one that met the error) stay as they were, out of the job's plan, and
  Retry can send them elsewhere. A server the file names, or that you picked, keeps its tasks: they are skipped with
  the reason, never failed, and its line keeps its ⚠.
- **Looked at before routing (1.5.1).** A dropped file is routed on kinds that are known: a server whose kind has not
  been looked for, for the model it has now, is looked at first, and no job's run goes to a server before its look.
- **The switch** beside the chip: **Auto** follows those signals; **Text** or **Decision** is your word, over all of
  them. It is kept in the settings for that server's address and the model file it has loaded, so another model at the
  same address starts on Auto again.
- **A cloud model** is Text, unless its provider's list says it is a decision model: OpenRouter's (its output
  modalities name decisions), which is then asked through OpenRouter's System One route (`{base}/systemone`, as its
  reference has it for Jev), with the key, the spending guard (a decision request's estimate is its state and questions
  at about 4 characters a token; its answer costs nothing) and the costs it reports, as for chat. Another provider's
  models are always Text there; the switch can say otherwise for one.
- **Chat** lists text models only; a message to a decision model is refused, saying so.
- **Check servers** gives each decision server one System One task of its own (a Noul, a Choice and a Score about an
  invented customer's message) in a **Decision** column, and its chat checks say "a decision model"; a text server's
  Decision cell says "a text model". With no decision server up, the check is as it was.

## Start and stop
- **Start:** double-click `LLMJobrunner.exe`. It works as `PandorumLLM.exe` does:
  - it starts `llm_jobrunner.py` beside it, with no console window, using a Python it finds on PATH (never one lying in
    its own folder or the current one), isolated (`-I`);
  - it waits for the port file the tool writes once its page is up (`llm_jobrunner.port`);
  - it opens the page in your browser with a one-time ticket from that file, which the page swaps for its cookie.
  - Starting it again while it runs just opens the running page. While an update installs, it only says so.
- **Stop:** press **Quit** on the page; it asks the browser to close the tab. Finished results stay in the output
  folder, and what was left resumes at the next start. Chat is forgotten.
- **If it does not start:** the exe says so after 24 s, and `llm_jobrunner-start.log` beside it says why.
- **Without the exe:** `python llm_jobrunner.py` opens the page itself. Add `--port 8790` for a fixed port, or
  `--no-browser`. Ctrl+C stops it too.
- **Windows' warning:** the exe is unsigned, as PandorumLLM's is, so Windows may warn on its first start: More info,
  then Run anyway. Its source is in `launcher-src`, and `BUILD.md` says how to build it yourself.
- **Run from one folder:** the tool keeps its settings, port file, logs and update files beside itself. Keep the
  folder in your own user folder (Downloads, Documents...), which other accounts on the PC cannot read.

## Moving from 1.12.1, 1.12, 1.11, 1.10, 1.9.2, 1.9.1, 1.9, 1.8, 1.7, 1.6, 1.5.1, 1.5, 1.4, 1.3.1, 1.3 or 1.2
- **From 1.12.1, 1.12, 1.11, 1.10, 1.9.2, 1.9.1 or 1.9:** drop `LLMJobrunner-1.13.zip` on the Update pop-up. Everything
  carries over as it is. A jobpack that is part way comes back paused, with every reply it has: press Resume. The queue
  is empty after the restart: press Start again on the jobs that waited.
- **From 1.8:** the same zip, on the Update pop-up. Everything carries over as it is; PandorumLLM's
  server list is blank, and read only once PandorumLLM serves it (above).
- **From 1.7:** the same zip, on the Update pop-up. The settings, keys and job folders carry over, but
  the names you typed for servers in Settings are let go (the start log says how many): each server is named by its
  tag, the model it has loaded. A jobpack that names a typed name (`writer`) now waits, saying "nothing answers to
  writer now": give it the tag on the card of the server you mean (`example-12b`), or `"*"`.
- **From 1.6:** the same zip, on the Update pop-up, with the same change of names as from 1.7.
- **From 1.5.1:** the same zip, on the Update pop-up. The settings, keys and job folders carry over as they are.
- **From 1.5:** the same zip, on the Update pop-up. The settings, keys and job folders carry over; a job made by 1.5
  or 1.4 can be retried and run again, and a server of the wrong kind in its `"*"` leaves its plan as soon as its kind
  is known.
- **From 1.4:** drop `LLMJobrunner-1.8.zip` on the Update pop-up (or unzip it over the folder). The settings, keys and
  results carry over as they are, every switch on Auto. Old jobpacks are all chat, and run as before.
- **From 1.3.1 or 1.3:** the same zip, or unzip it over the folder. The settings and results carry over as they are,
  with no cloud provider yet and the cloud caps at their defaults; from 1.3, This PC's PandorumLLM servers are on
  Auto.
- **From 1.2:** unzip it over 1.2's folder (your settings file and output folder stay), or into a new folder and copy
  `llm_jobrunner.config.json` across. 1.2's settings carry over without loss: with Servers on another PC on, each
  server name and port becomes a line at the AI PC's address, and This PC's PandorumLLM servers is Never, as 1.2 never
  read them; with it off, at this PC, as 1.2 used them; and the AI PC's address becomes Find servers' host.
- Later versions install from the Update pop-up.

## What it does
- **The page** is served on 127.0.0.1 only and answers only itself: its own address, its own origin, the browser's
  word that a request comes from the page itself (Fetch Metadata), the cookie its one-time ticket was swapped for,
  and a token made at each start. So neither a website nor another program on the PC can drive it (a program running
  as you could read the port file, as it could any of your files). It works offline under a strict Content Security
  Policy: no CDN, no remote font or script.
- **Servers** (Jobs tab): one card per server, titled by the model it has loaded now: the model file's name without
  its extension (`.gguf`, or any other of letters alone, 1.8) and without a split file's part (`-00001-of-00003`), so
  the title never names a model it had before (1.7). While no model is read (the server down, or not looked at yet),
  the title is PandorumLLM's label, for this PC's servers; else the name the server reports (the `--alias` it was
  started with); else its port. The `--alias`, else PandorumLLM's label, shows as a smaller line under the title when
  it is neither the title nor PandorumLLM's id; it may name a model the server had before, or the server itself. Each
  card shows its state, the model file it has loaded (read at each look, every 2 seconds, and before every request),
  its port, its PC when the cards on show are on more than one, context, slots, vision, and the names jobpacks use for
  it: its **tag** and PandorumLLM's id. When two cards have the same title (the same model), both say so ("same name
  as the server at :1238"). A server that does not answer says why. With no server yet, the card offers Find servers.
  Each card says whether it holds a text or a decision model, with its switch (Text and decision models, above).
  With PandorumLLM's server list read (1.9), a card is headed by its model's own name while the server runs the model
  the list names (hover it for the file's name), with the engine, family and size as chips, and PandorumLLM's word on a
  server that does not answer ("starting, says PandorumLLM"). An `--alias` that is only the model file's name is not
  shown as another name (1.9).
  - **The tag** (1.8) is the short name of the model the server has loaded, read with it at every look: its family,
    size and fine-tune, without its quantisation or format, in lower case with dashes. The name is cut at the first
    quantisation word after the size (`Q4_K_M`, `IQ4_NL`, `i1`, `NVFP4`, `F8`, `BF16`, `UD`...), or after its first
    word when it gives no size: `Example-4-Rose-31B-v1.F8-NVFP4.gguf` is `example-4-rose-31b-v1`,
    `Example-3.3-70B-Instruct-Q4_K_M.gguf` is `example-3.3-70b-instruct`. Two quantisations of one model share a tag;
    the title names the file. No name is typed for a server anywhere: one typed for one model would stay on it when it
    loads another.
  - The header says where the servers on show are, this PC and each other address once each: "on this PC and on
    192.168.x.y".
  - The same title names a server everywhere: Chat, Terminal, Payloads, Running now, Check servers' rows and the
    result zip of a `"*"` jobpack. Until a server's model is read, its runs say "server 3" for the third card on the
    page (a result holds no port), and take the model's name as soon as it is (1.10). A `"*"` run takes its name as it
    is sent, so a run a newly loaded model answers carries that model's name.
- **Check servers** (a test job for the servers): on every server that is up, a greeting (time to first token), a
  short JSON answer, a reasoning question with thinking on, a longer answer of about 300 tokens (tokens per second)
  and, for each server with vision, a picture the tool draws itself to describe; a decision server gets one System One
  task instead. It starts at once; its card shows one row per server on show (none for servers folded away): up, each
  check passed or failed and why, the timings.
- **Drop zone, Choose files or Choose folder:** each `.json` or `.jsonl` file is checked as it arrives. Its card shows
  the item count, its servers and any refused items or ignored fields. Nothing runs until you press Start.
  - **A folder** (1.6), dropped or chosen, is looked through in the browser: its subfolders to 8 levels down, and at
    most 500 files. Hidden and system files and folders are skipped (a name starting with a dot, `__MACOSX`,
    `Thumbs.db`, `desktop.ini`). Its job files go one by one, as a file dropped alone does, and its archives as an
    archive dropped.
  - **An archive** (1.6) is sent whole and opened by the tool in memory, by its first bytes, not its name. Each
    `.json` or `.jsonl` file in it, at any depth and hidden and system files skipped as in a folder, is checked and
    queued as if dropped alone, under its own file name. Nothing in it is written to disk, used as a path or run.
    - A zip: stored, or packed with deflate, bzip2 or LZMA. An encrypted zip is refused, saying so.
    - A 7z: Copy, LZMA, LZMA2, Deflate or BZip2, solid or not. Any other method (a filter such as BCJ, PPMd, an
      encrypted 7z) is refused, naming it: repack it as a zip, or as 7z with LZMA2.
    - A tar, plain or compressed with gzip, bzip2 or xz (`.tar.gz`, `.tgz`...): its plain files only.
    - One job file compressed alone: `.json.gz`, `.jsonl.bz2`, `.json.xz` and so on.
    - Anything else, a RAR among them, is refused, naming what is taken. An archive inside an archive is not opened,
      and the notice names it; other files are counted as skipped. An LLM Jobrunner release zip is refused (use
      Update), and so is a job's results zip (the results of a job, not jobs).
    - Caps: an archive of 128 MB at most, holding at most 10,000 files and unpacking to 512 MB at most; each job file
      within the file cap (Settings, 2 MB), checked by its stated size and again as it unpacks; at most 200 job files
      from one drop. A damaged archive, or a damaged file in it, is refused with its reason.
  - **One notice** for each drop: how many jobpacks were added (or seen before), each file refused and why, and what
    was skipped or not taken. One job file dropped alone gets 1.5.1's notice.
  - **Tasks** (1.5.1), a section of each card that folds and unfolds as a card does: unfolded until the job has
    stopped or finished, folded after, your own choice kept in the browser, and reached by Fold all and Unfold all.
    Its line names each kind and its servers: "Chat: writer, scribe · Decision: decider". Unfolded, it holds:
  - **Where each kind runs**, from the moment it lands: "Chat tasks → writer, scribe" and "Decision tasks → decider",
    one line for each kind it has. A server of the other kind on a line is marked ⚠, with a warning under it (a file
    that names one is shown so, never refused silently). When no server of a kind is up, the line says so, and those
    tasks wait until one is, as any task whose server is down; a server of that kind coming up takes them. A server
    whose runs are no longer in the job's plan is named as "out of the plan".
  - **Change**, on a line: tick the servers that kind of task goes to (one run of each task on each), whatever the file
    names; none ticked, and they wait until you tick one. A server of the other kind can be ticked, with its warning.
    "picked" marks your choice; **Back to the file's own servers** undoes it. It can be used at any time but a job's
    last moments: before Start; while it runs or is paused, when a change applies to its runs not yet sent (a run done
    or under way stays as it is, and a task already sent gets no new run); and once it has stopped or finished with
    failed or skipped runs, when it is kept for Retry. Only what cannot change is locked, and the section says why.
  - **Each task**, its kind and, for each server, its runs' states there (queued, running, done, failed, skipped), so
    you see which model each task went to; a run out of the plan is dimmed.
  - Until it starts, its `"*"` tasks follow the servers' kinds: a kind found, or switched, after the file was dropped
    sends them where they belong.
- **Queue:** the newest job is at the top. Start, Pause, Resume, Stop (it asks first) and Remove for each file. Pause
  lets the item in flight finish and holds the rest. Each server takes one request at a time, and a job's servers run
  side by side.
  - **The queue** (1.9.2): Start on a job while another runs puts it in the queue, and it starts by itself. The queue
    goes in the order you pressed Start; a queued card shows its number, and **Leave the queue** takes it out. Resume,
    Retry, Run again and a file dropped again wait their turn the same way; Check servers goes at once, beside whatever
    runs.
  - **Each server goes through the queue on its own** (1.13): as soon as it has finished its part of one job it starts
    on the next, without waiting for the other servers, so two jobs or more can run at once. It always finishes its part
    of the earlier job first, and passes over a job that has nothing for it. A cloud provider does the same.
  - **Pause** on a job that runs holds that job alone: a server goes on with the other jobs that run already, but no new
    one starts from the queue until you press Resume (the job goes on with its own turn) or Stop. With nothing else
    running, **Start now** on a queued job goes past the paused one.
  - A server that is down, used by the game or held by Pause while I play starts no job, and its part of the earlier job
    stays first. A cloud provider whose part of a job waits at a cap, or for your go-ahead, starts no later one.
  - A restart empties the queue: its jobs come back paused, as those that ran do.
  - **Retry failed and skipped (N)** (1.5.1), once a job has stopped or finished with failed or skipped runs: exactly
    those runs go back into the same job and start, routed by its Tasks as they are now (change them first: untick a
    server, tick another). Each goes again on its own server if it is still in the plan; else it moves to a server of
    the plan that has not done its task; one with no place left (its task done on every server of the plan) leaves the
    job. A done run is never sent again. A retried run's new result replaces its old one in `results.jsonl` and the
    zip, so each holds one result a run; the counts and the bar follow, and the card says when it was retried (a time
    of day, on the page only) and what went where. Stop, Retry again and Remove work as for any job.
  - **Run again** (1.5.1), once a job has stopped or finished: a new job from the same file, as dropping it again makes
    one (its `"*"` on the servers up now, a folder of its own: `(2)`), with this job's picks, started at once (or in its turn); the old
    job and its results stay as they are. Dropping the file again resumes its newest job.
  - Cloud requests that Retry or Run again would send go through the spending guard first, as Start's.
  - Each card's border says how far its job is (1.11): **amber** not done yet (ready, queued, running, paused or
    stopped), **green** done, **blue** done and its zip downloaded. The tool remembers a download over a restart; a
    Retry's new results make the card green again until you download them. A job done before 1.11, which first noted
    the downloads, is blue (1.12).
  - While a job runs, its Tasks and its Items table follow the newest done task (1.12), its row tinted, with the next
    three under it. With several servers it is the one furthest down of what each finished last. Scroll a table and it
    stays where you put it, and says so; **Follow the newest done** under it takes it back.
  - Each card has an **About** block: the jobpack's name and its description.
  - Finished jobs fold to their title row, except those finished since the tool started; click ▸ to unfold, or use
    Fold all and Unfold all. Your choice is kept in the browser.
  - The Items button opens the results table: id, status, first-token time, total time, tokens, t/s and the reply
    (for a decision task, its kind and its answers in a few words: "team: shipping 0.84 · mood 1.20"). Click a row
    for its payload log: the request as sent and the response as received.
- **Running now** (1.5.1) is one box of fixed height, so the page never moves as runs start and end: a log in a
  terminal's style, newest at the bottom. Each run has a small box of its own with two lines (1.12):
  - the first: when it was sent, its server, the tokens the server read and wrote, how fast it did each (`tps`, tokens
    a second), how long the run took, how much of the prompt the server still had from before (`cache 1175/1182 99%`;
    the tokens read are the rest), and its task. Click the task for the run's payloads;
  - the second: when the reply was there, and the reply. It streams while the run is under way, and stays. A failed, a
    skipped or a put-back run says why here.

  It follows the newest run unless you scroll up, says so, and **Jump to newest** follows again; drag its corner to make
  it taller. While you are scrolled up, the runs you read stay in sight, up to 2,000 older ones too (1.12.1). It keeps
  the last 2,000 runs with up to 4,000 characters of each reply, in the tool's memory only, and none of them at Quit.
  A reply in Chat shows as "answering in Chat", with no text. What is kept on disk of a run is its line in the log
  below.
- **Download logs** (1.10), at the top of the page: every log in one `.7z`, to send when something looks wrong. The
  tool keeps a log of what it does in `logs/jobrunner.log` beside itself, each line with its time to the millisecond:
  - the tool's own start, stop, update, saved settings (which, not what they hold) and any fault, with the file, the
    line and the function it came from;
  - each server as it changes: up, down and why, the model it loads, its kind, and why its queue waits;
  - each jobpack: added, started, queued, paused, finished, with its counts, and every minute how far it is and what
    each server has left;
  - each run: sent to which server and model, and how it ended, with its times, tokens and speed, or why it failed;
  - each button pressed on the page, and each request the page was refused.
  - It holds no prompt, reply, chat text, key, address or folder. It names your models and your jobpacks. A file is
    4 MB at most, and the last six are kept.
  - The `.7z` holds these files, the start log, the update's log, each of the 60 newest jobs' `run.log` with how far it
    was (`job.json`), and `now.json`: the servers and settings as they stand, without addresses or folders.
- **Chat tab:** pick a server that is up (a text model: a decision model writes no text); one conversation per
  server.
  - Replies stream as the server writes them. **Stop** closes the request, so the server stops generating.
  - A system prompt, the temperature, max tokens and thinking on or off, for each conversation.
  - After each reply: time to first token, tokens per second and token counts, when the server reports them.
  - **Attachments**: drop files on the conversation, press Attach, or paste (Ctrl+V); they show as thumbnails and
    names before you send, and × removes one. Images (PNG, JPEG, WebP, GIF; 8 MB each, 4 a message) go only to a
    server whose model has vision (its card's vision chip; for a cloud model, where its provider's list says so); text
    files (UTF-8: txt, md, json, jsonl, csv, log, xml, yaml, toml, ini and source code; 512 KB each) are put in the
    message as a block under their name. Anything else is refused, with why.
  - **Paste** (Ctrl+V, or the browser's Paste), wherever the focus is in the Chat tab: a screenshot, a snip from
    Windows' Snipping Tool (Win+Shift+S) or an image copied in another program is attached as one dropped is, with the
    same checks, named "pasted image 1.png", 2, 3... in the conversation. A copied file keeps its own name; pasted text
    goes in the message as ever. Nothing pasted is written to disk.
  - The conversation lives in the tool's memory: a page reload keeps it, Quit forgets it, and it is never written to
    disk, to `run.log`, to the payload log or to the Payloads tab. **Export** downloads it as Markdown (the server's
    name and model, never its address or port; attachments by name); **Clear** empties it.
  - Replies and attachments are shown as text, with light Markdown (paragraphs, lists, emphasis, code blocks), never
    as HTML; an image is shown only from the bytes you attached.
- **Terminal tab:** one tab per running server, as Windows Terminal stacks its tabs. Each shows the server's log as
  PandorumLLM writes it (`logs/srv_<server>_<n>.log`), live, with warnings in yellow and errors in red.
- **Payloads tab:** each job request sent this session is a row, newest first, with its server, its jobpack name,
  the jobpack and item, its status, tokens, t/s and times. Filter by server, and click a row for the request and the
  response over the page. Chat is never in it.
- **Game safety:**
  - **Pause while I play** holds jobs and chat, and cuts whatever is running at that moment: a job's run goes back
    to the queue (its attempt not counted), a chat reply waits, so the game has its server at once.
  - **A busy check before every request:** a busy server makes the queue (and a chat message) wait. It never fails a job.
  - **Auto-pause:** a server seen busy with a request the tool did not send (the game's) waits until it has been idle
    for the minutes set (10 by default). "Don't wait" on its card ends that early. A chat message waits too, and says
    why, with Cancel.
  - A chat message goes before its server's next queued job item, and never cuts one that is running.
  - A server without the `/slots` endpoint gets nothing, as its use by the game cannot be seen.
  - Job requests skip the prompt cache (`cache_prompt: false`), so their timings are honest; chat uses it, as a
    conversation repeats its start. Either takes the slot: your game's next line on that server reads its prompt again.
- **Faults:**
  - A bad item fails alone, with its reason.
  - A dropped connection, or a stream that ends before its end, is tried again after 2, 5 and 15 s. After that its
    server counts as down, and its queue waits until it answers. Six faults and the run fails.
  - A request past its time limit (300 s by default, counted from the start) is stopped, and never sent again. A reply
    is at most 8 MB.
  - A stopped run resumes: press Resume after a restart, or drop the same file again.
  - After a change of Settings, a run whose server is no longer set waits and says so.
- **Update:** the header's **Update** button. Drop an LLM Jobrunner release zip on the pop-up, or press Add file.
  - It is checked whole before anything is written: its manifest (`manifest.sha256.txt`, every file's SHA-256), the
    tool's name, a version newer than this one, no path outside the folder, no links, sizes capped. It shows the zip's
    SHA-256 to compare with the one sent with it, and what Install would replace, add and remove.
  - **Install and restart** stops the tool, backs up its files, puts the new ones in place and starts the new version
    on the same address; the page reloads by itself. If the new version does not come up, every file is put back and
    the old version starts again, saying why. Your settings, output folder and results are never touched.
  - The pop-up also says whether this copy's files still match its own manifest. There is no online check: the tool
    opens no connection but to your servers and the cloud providers you add.
- **Settings:**
  - the servers, as `http://HOST:PORT` alone (1.8: each is named by its model), and Find servers (a host, a range of
    ports);
  - the cloud providers, their keys and their models on the page (saved at once), and the cloud caps;
  - PandorumLLM's folder (blank to find it, on its own PC), and This PC's PandorumLLM servers: Auto, Always or Never;
  - PandorumLLM's server list (1.9): its address, or blank, and how its last read went;
  - the output folder;
  - the default max_tokens, temperature and thinking;
  - the caps and the auto-pause minutes;
  - whether results carry their messages;
  - the page's port.

## The output folder
Each jobpack is named by its request file's title and the day it was dropped: `c14-probes 2026-11-16` for
`c14-probes.jobpack.json`. That is its card's name, its folder's and its zip's; a second file of that title on the same
day gets `(2)`. The servers and models it used are inside, on every result line. Its folder holds:
- `jobpack.json`: the file as dropped, used to resume, to Retry (after a restart too) and to Run again;
- `results.jsonl`: one line per run, written as each finishes; a retried run's new line replaces its old one;
- `payloads.jsonl`: the payload log, with each request as sent and its response;
- `run.log`: ids, server names, statuses and times only, with no prompt or reply text, and what each Retry did;
- `state.json`: its state, its servers and picks, its runs out of the plan, and when it was retried.

These stay on your PC. **Download zip** gives the file you share:
- `results.jsonl`: one line per run, with `item` (its place in the file, from 1), `id`, `run`, `ok`, `server` (the
  jobpack's name for it; for `"*"`, the card's title when the run was sent), `model` (the model it was sent to, read
  from the server just before: the file's name only; a cloud model's id), `reply`, `reasoning` (when the model gave
  one), `finish_reason`, `usage`, `timings` (the server's own prompt and generation figures), `first_token_s`,
  `total_s`, `params`, `error` when it failed, and `messages` (Settings, on by default; an image said by its type, size
  and SHA-256, not its bytes); a cloud item adds `provider` (your name for it), `tokens_per_s` (from its reported
  usage) and `cost_usd` where the provider reported a cost. Each line names its `kind`: `chat`, or `systemone` for a
  decision task, whose line holds `item`, `id`, `run`, `ok`, `kind`, `server`, `model`, `answers` (under each question
  id, as they came: its `type` and the `choice`, `score` or `noul`, the `probabilities`, the `legend` and the
  `confidence`; a refusal as it is), `usage`, `total_s`, `error` when it failed (a question with no answer fails it,
  naming it; the answers that came stay), and its `state` and `questions` with the messages' setting; a skipped task
  has no line;
- `summary.json`: its title, the jobpack's own name and description, its file's sha256, counts by status,
  first-token time, total time and t/s per server (median, 90th percentile and maximum), the model names (`models`,
  with each one's runs, where a server's runs went to more than one model), the tool's
  version, start and end times in UTC, and for Check servers its rows; for a cloud model, its provider and the costs
  reported (`cost_usd`, `runs_with_cost`), and the job's cloud requests (`cloud`); with decision tasks, `tasks`: the
  runs, those done and the servers of each kind; once it was retried, `retries`: how many times (never when).

Neither file holds an address, port, IP, path, machine or user name, key, or `cache_n`. A server's error text is cut
before any path or address, and a provider's is cleared of keys.

## Jobpack format 1
```json
{"format": "jobpack/1", "name": "c14-probes", "server": "example-12b",
 "description": "Voice probes for the pedlar, two temperatures.",
 "defaults": {"max_tokens": 256, "temperature": 0.8, "thinking": false},
 "items": [
   {"id": "p001", "system": "...", "prompt": "..."},
   {"id": "p002", "messages": [{"role": "system", "content": "..."}, {"role": "user", "content": "..."}],
    "max_tokens": 120, "response_format": {"type": "json_object"}},
   {"id": "p003", "prompt": "...", "repeat": 5, "seed": 100},
   {"id": "p004", "server": "*", "prompt": "..."},
   {"id": "d001", "kind": "systemone", "server": "example-d1-3b",
    "state": {"ticket": "My card was charged twice.", "order": "A-104"},
    "questions": {
      "refund": {"type": "noul", "instructions": "Does `ticket` ask for money back?"},
      "team": {"type": "choice", "instructions": "Which team should take `ticket`?",
               "criteria": {"billing": "Charges and refunds.", "shipping": "Parcels.", "accounts": "Sign-in."}},
      "mood": {"type": "score", "instructions": "How upset is the writer?",
               "criteria": ["Calm.", "Annoyed.", "Angry."]}}}
 ]}
```
JSON Lines works too, one item per line, with an optional header object first (a first line with no `id`). Without a
header, the file's name is the jobpack's name and each item names its server.

- `server`, for the whole file or per item: a server's tag (1.8, such as `example-12b`: whichever server has that
  model loaded and is up, the first card's when two have it), its title (the model file, such as `example-12b.Q4_K_M`:
  that file and no other quantisation; case and spaces aside), a PandorumLLM server's id (`slot1`, `slot2`, ...: that
  server, whatever model it holds), a cloud model's name, or `"*"`.
  - A run named for a model is never sent to another model. When no server up has it (it is not loaded, or its server
    is down), the run waits, saying "nothing answers to example-12b now", and goes as soon as a server loads it; a
    server that loads another model while a job runs leaves that job's runs named for the model before waiting. A
    name nothing answers to when the file is dropped is taken the same way, and waits (a typed name of 1.7 too).
  - A file naming one of this PC's PandorumLLM servers while they are folded away (Auto, none of them running) is
    refused, saying so; runs already queued keep their server and wait for it.
  - `"*"` means every server of the item's kind that is up when the file is dropped, and every cloud card ticked for
    Check servers: one run per server and item (and per repeat). An item with an image goes to those whose model has
    vision. When none of its kind is up, it waits for one (1.4 refused it). The servers are kept with the job, so a
    restart resumes the same runs, and each result line names its server.
    `samples/server-check.jobpack.json` uses it: the same check as the Check servers button, to drop as a file.
- `description`: optional text of 1 to 600 characters, shown in the card's About block; a newline starts a line, and
  no other control character is taken.
- `kind`, on the defaults or an item: `"chat"` (the default: every file before 1.5 is all chat) or `"systemone"`. A
  chat task goes to text servers, a System One task to decision servers: `"*"` sends each to every server of its kind
  that is up, and a server named of the other kind is a warning on the card (Queue, above).
- Each item has an `id` (1 to 64 characters from `A-Z a-z 0-9 _ -`, unique in the file) and either a `prompt` (with
  an optional `system`) or `messages` (roles system, user, assistant).
- A `systemone` item has a `state` and `questions` instead, as System One's reference (OpenRouter's and TypeSafe's)
  has them, and may have `server` and `repeat`; any other field, the sampling ones too, is ignored and reported:
  - `state`: text, a JSON object or an array, not empty, 256 KB at most, with no image (yet);
  - `questions`: 1 to 64 ids (as an item's) to questions, each answered under its id:
    - `"type": "choice"`: `criteria` of 2 to 255 options, each a name (1 to 200 characters) and its description;
    - `"type": "score"`: `criteria` of 2 to 10 levels, from the low end to the high;
    - `"type": "noul"`: a yes or no, with `instructions`, and `criteria` of `"true"` and `"false"` if you like;
    - each with optional `instructions`; an instruction, an option or a level is text, or a JSON object or array, of
      16 KB at most. A field a question does not know is left out and reported.
  - A Box question needs an image in the state, which a jobpack does not carry yet: it is refused, saying so.
  - A malformed item is refused alone, with its reason ("question team is a Choice: its criteria are 2 to 255
    options, each a name and a description").
  - `samples/sample-mixed.jobpack.json` holds both kinds, for `"*"`.
- Optional fields:
  - `max_tokens`: up to 2048 (the cap);
  - `temperature` 0 to 2, `top_p` and `min_p` 0 to 1, `top_k` 0 to 200, `seed`;
  - `stop`: up to 4 strings of 64 characters;
  - `thinking`: true or false;
  - `response_format`: `json_object`, or a `json_schema` of 16 KB at most;
  - `repeat`: 1 to 1000 runs, with seeds `seed`, `seed+1` and so on.
- Images go only to a server whose loaded model takes them, as `data:image/png` or `data:image/jpeg` base64 URLs. Each
  is checked by its bytes: its signature, at most 4096 x 4096 and 8 MB.
- Any other field is ignored and reported. A file is data only: nothing in it is run, evaluated or used as a template.
- Caps (Settings): 2 MB a file, 2,000 items, 5,000 runs, 300 s a request, nesting 32 deep. Unpaired surrogates are
  refused.

## Checked
- `python -I -m unittest discover -s tests` (standard library only): 225 tests against fake llama-servers and fake cloud
  providers on this PC's loopback addresses (one of them, DPAPI itself, runs on Windows only; two more only when given
  1.4's tool, one of those with old jobpacks of your own too, BUILD.md says how), covering every item of
  the 1.2 review, the address rules, Find servers, 1.2's and 1.3.1's settings carried over, chat (streaming, Stop,
  attachments and their refusals, the game-safety holds, nothing on disk), the server `"*"` and Check servers, this
  PC's PandorumLLM servers (Auto, Always and Never), the cards' titles, the update (a good zip installed and started on
  the same address, a version that does not come up put back, each kind of bad zip refused), and 1.4's cloud
  providers: their address rules (and a name that leads home, never reached), the key store (never in plain text, bound
  to its provider and host; the DPAPI code's ctypes calls checked against stand-ins with DPAPI's own signatures), the
  providers' lists and prices (never guessed), runs and chat with their usage and reported costs, redirects refused,
  429 and 5xx answers retried, each provider's concurrency, Stop, the guard and its caps, Pause while I play, 1.3.1's
  job folders, and a whole job, chat and export whose provider echoes the key in its replies and errors: the key
  reaches no file and no answer. And 1.5's text and decision models, against stand-in text and decision
  llama-servers: each signal of a server's kind and the switch over them (kept for its address and model), a mixed
  jobpack by its names and by `"*"`, a restart making the same runs, a named server of the other kind flagged and its
  tasks skipped, tasks waiting for a kind and going when one comes up, the card's lines and pickers through the page's
  own API (a changed pick honoured, set once started), a kind found after the drop routing a job not started, the
  decision model's error marking its server (12 done; the one request sent to it skipped, the rest left out), System One items
  checked against the reference and 25 malformed ones refused with their reasons, answers type-checked, Check servers'
  Decision column, a cloud decision model through OpenRouter's System One route with its key, guard and cost, and old
  chat jobpacks loading with 1.4's counts and running whole with a decision server beside them. And 1.5.1's: Retry
  sending failed and skipped runs again and their new results replacing the old (one result a run in `results.jsonl`
  and the zip, a done run never sent again), a Retry routed elsewhere by a pick changed after the finish, a run whose
  only server is unticked waiting until one is ticked while it runs, Stop during a Retry and Remove after it, Retry
  after a restart from the job's own folder (and refused, saying why, when its file is gone), a job folder as 1.4 writes
  them retried (and one made by 1.4 itself, when given its tool), Run again's new job with the old job's picks and both
  back after a restart, the picker while a job runs (each task sent once) and locked in its last moments, a kind found
  after Start leaving the `"*"` tasks of a server, a picked server of the other kind keeping its runs and its ⚠, a
  server looked at before a drop is routed, and Running now's log (bounded, nothing local in it, nothing written).
  And 1.6's folders and archives (`tests/test_archives.py`): zips packed each way, with folders inside, Windows
  separators, hidden and system names and other files skipped, an encrypted member and a method not read refused by
  name, an archive inside named and not opened, a release zip and a results zip refused; tars plain and compressed,
  one job file compressed alone, and anything else refused naming what is taken; 7z archives made by 7-Zip itself
  (`tests/fixtures/make.sh`), each coder, solid or not, the list of files packed or not, and PPMd and BCJ refused by
  name; and 7z archives of our own making, from the format: 7zAES over the files and over the list of files, refused
  by name, and one whose counts and sizes are never trusted; the caps (a member over the file cap by its stated size
  and as it unpacks, a deflate bomb, a tar bomb, too many files, 200 job files a drop, a huge LZMA dictionary asked
  for and not allocated); some 32,000 damaged copies (bytes flipped, cut short), each refused or read right, quickly,
  and never another error; and the endpoint (an archive queuing its jobs as dropped files, one refused
  whole saying why, one over 128 MB answered 413 before its body is read).
  And 1.7's titles and models, with 1.8's tags (`tests/test_servers.py`): the model first, a split model file, a file
  of another extension, an alias left from the model before shown only under the title, a server not looked at and
  one down; the tags of ten model files (sizes, active sizes, versions with dots, fine-tunes, quantisations and
  formats); a jobpack naming a server by its tag, its title in other case and PandorumLLM's id, and a typed name and
  a model not loaded waiting; two servers of one model, a jobpack's run going to the first; a card and its tag
  following a model loaded without a restart, a queued run left waiting and taken again by another quantisation of
  its model; and a model loaded while a job runs, with the port never down: the runs named for the model before wait
  and go on when it comes back, every one answered by that model, a `"*"` run is sent under the new model's name, and
  the card follows at once. Settings keep each server's address and let a typed name go, saying so in the start log.
- The page driven end to end in Chromium (Playwright) against fake servers, with no error in the page: 19 checks of
  a chat message with an image and a text file, a reply stopped half way, Export, Find servers and a server added,
  Check servers, a jobpack run and its zip, and an update zip checked in the Update pop-up; 17 on a gaming PC's scene
  (its PandorumLLM servers folded into one line, the titles, the header, Chat, Terminal, Check servers, a jobpack
  naming a folded server refused, and Auto, Always and Never); and 23 on the cloud providers, against a fake provider:
  the quick picks, a home network's address refused, a provider added with its key (the field emptied, and the key
  nowhere in the page or what it reads), its list searched and two models put on the page, their cards, a chat with a
  cloud model and the cost it reported, a picture pasted (Ctrl+V) and sent, a paste refused for a model that reads no
  images and one over 8 MB, and Check servers with a cloud card ticked, through the guard (Cancel sends nothing); and
  21 on 1.5's text and decision models: the cards' chips and switches, Chat leaving the decision model out, the mixed
  sample dropped and its card's two lines before Start, the pickers (one kept open as the card repaints, a text server
  picked for decision tasks and its warning, Back to the file's own servers), a switch to Decision and Auto again, a
  run of both kinds with its answers in the Items table, and Check servers' Decision column; and 43 on 1.5.1's: a
  job's Tasks (its summary line, its grid, unfolded before Start and folded once finished, your own fold remembered,
  Fold all and Unfold all), Retry failed and skipped after the chat picker changed (three runs moved to another
  server, two leaving the job, the card saying when and what), Run again's new job with the old one's pick, Running
  now (its box keeping one height while runs start and end, so nothing below it moves; its lines; it scrolls, stops
  following while scrolled up and Jump to newest follows again), a running job's picker, a server switched to Decision
  leaving a running job's `"*"` tasks at once with no ⚠, and a decision server coming up after the page, looked at
  before any run, left out of a `"*"` chat file dropped then.
- 1.13's queue in Chromium (`tools/e2e/queue.e2e.js`, against stand-in servers): 21 checks that a server done with its
  part starts on the next job while the others still work on the one before, and of the cards, their lines and buttons,
  a paused job, Start now, Leave the queue and the border colours.
- 1.12.1's page in Chromium (`tools/e2e/still.e2e.js`, against stand-in servers): 12 checks that the page and what is
  read in Running now stay in place while a job runs and the log is full, the log in sight, half in sight and out of it.
- 1.6's drop zone in Chromium (`tools/e2e/drop.e2e.js`, against stand-in servers), with no error in the page: 19
  checks of a folder chosen with Choose folder (subfolders, a zip inside it, a broken file refused with its reason,
  hidden and system files skipped, a hidden folder not looked in), a zip and a 7z dropped (a drop event carrying
  files), a RAR refused naming what is taken, one job file dropped alone with 1.5.1's notice, two dropped at once seen
  before, a job from the folder run to its end, and `samples/jobrunner-jobs.png` made again.
- `samples/` holds screenshots from the first run (but the Jobs tab, `jobrunner-jobs.png`, from 1.6's drop run),
  Settings' Cloud providers from the cloud run (`jobrunner-cloud.png`), a mixed jobpack's card from the kinds run
  (`jobrunner-kinds.png`), a retried job's card with its Tasks and Running now from the redo run
  (`jobrunner-tasks.png`, `jobrunner-running.png`), and `sample-two-items-results.zip` from the two-item sample
  against fake servers: its replies are placeholders that show the format, not model output.
- `LLMJobrunner.exe` is cross-compiled with MinGW-w64 and checked (a GUI x86-64 PE, version 1.13.0.0, asInvoker), but
  it has not been started on Windows here.
- DPAPI has not run here, off Windows. Its calls are checked against stand-ins, and before it keeps a key it must give
  a random probe back from a blob that does not hold it; otherwise no key is kept. `tests/test_keys.py` tests DPAPI
  itself on Windows.
- The release zip passes 1.12.1's own update check, which installs it from its Update pop-up and comes up as 1.13.
- PandorumLLM's server list is read here from a stand-in written to PandorumLLM's answer (format pandorum-fleet/1,
  every value invented): patch60 was not built when 1.9 was, so 1.9 has not read a real one.
- Not yet run against the real servers or the real providers (NanoGPT, OpenRouter), nor against PandorumLLM's port
  forwarding on a real network. In particular, llama-server's own System One route is not in the reference 1.5 was
  written from (OpenRouter's and TypeSafe's pages): what its `/props` shows of a decision model, its answer to an empty
  `POST /v1/systemone`, the `model` it wants there and the shape of its answer are taken from that reference and the
  decision model's own error, and are to be seen on a real fleet. The switch puts a wrong kind right. Retry and the
  Tasks section have run on stand-ins only: a job folder as 1.4 wrote it was built for the tests and made by 1.4's own
  code against stand-ins, not taken from your PC.
