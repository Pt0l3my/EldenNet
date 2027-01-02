#pragma once
// The fake game's own parts, shared between its files: the options, the status lines, the task hub, the world, the
// faults on request, the self-test and --describe (README.md).
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "fakegame.hpp"

namespace fakegame {

// --- Options (the command line; README.md lists each) -------------------------------------------------------------------
enum class MoveMode : std::uint8_t { Poison, Free, Keep };
enum class RegisterMode : std::uint8_t { Normal, Fault, Ignore };
enum class Crash : std::uint8_t {
  None, AvRead, AvWrite, AvExec, DivZero, Illegal, StackOverflow, Breakpoint, FastFail, Terminate
};
enum class Handled : std::uint8_t { Seh, Cxx };
enum class LoadMoment : std::uint8_t { Boot, Window, Ready, Title, World };

struct DllLoad {
  LoadMoment moment = LoadMoment::Boot;
  std::wstring path;
  bool done = false;
};

struct Options {
  std::uint64_t frames = 600;  // then a clean exit; 0 with `forever`
  bool forever = false;
  std::uint32_t fps = 60;      // 0: as fast as it goes
  bool window = true;
  bool needs_appid_file = false;  // ends at once, unless steam_appid.txt lies beside it: Steam's check sends it away
  std::uint32_t steam_after_ms = 0;  // ... and the game's own start comes so much later, as when Steam starts it
  std::uint32_t as_steam_ms = 0;     // this copy waits so long, then starts one named start_protected_game.exe
  std::uint32_t stay_ms = 0;         // this copy does nothing but stay so long
  std::uint32_t boot_delay_ms = 0;     // before the window
  std::uint32_t statics_delay_ms = 0;  // between the window and the statics
  bool field_mirror = false;           // a second word of the data holds the FieldPlot's address (a copy of one address)
  bool slot_by_state = false;          // the run warden's save slot reads -1 outside the world (as the game's does, by
                                       // our notes) and 2 in it; without this it reads 2 always
  bool slot_copy = false;              // with slot_by_state: the field plot keeps a copy of the slot's number while in
                                       // the world (0 outside it): a second object that reads both numbers
  std::uint32_t play_time_s = 0;      // the save's play time at load (a later session of the save)
  std::uint32_t first_slot = 2;        // with slot_by_state: the slot it reads in the world before it goes back to its
                                       // title (another save was loaded first); after that it reads 2
  std::uint32_t retitle_at_s = 0;      // seconds into the world at which the game goes back to its title, once; 0 never
  std::uint32_t retitle_for_s = 10;    // and how long it stays there before it loads the world again
  // The parts watch's phases, in seconds of the world (they run on through a return to the title): the player moves
  // only from walk_from_s to walk_to_s (always, where both are 0), loses health at hit_at_s and has it back at
  // heal_at_s (never, where 0). --hit-at-frame F: loses it at frame F, for a case whose checks read set frames.
  std::uint32_t walk_from_s = 0, walk_to_s = 0, hit_at_s = 0, heal_at_s = 0;
  std::uint64_t hit_at_frame = 0;
  // The character survey's world (the eighteenth read-only round), by the world's seconds: from screen_from_s to
  // screen_to_s the characters near pass on and off the screen, each every two seconds (the tester looks around;
  // outside it they are on screen by their distance, as always); at kill_at_s the first of them dies (never, where 0).
  // It names the player as who struck it last and who felled it; at live_at_s it lives again, whole, and names no one
  // (never, where 0).
  std::uint32_t screen_from_s = 0, screen_to_s = 0, kill_at_s = 0, live_at_s = 0;
  // The sheet's world (the twentieth read-only round), by the world's seconds: at block_at_s the player crosses into
  // another block (its block id changes); at die_at_s it dies: its health goes to nothing (its dead bit stays clear:
  // that bit is the world's characters' alone), the save ledger counts the death and the sheet's runes are lost, and three seconds on the world loads again,
  // with a new player in it. Never, where 0.
  std::uint32_t block_at_s = 0, die_at_s = 0;
  // The tour's world (the twenty-second read-only round), by the world's seconds, each never where 0: the menu
  // desk's screen state reads 8 (a menu of the game's open) from menu_from_s to menu_to_s; the player's focus and
  // stamina go down and come back from exert_from_s to exert_to_s; it is mounted from mount_from_s to mount_to_s
  // and locked on to the first character near from lock_from_s to lock_to_s; at travel_at_s it is at another
  // place (the field plot's place id is another, the veil keeper's count of loading screens one more), and at
  // travel_back_at_s at the first again (the count one more again).
  // big_tree: so many more records in the flags' tree (groups 4322 on, each naming the holder's second block), so
  // that the walk of the tree takes as long as the game's does and outlasts a round's tasks.
  std::uint32_t big_tree = 0;
  // full_tree: the flags' tree in the game's own size and shape, 11,928 records and more, balanced: some thirteen steps
  // from its root to a record. Each step is a copy of the reader's, and it takes the walk for each group it watches.
  bool full_tree = false;
  // tour_noise (with wide_sheet): the 1,792 fields from 0x400 to 0x2000 after the save ledger's start read another
  // number while the player is at the other place, as much of the game's memory does: so many fits of the place's
  // pattern that are not the place.
  bool tour_noise = false;
  std::uint32_t menu_from_s = 0, menu_to_s = 0, exert_from_s = 0, exert_to_s = 0, mount_from_s = 0, mount_to_s = 0,
                lock_from_s = 0, lock_to_s = 0, travel_at_s = 0, travel_back_at_s = 0;
  // The states twice (the twenty-third round): the same states by lists of the world's seconds, a pair a span
  // (from, to, from, to, ...): the menu open, mounted, locked on, the focus and the stamina spent. `travels`: at
  // each second in turn the player is at the other place, at the first, at the other, ... (a loading screen each
  // time). At level_at_s the hero gains a level: the sheet's level is one more, and the most of its focus ten.
  std::vector<std::uint32_t> menu_spans, mount_spans, lock_spans, exert_spans, travels;
  std::uint32_t level_at_s = 0;
  // The menus (the twenty-fourth round). wide_leads: the fake game keeps three things again where the game was
  // seen to keep them, by their places from each object's start: which menu is open (the menu desk's 0x1C: the
  // number of menu_kinds for the span, or 1; nothing when none is), the count of loading screens (the veil
  // keeper's 0x44), and in the player's object a flag while it is mounted (0x790) and a bit while its health is
  // nothing (bit 4 of 0x53B). level_both: the level gained is two, and the most of the stamina is eight more too.
  bool wide_leads = false, level_both = false;
  std::vector<std::uint32_t> menu_kinds;
  // system_on_file (--system-on-file PATTERN, with --wide-leads): from each frame of the world that finds more files
  // matching the pattern (the system's own wildcards in its last part) than the frame before, the menus' kinds read
  // 0x8010 for three seconds of the world: the main menu with its system page. With the pattern on the launcher's
  // pictures (shots\shot-*.jpg) the page comes up between a picture and the round's next look, which is what the
  // launcher's rule "taken, then deleted" (K279, 5) waits for; the fake game knows nothing of the launcher but its
  // files' names.
  std::wstring system_on_file;
  // The camera (the twenty-fifth round). camera_follow: the eye rig's view holds the camera's own transform as
  // rows (right, up, forward, position; y up), five metres behind the player and looking at it; over cam_turn
  // (from, to) it turns once round to the right and a little more, over cam_look it looks up, then down, then
  // level. summon_span and invader_span (from, to): every other character near is of type 5; the sixth is of
  // type 19 over the first span, and its handle stands in the roster's list of summons then; the seventh is of
  // type 8 over the second.
  bool camera_follow = false;
  std::vector<std::uint32_t> cam_turn, cam_look, summon_span, invader_span;
  // The sets (the twenty-sixth round). Over invader_span the seventh character also stands in the roster's set of
  // players, second after the player, and the set's count is two. talk_spans (from, to, from, to, ...): a talk
  // with an NPC is on: the menu desk's number of open menus (0x1C, with wide_leads) has 0x40 set, and the number
  // at 0x30 of the desk reads the talk's id.
  std::vector<std::uint32_t> talk_spans;
  // The talk (the twenty-seventh round), with wide_leads and talk_spans. talk_lines: the desk's number at 0x90
  // reads who is spoken to (the third near character's entity id in the first talk, the third talk, ...; the
  // fourth's in the others); a line is spoken from a talk's start to two seconds before its end, one in its first
  // half and another in its second: the open kinds have 0x200 set then, and the line's text (words of our own)
  // lies behind a pointer of a pane the desk points to at 0xA0, with a label in the pane itself. talk_mute: in
  // the talk of that number (from 1) the line's bit is set and no text lies there. far_lists: the roster's
  // `allies`, `far_a` and `far_b` (fakegame.hpp).
  bool talk_lines = false, far_lists = false;
  std::uint32_t talk_mute = 0;
  // The voice (the twenty-eighth round), with wide_leads, talk_spans, talk_lines and summon_span. talk_who: which
  // NPC each talk is with, in order (0 the third near character, 1 the fourth). talk_mutes: the talks (from 1) held
  // with the subtitles off. voice: a talk has 0x800 set in the open kinds from its start to its end; a line is
  // spoken up to half a second before the talk's end, with two seconds of nothing between its two lines; in a
  // talk with the subtitles off the line's bit (0x200) is not set and the line's text is not at its place; the
  // byte at 0x94 of the desk reads nothing before the first subtitle, 3 while one is shown and 1 after; bit 2 of
  // the desk's number at 0x98 stands while a line is spoken, subtitles or not, and the words spoken lie behind a
  // second pointer of the pane (0x28) then; the second line of the fourth near character is longer than 128
  // characters; the player's number at 0x7A0 reads the lower half of the handle of who is spoken to. And the roster's `allies` is the list of the summoned as the game was seen to
  // keep it: a character at its start at all times, the sixth and the eighth near characters in the two slots
  // after it over summon_span (both of type 19 then), with `far_a` reading 2 and `far_b` 3 then, and 1 and 1
  // otherwise.
  bool voice = false;
  std::vector<std::uint32_t> talk_who, talk_mutes;
  // The tape (the twenty-ninth round), with voice: an invented account id in the player's object at 0x7A8 (eight
  // bytes whose upper half is the platform's prefix for a person's account) and its lower half alone in the desk at
  // 0xB0; seventeen digits as text behind the pane (0x30), in ASCII and in UTF-16; and behind the desk's word 0xA8,
  // only while a talk goes on, an object of the talk's own (a new one for each talk) that holds the entity id of
  // who is spoken to at 0x08 and counts the talk's lines at 0x10. All of it for the tape's guards and its reader.
  bool tape = false;
  // The narrow tape (the thirtieth round), with tape: a block at an address whose upper half reads as text (two
  // far-eastern units), pointed to twice from the desk: at 0xC0 with zeros before it, and at 0xD0 straight after
  // four bytes that read as two far-eastern units, so that the text rule would take that pointer out with them.
  // The tape is to spare it, since it holds an object on the page it points into (the one behind 0xC0).
  bool tape_page = false;
  // The speaker's tape (the thirty-first round), with talk_spans and talk_who. prompt: the gauge board's word at
  // 0x148 points to the character a talk is offered with, from six seconds before each talk to three after it and
  // over each of prompt_spans (pairs of seconds, the third near character in the first, the fourth in the second,
  // and so on), and reads nothing during the talk itself; and that character's distance in the near list reads -1
  // all that time, the talk included. close_window_at: at that frame the window is destroyed, and the program
  // runs on to its last frame without one, as a game does that closes its window before it ends.
  bool prompt = false;
  std::vector<std::uint32_t> prompt_spans;
  // The lines (the thirty-second round), with talk_spans, talk_who and talk_lines. talk_record: from the first
  // talk's beginning the phrase book's word at 0x40 points to a record of 0x500 bytes: at 0x4C0 the handle of the
  // character that speaks while a talk is held (all ones otherwise), at 0x4C8 the last speaker's once a talk has
  // ended, at 0x4D0 a number that goes up by one with each line spoken, at 0x4E0 a fraction that fades.
  bool talk_record = false;
  // The game's own talk taken over (O267; proposal 0018), with talk_lines and talk_record: the lines as they are given,
  // threes of (from, to, number; whole seconds of the world), in the place of a talk's two; between them nobody speaks,
  // as at a choice. A number stands in the record as long as its line does.
  std::vector<std::uint32_t> talk_script;
  // The same with line_sheet, as the game holds its lines (O279): pairs of (number, ms), the first talk's lines one after
  // another from its beginning, each as long as its voice's sound. Its row is read as it begins: with its own voice it
  // lasts the ms given, with a voice that sounds names the ms there, and with any other, none among them, it is skipped.
  // A number of 0 is a wait of so long, as at a choice or a list. After the last the talk is over, whatever talk_spans
  // says. sounds: pairs of (a voice's number, ms). talk_press_ms: at each of these times of the talk the player passes
  // the line on.
  std::vector<std::uint32_t> talk_run, sounds, talk_press_ms;
  // The talk as events (the thirty-fourth round), with prompt and talk_record. offer: the lobby warden's object
  // holds the offer to talk (at 0x2C the kind of act, 3 while a talk is offered and all ones otherwise; at 0x5C a
  // fraction, one while the offer is on screen and nothing otherwise); the third and the fourth near character
  // each have a part of their own at the parts' 0x50, whose word at 0x28 is the main player's handle while that
  // character speaks and all ones otherwise; and the record's line number reads all ones while no line is spoken.
  bool offer = false;
  // look_emptied (with offer): the word beside it at 0x30, whom the character is asked to look at, is read by the game in
  // every frame and emptied after it (all ones), so that it holds only what is written there again. Without it the
  // game reads it and leaves it alone. Either way a line tells when a character begins and ends to look at the player.
  bool look_emptied = false;
  // turns (the owner's "Try turning people"): the third character near stands still in the middle of the player's own
  // small circle, a metre and a half from the player, who is behind them at first and goes a quarter of a metre and more
  // a second round them between walk_from_s and walk_to_s. Their body has its heading in four places: twice in the
  // motion part and twice in a part of its own. In each frame the game draws the body, and brings all four up to it:
  // 1, by the first place; 2, by a heading of its own, which nobody can change; 3, by the last place alone; 4, as 1, and
  // noughts stand in the part of its own, as in White Mask Varre's (round 67). A line tells how far the body as drawn is
  // turned from where it stood, at each 15 degrees and when it is back.
  std::uint32_t turns = 0;
  // walk_turn (with turns): the player goes round them while they are turned for the Nth time, from an eighth round on and
  // whenever that is, and is back at the first place soon after; and stands otherwise.
  std::uint32_t walk_turn = 0;
  // The trials' list of lines (O268), with talk_record. line_sheet: the rows of the lines' sheet have the number of a
  // voice too (at 0x8), and both numbers for the other body (at 0x0 and 0xC); the game reads the row of each line as it
  // begins and tells whether it had a text and a voice, and tells each time the sheet differs from what it was at the
  // start or is as it was again, and in how many words. save_rests: at each of these seconds the game writes its save
  // to save_file: some plain bytes that change every time, a copy sealed as noise, and zeros. The noise is the same
  // each time; with save_keeps it is the sheet's as it stands then, and with save_drifts it is new in every save.
  // end_on_change: the End key is struck so many frames after the sheet was first changed.
  bool line_sheet = false, save_keeps = false, save_drifts = false;
  // A merchant's goods (O285): the shops' table, rows 100 to 107 one shop's, and the table of the things they are, with
  // their names and words. For sale in the world are the goods of rows 100 to 102 and 106; what keeps the others away is
  // a flag that isn't set, a stock that is sold, a kind that nobody knows and a thing with no name.
  bool shop = false;
  std::uint64_t end_on_change = 0;
  std::vector<std::uint32_t> save_rests;
  std::wstring save_file;
  // The menus by family (the thirty-fifth round), with wide_leads; with prompt and offer besides, no talk is
  // offered while one is open (the offer's kind reads all ones and nothing is on screen). families: triples
  // (family, from, to; seconds of the world): 1 an NPC's own menu, 2 a page of it, 3 a shop, 4 the main menu, 5 the
  // map. The desk tells it in places of its own, all invented. The three the round kept, each as the game's own
  // read there: the number at 0x4C has one in its top byte with no family open and two with any, and its lowest
  // bit set with family 4 or 5 (a part no state of ours looks at); past the desk's first 256 bytes, the number at
  // 0x100 reads all ones with family 1, one with family 2 and nothing otherwise; and the gauge board's number at
  // 0x78 has in its low two bits three with no family open, one with family 4 and nothing with any other, under a
  // higher bit that is always set. The others, which nothing of the layout binds any more: the eight bytes at 0x20
  // read 0x101 at other times and nothing with family 1, 2 or 3 open; the eight at 0x38 read nothing at other
  // times and five in the upper half with the family's bit in the lower; the number at 0x48 is the family's; the
  // number at 0x104 sixteen times the family's. Three blocks stand behind the desk's words: at 0x80 always (its
  // number at 0x58 is the family's; at 0x5C all ones with family 1 and one from family 2 on), at 0x88 only with family
  // 1, 2 or 3 open (at 0x48 seven, at 0x8C all ones with family 1 or 2), at 0x108 always (at 0x60 the family's number,
  // at 0x64 one with family 4 or 5).
  std::vector<std::uint32_t> families;
  // --talk-windows: the windows of a talk, five numbers each: 1 a list or 2 a question, its lines, the number that is
  // chosen as it goes, and from when to when it is up, in seconds of the world. In the block at the desk's 0x80: at 0x10
  // the window's own object, which stays when it has gone and is another for each, at 0x58 one while it is up, at 0x5C
  // all ones until the choice, whose number stands until the next. Behind the window's 0x80 a list's, behind its 0x40 a
  // question's: at 0x18 how many lines, at 0x1C the lit one; what stands in the other kind's place can't be that. Its
  // first word leads to the phrase book's static in the image for a list, and to the lobby warden's for a question. The
  // HUD's state goes with them, as in the game: nothing shown under a list, a pop-up's under a question.
  std::vector<std::uint32_t> talk_windows;
  // --talk-keys: the windows take the keyboard, which the game reads for it once a frame as through DirectInput: Up and
  // Down move the lit line (a list goes round, a question doesn't), E chooses it. The numbers given are the lines', one
  // window's after the other's; the one chosen is the lit line's. A window then goes as soon as one is chosen, or after
  // as long as it was given; the next comes a second and a half after it at the soonest.
  // --talk-says: what the player types to each window, two seconds after it came up, with Return; "-" for nothing.
  // --talk-waits: the first of --talk-spans begins by the player's hand alone, when E is pressed while it is offered, at
  // the soonest six seconds before its time; all that hangs on the talk's clock then comes as much later, or earlier.
  // With --talk-keys, which reads the key.
  std::vector<std::uint32_t> talk_keys;
  // --stall B or B,S (with --talk-keys and --shop): the line whose number is B leads to a page where the goods of the near
  // people's shop are bought, among others that are none of theirs; the one whose number is S (with --own-things) to the
  // one where the player's own are sold. The arrows move its light as in the game: to the right from a row's end to the next
  // row, down from a place with nothing under it to the top of the column. E buys the lit one or sells one piece of it, at
  // once and for its runes, and Q leaves it: the list is up again. --stall-odd N: what the page does wrong (world.cpp's Stall).
  std::vector<std::uint32_t> stall;
  std::uint32_t stall_odd = 0;
  std::vector<std::wstring> talk_says;
  // --talk-turn N,MS: the right mouse button goes down just before the text typed to the Nth window (from 1), moves the
  // mouse a little, and comes up MS milliseconds later: a player who looks round while their answer is on its way.
  std::vector<std::uint32_t> talk_turn;
  bool talk_waits = false;
  std::uint64_t close_window_at = 0;
  bool wide_sheet = false;             // the save ledger and the hero sheet each lie at the start of 68 KiB of memory
                                       // full of small numbers, as an object of the game's lies among others: the
                                       // sheet scan then tells as many numbers as it does in the game
  // --items (with wide_sheet; package 56): the phrase book has the items' tables too (14 and 15 the goods', 16 the
  // weapons', 17 the armour's, 18 the talismans'), the sheet's right hand holds a weapon at its third level, and from
  // 0xB14 on the sheet lists eight goods (24 bytes each: the number under its kind's four bits, how many); from the
  // world's tenth second on there is one more of the first.
  bool items = false;
  // --bag T1,T2 (with items): the sheet holds at 0x418 a pointer to a list of 2,688 entries of the same form from its
  // fifth byte on (their number at 0x414), 853 of them in use (0x420), every third one goods (the first two have names),
  // as both of the game's tapes have it (rounds 44 and 45); at the world's second T1 there is one fewer of its first
  // goods (eleven of them), at T2 of its second (six).
  std::vector<std::uint32_t> bag;
  // --sack S (with wide_sheet and shop): the sheet holds the same list, of 300 places: eight of the shop's goods with gaps
  // between them, one of which has no name, and the weapon of its right hand. At the world's second S the first of the
  // goods is gone: sold, or used up.
  std::uint32_t sack_s = 0;
  // --hands S,V[,...] (with wide_sheet): at the world's second S the sheet's word at 0x324 becomes V, and `hold`
  // with it: how the weapons are held.
  std::vector<std::uint32_t> hands;
  std::uint32_t clock_rate = 60;       // game seconds a second of real time in the world (a game minute a second)
  bool day_book = false;               // the first decoy static holds a plain block that keeps the clock's packed word
                                       // twice (0x10 and 0x18 bytes in): a clock behind a static no lead names
  bool pass_time = false;              // the clock jumps twice in the world: five hours 22 s in, three hours 34 s in
  bool flag_set = false;               // a flag of the store's second block is set 30 s into the world
  // The foes watch (the thirty-sixth round). bar_span: triples (from, to, character): the gauge board's first bar
  // names that character near (0 the first) from the world's second `from` to its second `to`, and no one outside
  // every span (without the option the bar names the last character at all times, as before). foe_flag: a flag's
  // number, the world's second at which it is set and, where given, the one at which it is cleared again; the
  // store then has a group for it (its number none of its own three; above 4321 not with --big-tree), which reads clear
  // until then.
  // wide_hud: the gauge board lies at the start of a block of 64 KiB, and that many words of the block, from
  // 0x1000 on, point each to a block of 1 KiB of its own; the sixth of those names the first bar's character too,
  // 0x48 in (a second place, one word behind the board).
  std::vector<std::uint32_t> bar_span;
  // view_turns (package 70): pairs (tenth of a second of the world, degrees, rising): the view's heading goes from the one
  // to the next in a line and stands still after the last. The gauge board lies at the start of a block of 64 KiB, which
  // holds the heading and a switch where the layout's leads say (the switch is off while the board's state is not 3), and
  // three pointers behind it lies a strip whose place goes with the heading (CompassStrip's words).
  std::vector<std::uint32_t> view_turns;
  // compass_switch (with view_turns; package 75): how the game goes about that switch: 0 and 1, it sets it in every frame;
  // 2, only when what it should be changes (its own menus). With 1 and 2 a byte before it (0x1068) is 1 while a menu of
  // the game's is up, the strip's clip holds a place of its own in the picture, and a line tells when the compass, drawn
  // by what the switch held as the frame began, comes and goes.
  std::uint32_t compass_switch = 0;
  // compass_menu (with compass_switch): half a second after the compass was put away for the Nth time a menu of the
  // game's own opens, for a second.
  std::uint32_t compass_menu = 0;
  // hud_off (with view_turns; package 77): pairs (from, to, tenths of a second of the world): the HUD is set to Off in the
  // game's own menu, so its switch is off and what draws the compass is put away with it: one bit of a byte (0x30) and a
  // share (0x34) in the strip, both of which a menu of the game's own puts away too; and that menu (map_up) is the
  // map, by the menu desk's number of what is open.
  std::vector<std::uint32_t> hud_off;
  // quick_turns (package 77): pairs (from, to, tenths of a second of the world): the player stands where they are for
  // the whole run, and in those spans turns on their feet, a little in every frame (kQuickTurn), the second of the two
  // headings a frame behind; between them the body rests. The part that moves a body then stands in the holder where the
  // game has it too, the thirteenth word from 0.
  std::vector<std::uint32_t> quick_turns;
  // list_marker (package 73): pairs (tenth of a second of the world, line, rising in time): from then on a person's list is
  // open and its marker stands on that line, 1 to 5; 0: no list; 100: the shop, before which the list is there and not
  // seen; 201 and 202: a question of two answers, its marker on the first or the second (package 76). The menu desk lies at
  // the start of a block of 16 KiB, and a window that is made anew each time it opens hangs behind it (world.cpp's
  // show_list); the windows' keeper beside it tells whether one is up, which was the last, and what was chosen there: the
  // marked one, as the window goes. Between a list and a question there is a 0.
  // And package 79: 301 and on a shop's page for buying, 401 and on the one for selling, with the cell 0 and on lit: a
  // window of its own kind (world.cpp's show_page). A page opens from nothing and closes to nothing: a 0 stands between.
  // 501 and on: a page for buying as well, of the four goods that the near people's own shop has for sale (of its sheet's
  // rows 100 to 107); 511 and on, the same with a fifth that is sold out.
  std::vector<std::uint32_t> list_marker;
  // amount_box (with list_marker): pairs (tenth of a second of the world, number): the box over the page that asks how many
  // pieces is up with that number from then on; 0: it is gone.
  std::vector<std::uint32_t> amount_box;
  // own_things F,T,S (with wide_sheet): the sheet holds what the player carries as the game's does: 22 handles of what is
  // worn at 0x340, the same things' numbers at 0x398, and at 0x418 the way to 2,688 places of 24 bytes (a handle, a number, how
  // many), their number at 0x414 and how many are in use at 0x420. The head piece is off from the world's tenth of a second F
  // to T; at S one of the thing on the selling page's first cell is sold, for 25 runes.
  std::vector<std::uint32_t> own_things;
  // own_menu: pairs (from, to): the game's own menu is up from frame `from` to frame `to`: the gauge board's state 1.
  std::vector<std::uint32_t> own_menu;
  // map_up (with hud_off): pairs (from, to, tenths of a second of the world): that menu, the map, by the clock. A job's
  // rows go by the clock too, and a frame's number comes sooner or later than they with how busy the computer is.
  std::vector<std::uint32_t> map_up;
  // strip_spans: triples (from, to, slot): the sheet's gear reads all ones in that slot (0 to 5) from the world's
  // second `from` to its second `to`, and what it held before outside.
  std::vector<std::uint32_t> strip_spans;
  // slot_spans: triples (from, to, hand): the hand (0 left, 1 right) uses its second slot from the world's second `from`
  // to its second `to`, and its first outside.
  std::vector<std::uint32_t> slot_spans;
  // struck_at: pairs (second, npc): the nth character near strikes the player: 50 of its health, and --talk-record's
  // record, which then stands from the start, names who it was until another strikes (the struck of round 39).
  // A strike makes the player reel for eight tenths of a second (ReactPart's number).
  std::vector<std::uint32_t> struck_at;
  // near_blows: triples (second, by, on): the by-th character near (0: the player) strikes the on-th, from 1: a tenth of
  // its health, and its last hit is the striker's (package 57). The health never falls to nothing by it.
  std::vector<std::uint32_t> near_blows;
  // near_life: fours (second, who, animation, noticed): from then on the who-th character near (from 1) is in the
  // animation of that number and has noticed the player so far (1: not at all).
  std::vector<std::uint32_t> near_life;
  // near_off: triples (second, who, on): from then on the game has the who-th character near (from 1) switched off (0)
  // or on again (1): it stays loaded and on the list. Everybody is switched on at first.
  std::vector<std::uint32_t> near_off;
  // near_list: threes (from, to, how), frames: from the one to before the other the list of who is near stands as a
  // reader beside the game may catch it between two of its states: 1, the farthest first, 90 m off; 2, nobody on it; 3, everybody on it, and
  // nobody with a distance yet.
  std::vector<std::uint32_t> near_list;
  // near_rig: two seconds of the world (package 64): everybody stands still and has a rig behind the actor's spare word,
  // its joints in the body's own axes and a mark over its head in the world. Between the two seconds the player sits;
  // the first character near sits all the time. The third is of a kind that can speak.
  std::vector<std::uint32_t> near_rig;
  // near_rows (package 76): the npc rows of the first characters near, in turn, in place of the stand-in's own.
  std::vector<std::uint32_t> near_rows;
  // joints: two seconds of the world: everybody is of the common human body (model 0) and has a table of joints, each
  // with its turn and its place in the world, the neck 0.105 m from the head. Between the two seconds the first
  // character near sits, with the head 0.65 m over its feet instead of 1.48. With a third number, 1, whoever is near is
  // of another body (kFrameModel): its joints stand in the second table, in the body's own axes, the head a quarter of
  // a metre before the feet, and the body turns once round in some 6.3 seconds.
  std::vector<std::uint32_t> joints;
  // summons_apart (with voice and summon_span): the near list leaves out whoever is summoned, as the game's own does
  // (rounds 30 to 32).
  bool summons_apart = false;
  // near_apart: the near list never has this one of the characters (from 1; 0: nobody), as the game's own never had the
  // great foe of the open field (round 53). With sets, so that the character is found by its handle.
  std::uint32_t near_apart = 0;
  // near_left (type, team, back): that one is an invader's double: of this type and team throughout, and in the near list
  // from the world's second `back` on, as the one seen was only once it had been sent home (round 71).
  std::vector<std::uint32_t> near_left;
  // near_visit (from, falls, back; seconds of the world): that one is an invader, as the three of round 72 were.
  // Before, the body is loaded, of type 5 and switched off; from `from` on it is of type 21 and switched on; at `falls`
  // it dies; at `back` it is of type 9, and a fifth of a second later in the near list, which never had it until then.
  std::vector<std::uint32_t> near_visit;
  // sets: the roster keeps its characters in sets, as the game's own does (round 49), and a handle says where its body
  // stands: 1, all in the slots of one place's set; 2, all in the open field, by the pairs. The seventh character near
  // stands on the set of the summoned instead. The near list leaves that one out, and the first character near once it
  // has died (with bar_span: a great foe that has fallen). Not together with the moves of the world.
  std::uint32_t sets = 0;
  // throw_spans: pairs (from, to): the player holds the first character near, from the world's second `from` to its
  // second `to`: its state 1 for the first half second, 5 for the last, and 3 between; the other's is 4 throughout.
  std::vector<std::uint32_t> throw_spans;
  std::vector<std::uint32_t> foe_flag;
  std::uint32_t wide_hud = 0;
  // paint_window: the game's window draws four bands of colour of its own, so that a picture of the window is of
  // more than one colour (the launcher's pictures in the foes watch).
  bool paint_window = false;
  // window_under: spans of the world's seconds (from, to, ...) in which the game's window lies at the top right of
  // the screen, where the launcher's panel stands over it; at every other time in the world it lies at the bottom
  // left, clear of the panel, and before the world (the title) it lies where the first span says the world's
  // first moment does. For the pictures' rule that a covered window gets none (K268).
  std::vector<std::uint32_t> window_under;
  // window_width: how wide --window-under makes the game's window, frame and all (its height is 320). Wider than
  // sixteen to nine, the launcher's picture is of the middle alone (K279: the game's drawn image).
  std::uint32_t window_width = 520;
  std::uint64_t title_frames = 30;
  std::uint64_t load_frames = 10;
  bool stay_title = false;
  // late_statics: the statics as the real game has them (Lodestar's nineteen runs, 2026-12-24): for the title's first
  // N frames all but the task hub are empty; after them the roster, the gauges, the run warden and the clock stay
  // empty until a world loads, and are empty again at the second title. 0: every static from the start.
  std::uint64_t late_statics = 0;
  std::uint64_t reload_every = 0;  // world frames between loading screens; 0 never
  std::uint32_t actors = 6;        // besides the main player; at most kMaxNear - 1
  bool online = false;
  std::uint64_t online_at = 0;     // frame at which the session turns online; 0 never
  std::uint64_t hitch_every = 0;
  std::uint32_t hitch_ms = 50;
  std::uint64_t stall_at = 0;      // 0 never
  std::uint32_t stall_ms = 0;      // 0 forever
  std::uint64_t move_every = 0;    // world frames between moves of every singleton and the player; 0 never
  MoveMode move_mode = MoveMode::Poison;
  std::uint32_t shift_groups = 0;
  RegisterMode register_mode = RegisterMode::Normal;
  Crash crash = Crash::None;
  std::uint64_t crash_at = 1;
  bool crash_on_worker = false;
  std::uint64_t handled_every = 0;
  Handled handled_kind = Handled::Seh;
  bool game_filter = false;          // install the program's own unhandled-exception filter at boot
  std::uint64_t game_filter_at = 0;  // install it again (replacing any other) at this frame; 0 never
  bool game_filter_continue = false; // the filter answers "continue search" instead of "execute handler"
  std::vector<DllLoad> loads;
  bool selftest_task = false;
  bool selftest_swapped = false;
  std::uint32_t selftest_object_size = static_cast<std::uint32_t>(FG::kTaskFieldsSize);
  std::int32_t selftest_group = -1;  // -1: the stand-in group
  std::uint64_t press_pause_at = 0;  // the player presses Pause (the launcher's Mark, O90) at this frame; 0 never
  // Part 12: GraceUI in the fake game (present.cpp). --d3d12 presents every frame on a Direct3D 12 swap chain, so that
  // GraceUI's overlay binds it and draws; --press-f11-at presses F11 at each frame listed, the window in front and
  // holding the focus (GraceUI's hotkey, D155); --grace-report reads graceui.dll's test exports at each frame listed
  // and, with --d3d12, counts the pixels of each --grace-probe's colour in its rectangle on the frame just presented
  // (at most three probes, reported as probe, probe2 and probe3).
  // --grace-take-pause stands in for another mod: at boot, before the window, the fake game finds the GraceUI already
  // loaded (the launcher's --also) through graceui-sys, connects and registers Pause as a hotkey of its own, so that
  // EldenNet's Mark, asked for later, registers unbound (GraceUI D164).
  // --press-keys F:KEY,F:KEY... presses one of GraceUI's menu keys at each frame listed, as --press-f11-at does F11
  // (f5, next, prior, up, down, left, right, return, escape): the player in GraceUI's menu (D167, D171).
  // --grace-lan, with GraceUI loaded first (the launcher's --also): at boot, before any mod asks for GraceUI's server,
  // the test build's network listener is put on 127.0.0.2 alone (GraceUI_Test_SetNetworkAddresses, G9), never a real
  // address of the machine; each --grace-report then names the pairing sheet's code while one shows (`pairing=`).
  bool d3d12 = false;
  bool grace_take_pause = false;
  bool grace_lan = false;
  std::vector<std::uint64_t> press_f11_at;
  std::vector<std::uint64_t> system_pause_at;  // Pause as the system gets it, not into the window
  struct KeyPress {
    std::uint64_t frame = 0;
    unsigned vk = 0;
    unsigned scan = 0;
    std::uint8_t hold = 0;  // 0: pressed and released; 1: pressed alone (ctrl_down); 2: released alone (ctrl_up)
  };
  std::vector<KeyPress> press_keys;
  // The first conversation (S11.3, part C): --calm makes the world one a conversation may start in (no boss bar, no
  // strike on the first character, no native talk's pop-up); --type-at F:TEXT,F:TEXT types each text at its frame
  // into the window, a character at a time as Unicode key presses (an IME's or Steam's text arrives so), the window in
  // front and holding the focus.
  bool calm = false;
  struct Typed {
    std::uint64_t frame = 0;
    std::wstring text;
  };
  std::vector<Typed> type_at;
  std::vector<std::uint64_t> grace_report_at;
  // v0.1's coexistence check (S10.3.d) and the chat box against GraceUI's test build (S11.4.c):
  // --grace-copy-at F,F... stands in for another mod that carries a private copy of GraceUI (one the launcher's --also
  // loaded from a folder other than the game's GraceUI): at each frame listed (0: at boot, before the window) it asks
  // that copy for ABI 1's table, as such a mod would, and connects once, to the table that answered, else to the
  // GraceUI graceui-sys finds; one `grace_copy` line each. Each --grace-report then adds a `grace_copies` line of every
  // copy loaded, wherever there is more than one, with where each copy's hooks lead (GraceUI_Test_GetHookLead, D240).
  // --pad-chord-at F,F... presses the chat box's pad chord (D-pad Up, then View: GraceUI D204) from each frame listed,
  // one read of pad 0 a frame through the test build's XInput filter (GraceUI_Test_PadRead; Wine has no pad): Up alone
  // for 250 ms, then both for 650 ms, then neither; one `pad_chord` line of what the game read.
  // --lock-on-at F[,G]: in the world the player locks on to the foe (--foe-actor), or to the first NPC, from frame F
  // (until frame G): what EldenNet's world-state provider claims as danger in v0.1 (en-overlay's world.hpp), while its
  // conversation's own rules do not.
  std::vector<std::uint64_t> grace_copy_at;
  std::vector<std::uint64_t> pad_chord_at;
  std::uint32_t steam_keyboard = 0;  // --steam-keyboard: 0 none, 1 "shows", 2 "declines"
  std::vector<std::uint64_t> lock_on_at;
  // Own-initiative lines (v0.4 slice 3; the barks' cases): --foe-actor I puts the I-th character near (from 1) on a
  // hostile team, 6 (a number of ours that EldenNet's core counts hostile, as its teams.toml would); --hit-foe-at F has
  // the player strike it at frame F (its health a tenth of its most lower, its last hit the player's), with one
  // `foe_hit` line, and --fell-foe-at F kills it at frame F by the player's hand, with one `foe_felled` line;
  // --no-camera leaves the camera's view unset, so that the camera group reads nothing. --foe-ahead M
  // (the call-out's case) keeps it M metres ahead of the player along the camera's view, instead of on its ring.
  std::uint32_t foe_actor = 0;
  std::uint32_t foe_ahead = 0;
  // --comes-near M,F,V: the first character near stands M metres off, straight ahead of the camera, until frame F, and
  // then comes at V metres a second as far as 2 m: somebody the player runs up to, as far as the distance goes.
  std::vector<std::uint32_t> comes_near;
  std::uint64_t hit_foe_at = 0;
  std::uint64_t fell_foe_at = 0;
  bool no_camera = false;
  // --one-block: every character near in the player's own block (0x0A1B0000, outside the open world's areas), so that
  // all of them are in one place for Augur's hearing and witness tests (the chat box's crowd case); otherwise each
  // stands in a block of its own (its index in the block id's low byte) and none shares the player's.
  bool one_block = false;
  // --near-ring: the characters near circle the player at 2, 4, 6 m and on, 2 m apart (otherwise at 4, 7, 10 m and on,
  // 3 m apart), so that five of the six (the fourth is dead) stand within the speech's 16 m, none on its edge: the
  // chat box's foot case, with "+N more".
  bool near_ring = false;
  // --ring-stops S: from the world's second S on they stand still on their circles, about a player who walks on: what
  // stands beside one of them keeps its place on the display.
  std::uint32_t ring_stops_s = 0;
  // --ring-from M: the characters near circle the player at M, M + 3, M + 6 m and on: from 9, three of them hear the
  // player and none is within the talk key's 8 m (the chat box opened with nobody in it).
  std::uint32_t ring_from = 4;
  // --block-at-frame F: at frame F the player crosses into another block, as --block-at-s does by the world's seconds;
  // by frames, for a case whose other steps are by frames (the world's seconds follow the wall clock).
  std::uint64_t block_at_frame = 0;
  struct Probe {
    std::uint32_t rect[4] = {0, 0, 0, 0};  // x0, y0, x1, y1 in the back buffer's pixels
    std::uint32_t colour[3] = {0, 0, 0};
    std::uint32_t tolerance = 3;  // each channel within this of the colour (an eighth value: text's ink, say)
  };
  static constexpr std::size_t kProbes = 3;
  std::vector<Probe> grace_probes;
  // Preview shots (tools/preview/shoot.py), with --d3d12 alone: --backdrop draws a backdrop of our own in place of the
  // flat clear (a dark vertical gradient with one soft warm light, computed here, no image file); --swap-size WxH and
  // --swap-format 28|24 make the swap chain at that size and DXGI format (24 is R10G10B10A2_UNORM; unless asked, 960 by
  // 540 and 28, R8G8B8A8_UNORM); --shot-at F,F... with --shot-dir DIR writes the frame as presented at each frame
  // listed to DIR\frame-F.bmp (24 bits a pixel, a 10-bit format's channels taken to 8); one `shot` line each, no path.
  bool backdrop = false;
  std::uint32_t swap_width = 960;  // wide enough for EldenNet's F11 view at the top left (680 by 500 at 24, 24)
  std::uint32_t swap_height = 540;
  std::uint32_t swap_format = 28;  // DXGI_FORMAT_R8G8B8A8_UNORM; 24, DXGI_FORMAT_R10G10B10A2_UNORM, on request
  std::vector<std::uint64_t> shot_at;
  // --behind F,F: from the first frame until the second another window of ours lies in front with the keyboard, as when
  // the player goes to another program (Alt+Tab).
  std::vector<std::uint64_t> behind;
  std::wstring shot_dir;
  // --cursor-once: the cursor put in the window at the first key press alone (as GraceUI's harness puts it), so that
  // the later presses move no mouse; otherwise it is put there before every press.
  bool cursor_once = false;
  // The chat box's pointer and pad (EldenNet's proposal 0012, its fake-game cases), with --d3d12 and GraceUI's test
  // build: --pointer F:STEP,F:STEP... at each frame: `to:X:Y` steers GraceUI's pointer to (X, Y) in the back buffer's
  // pixels; `hit:KIND:I[:FX:FY[:DX:DY]]` to a point of what EldenNet's probe build last wrote to --hits-file for that
  // kind and index (its `box` and `sheet` lines too, index 0): FX and FY its fractions (0.5 by default, the middle), DX
  // and DY pixels more; `down` and `up` the left button; `wheel:N` N notches away from the player (negative towards). A
  // move is relative motion of at most 6 counts a step (Wine doubles an injected move above its first threshold, as
  // Windows' legacy acceleration does), its counts the pixels' at the window's ratio to the swap chain, checked two
  // frames later with GraceUI_Test_GetInput and corrected, three times at most; one `pointer` line each, with the
  // rectangle aimed at for a `hit` (`rect`). Cases with keys besides take --cursor-once, so that no press moves the
  // pointer. --pad-at
  // F:BUTTON,... presses one pad button (a, b, x, y, up, down, left, right, lb, rb) for six frames through the test
  // build's XInput filter (GraceUI_Test_PadRead), then lets it go; one `pad` line each. Not during a --pad-chord-at's
  // chord (900 ms).
  struct PointerStep {
    enum class Kind : std::uint8_t { To, Hit, Down, Up, Wheel };
    std::uint64_t frame = 0;
    Kind kind = Kind::To;
    float x = 0, y = 0;    // To: the point; Hit: the pixels more
    float fx = 0.5f, fy = 0.5f;  // Hit: the point's fractions of the rectangle
    std::string hit;       // Hit: the kind's name (tests' own words: letters and _)
    std::uint32_t index = 0;
    int notches = 0;
  };
  std::vector<PointerStep> pointer;
  std::wstring hits_file;
  struct PadPress {
    std::uint64_t frame = 0;
    std::uint32_t button = 0;
  };
  std::vector<PadPress> pad_at;
  // A play of any length (the soak's cases): --repeat-every P plays the script by frames again every P frames (the keys,
  // the texts typed, F11, --lock-on-at, --hit-foe-at, --fell-foe-at and --reload-at, all at frames below P: script_frame),
  // --reload-at F,F... is a loading screen at each frame listed, and --usage-every N is one `usage` line every N frames
  // of what the process holds and what its frames cost (usage.cpp).
  std::uint64_t repeat_every = 0;
  std::vector<std::uint64_t> reload_at;
  std::uint64_t usage_every = 0;
  std::wstring blocks;  // --blocks NAME.dll,...: whose blocks in the heap are counted by who asked for them (blocks.cpp)
  std::wstring status_file;
  std::uint32_t exit_code = 0;
  bool describe = false;
  bool verbose = false;
};

// --- GraceUI in the fake game (present.cpp) ------------------------------------------------------------------------------
// The Direct3D 12 device, queue and flip-model swap chain on the window, d3d12.dll and dxgi.dll loaded by name only
// with --d3d12; false (with a status line) if they cannot be made.
bool present_start(HWND window);
// One frame: the back buffer cleared to the fake game's colour (or, with --backdrop, the backdrop copied in), then
// presented.
void present_frame();
// --shot-at: the frame just presented, read back once GraceUI has drawn on it, written to --shot-dir as a BMP.
void shot(std::uint64_t frame);
// The frame of the script this frame plays: the frame itself, or with --repeat-every its place in the round.
std::uint64_t script_frame(std::uint64_t frame) noexcept;

// Now, on the clock EldenNet's log uses (QPC in milliseconds, en-proto's watch::mono_ms).
std::uint64_t qpc_ms() noexcept;
// --usage-every: called every frame with the last one's time (`by_hand`: that of a press or a text of the script, which
// waits in it, so the line leaves it out); one `usage` line at each frame asked for.
void usage_frame(std::uint64_t frame, double frame_ms, bool by_hand);
// --blocks: called every frame, until each module is found; and at each `usage` line, whose table it writes.
void blocks_frame();
void blocks_round(std::uint64_t frame);
// F11 pressed and released into the window (SendInput, the virtual key and its scan code), the window in front.
void press_key_into(HWND window, unsigned vk, unsigned scan, std::uint8_t hold = 0);
// --talk-keys: the keyboard as the game reads it, once a frame: the fresh presses since the last one.
struct ListKeys {
  std::uint32_t up = 0, down = 0, choose = 0, other = 0;
  std::uint32_t left = 0, right = 0, back = 0;  // a page of goods' alone: to a list they are others
};
ListKeys read_list_keys(HWND window);
void talk_keys(const ListKeys& keys);          // ... for the window that is up, at the world's next frame
std::size_t talk_window_now();                 // the number of the talk's window that is up, or was last (from 1)
const std::wstring* talk_says_now();           // --talk-says: what the player types at this frame, once
// The keys (WM_KEYDOWN, WM_SYSKEYDOWN) and characters (WM_CHAR) that reached the game's own window procedure.
std::uint32_t game_keys() noexcept;
std::uint32_t game_chars() noexcept;
// --type-at: each character of `text` as a Unicode key press (KEYEVENTF_UNICODE), as press_key_into presses a key.
void type_into(HWND window, const std::wstring& text);
// What graceui.dll's test exports say (a test build of GraceUI's, GRACEUI_TEST_EXPORTS), as one status line.
void grace_report(std::uint64_t frame);
// --joints: where a joint of the player's stands in the picture now, in pixels of it, and how large a ball of
// `radius_m` metres about it is there; nothing without a table of joints or a camera, or with the joint behind the camera.
struct InPicture {
  bool there = false;
  float x = 0.0f, y = 0.0f, radius = 0.0f, depth = 0.0f;
};
InPicture player_joint(std::uint32_t joint, float radius_m, float width, float height);
// --grace-take-pause: another mod's connection to GraceUI and its hotkey on Pause, with one status line.
void grace_take_pause();
// --grace-lan: GraceUI's network listener on 127.0.0.2 alone, with one status line.
void grace_lan();
// --grace-copy-at: another mod's private copy of GraceUI asked for its table, and the mod's connection, with one line.
void grace_copy(std::uint64_t frame);
// --pad-chord-at: called every frame; reads pad 0 through GraceUI's filter while a chord is being pressed.
void pad_chord_frame(std::uint64_t frame);
// --pointer and --pad-at: called every frame; each step at its frame, a move checked and corrected on later frames.
void pointer_frame(std::uint64_t frame, HWND window);
// --talk-turn: the right mouse button, down or up, and the mouse moved a little with it.
void turn_by_hand(bool down);
void pad_frame(std::uint64_t frame);

// Parses the command line. On an error, writes the reason to `error` and answers false.
bool parse_options(int argc, wchar_t** argv, Options& out, std::string& error);
const Options& options();
void set_options(const Options& opts);

// --- Status lines: "FAKEGAME <event> key=value ...", on standard output and in the status file ------------------------
void status_open(const std::wstring& file);
void status(const char* fmt, ...);
void status_raw(const char* text, std::size_t size);  // a line already formatted, newline included
void status_flush();
bool body_turned();    // --turns: the body is drawn turned by an eighth of a round and more
bool compass_away();   // --compass-switch: the compass is drawn away, and not by the game
bool sheet_changed();  // --line-sheet: the lines' sheet differs from what it was made as, at the frame before

// --- The task hub ---------------------------------------------------------------------------------------------------------
inline constexpr std::uint32_t kBaseGroups = 10;
inline constexpr std::uint32_t kStandinBase = 5;  // Fg_ActorSettle: positions are final there
std::uint32_t standin_group();                    // kStandinBase + the shift
void hub_create();                                // the hub singleton and its group table
// The program's own four tasks, the second made in `bench` (spike.10's call-site forms).
void hub_register_builtins(FG::TaskUnit* const tasks[4], const std::uint32_t groups[4], FgTaskBench* bench);
void hub_run_frame(std::uint64_t frame, float dt);
// Spike.12 (WHY§296): the manager's map's words, at the title and those the world's first load adds, and the call
// that adds them (on the game thread, once).
std::vector<std::uint32_t> map_title_words();
std::vector<std::uint32_t> map_world_words();
void hub_world_loaded();

struct HubStats {
  std::uint64_t builtin_runs = 0;
  std::uint32_t foreign_tasks = 0;
  std::uint64_t foreign_runs = 0;
  std::uint64_t foreign_us_max = 0;
  std::uint32_t rejected = 0;
  std::uint32_t ignored = 0;
  std::uint64_t live = 0;  // the hub's live tasks (TaskLoomFields.tasks_live): the program's own and any registered
};
HubStats hub_stats();
std::uint32_t group_count();
const char16_t* group_name(std::uint32_t index);

// --- The world ----------------------------------------------------------------------------------------------------------
enum class Phase : std::uint8_t { Boot, Title, Loading, World };
const char* phase_name(Phase p);
void world_create_singletons();  // every singleton, published in its static
void world_register_tasks();     // the program's own four tasks, through the program's own call sites
void world_frame_begin(std::uint64_t frame);  // phases, loading screens, moves, the session's turn online
Phase world_phase();
// The seconds the world has run (0 before it begins).
float world_seconds();
void world_move_all();
void world_publish_hinstance(HINSTANCE instance);
void world_build_for_describe();  // the actors and props, so that each class has a live vtable

struct WorldStats {
  std::uint32_t moves = 0;
  std::uint32_t loads = 0;
  std::uint32_t poisoned = 0;
  std::uint32_t freed = 0;
  std::uint32_t fd4_unset = 0;
};
WorldStats world_stats();

// Instances whose vtables --describe reports (each a live object of its class).
struct ClassSample {
  const char* name;     // e.g. "FG::Actor"
  const char* mangled;  // e.g. ".?AVActor@FG@@"
  const void* object;   // an instance; its first pointer is the class's vtable (at `offset` for a second base)
  std::uint32_t offset; // where that vtable pointer sits in the object
  bool actor;           // has FG::Actor as a base (or is it)
  const char* bases;    // its bases, comma-separated, nearest first
};
std::vector<ClassSample> class_samples();

// --- Faults on request ------------------------------------------------------------------------------------------------
const char* crash_name(Crash c);
bool handled_supported(Handled h);
[[noreturn]] void crash_now(Crash c);
void crash_on_worker(Crash c);
bool handled_exception(Handled h);  // one exception the program raises and handles itself; true if handled
void install_game_filter();
std::uint32_t handled_count();

// --- The foreign-task self-test (a stand-in for EldenNet's T1 and trampoline) -------------------------------------------
void selftest_start(DWORD game_thread_id);
struct SelftestStats {
  bool registered = false;
  bool faulted = false;
  std::uint32_t fault_code = 0;
  std::uint64_t attach = 0;
  std::uint64_t runs = 0;
  std::uint64_t queries = 0;
  std::uint64_t wrong_thread = 0;
  std::uint64_t wrong_group = 0;
  bool body_ok = true;
};
SelftestStats selftest_stats();

// --- --describe -----------------------------------------------------------------------------------------------------------
int describe(HINSTANCE instance);

// The thread that runs frames (the program's main thread).
DWORD game_thread_id();

}  // namespace fakegame
