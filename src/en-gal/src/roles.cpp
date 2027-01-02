// The roles the game-access layer reads by (roles.hpp): our own labels for items, classes and fields, and their binding
// to a layout. Every name here is ours; the game's arrive through gal/'s files.
#include "en/gal/roles.hpp"

#include <algorithm>

namespace en::gal::roles {

namespace {

using proto::Group;

// Each item's id is its number in Lodestar's catalogue, gal/ids.toml (proposal 0005 §4): the catalogue's label is the
// item's, or, for the function, its earlier label (`was`), which schema 1's reports and patterns.toml keep. A test
// holds the two together.
constexpr std::array<ItemInfo, kItemCount> kItems = {{
    {"register_task", ItemKind::Function, true, 2001},
    {"module_handle", ItemKind::Static, false, 1001},
    {"save_data", ItemKind::Static, true, 1002},
    {"game_state", ItemKind::Static, true, 1003},
    {"field_area", ItemKind::Static, false, 1004},
    {"task_hub", ItemKind::Singleton, true, 1005},
    {"characters", ItemKind::Singleton, true, 1006},
    {"session", ItemKind::Singleton, true, 1007},
    {"event_flags", ItemKind::Singleton, false, 1008},
    {"hud", ItemKind::Singleton, false, 1009},
    {"menus", ItemKind::Singleton, false, 1010},
    {"loading", ItemKind::Singleton, false, 1011},
    {"world_clock", ItemKind::Singleton, false, 1012},
    {"camera", ItemKind::Singleton, false, 1013},
    {"param_store", ItemKind::Singleton, false, 1014},
    {"messages", ItemKind::Singleton, false, 1015},
    {"talk_world", ItemKind::Static, false, 1016},
    {"speech_a", ItemKind::Static, false, 1020},
    {"speech_b", ItemKind::Static, false, 1021},
}};

constexpr std::array<std::string_view, kClsCount> kClasses = {
    "task_hub",    "task_group", "characters", "near_entry",  "player_slot", "character",  "player_character",
    "character_parts", "vitals", "motion",     "reaction",    "grip",        "save_data",  "settings",
    "player_data", "item_id",    "game_state", "field_area",  "session",     "hud",        "boss_bar",
    "menus",       "popup",      "loading",    "world_clock", "camera",      "view",       "event_flags",
    "flag_node",   "messages",   "fmg",        "fmg_group",   "param_store", "param_table", "param_row",
    "summons",     "summon_slot", "talk_world",  "talk_record", "speech_a",    "speech_b",    "speech",
    "hud_leads",   "grip_node",  "animation",  "figure",      "figure_pose",
    "figure_rig",  "turn",        "turn_copies", "windows",   "window",      "window_list", "window_question",
    "window_goods", "goods_cells", "window_kinds", "kinds_row", "amount_desk", "amount_box", "amount",
    "page_things", "page_thing",
    "bag",         "bag_row"};

constexpr Use B{true, Group::Session};
constexpr Use use(Group g) { return Use{false, g}; }
constexpr Use kSession = use(Group::Session), kWorld = use(Group::World), kCombat = use(Group::Combat),
              kPlayer = use(Group::Player), kFlags = use(Group::Flags), kText = use(Group::Text), kUi = use(Group::Ui),
              kPlace = use(Group::Place), kCamera = use(Group::Camera), kParams = use(Group::Params);

constexpr std::array<FieldSpec, kFldCount> kFields = {{
    {Cls::TaskHub, "groups", Kind::Ptr, B, false},
    {Cls::TaskHub, "group_count", Kind::Int, B, false},
    {Cls::TaskGroup, "name", Kind::Text, B, false},
    {Cls::Characters, "main_player", Kind::Ptr, kWorld, false},
    {Cls::Characters, "by_distance", Kind::Vector, kWorld, false},
    {Cls::Characters, "player_set", Kind::Ptr, kSession, false},
    {Cls::Characters, "player_set_len", Kind::Int, kSession, false},
    {Cls::NearEntry, "chr", Kind::Ptr, kWorld, false},
    {Cls::NearEntry, "distance", Kind::F32, kWorld, false},
    {Cls::PlayerSlot, "chr", Kind::Ptr, kSession, false},
    {Cls::Character, "handle", Kind::Int, kWorld, false},
    {Cls::Character, "npc_param_id", Kind::Int, kWorld, false},
    {Cls::Character, "model", Kind::Int, kWorld, false},
    {Cls::Character, "entity_id", Kind::Int, kWorld, false},
    {Cls::Character, "chr_type", Kind::Int, kWorld, false},
    {Cls::Character, "team", Kind::Int, kWorld, false},
    {Cls::Character, "block_id", Kind::Int, kWorld, false},
    {Cls::Character, "on_screen", Kind::Bit, kWorld, false},
    {Cls::Character, "dead", Kind::Bit, kWorld, false},
    {Cls::Character, "last_hit_by", Kind::Int, kCombat, true},  // without it, ReadHealth::strikers_known is false
    {Cls::Character, "parts", Kind::Ptr, kWorld, false},
    {Cls::PlayerCharacter, "locked_on", Kind::Int, kCombat, true},
    {Cls::PlayerCharacter, "ride_state", Kind::Int, kPlayer, true},
    {Cls::Parts, "vitals", Kind::Ptr, kWorld, false},
    {Cls::Parts, "motion", Kind::Ptr, kWorld, false},
    {Cls::Parts, "reaction", Kind::Ptr, kCombat, false},
    {Cls::Parts, "grip", Kind::Ptr, kCombat, false},
    {Cls::Vitals, "hp", Kind::Int, kWorld, false},
    {Cls::Vitals, "max_hp", Kind::Int, kWorld, false},
    {Cls::Vitals, "fp", Kind::Int, kWorld, true},
    {Cls::Vitals, "max_fp", Kind::Int, kWorld, true},
    {Cls::Vitals, "stamina", Kind::Int, kWorld, true},
    {Cls::Vitals, "max_stamina", Kind::Int, kWorld, true},
    {Cls::Motion, "pos", Kind::Vec3, kWorld, false},
    // (Kept by its old name alone: what stood there says that a character reels, and never what struck it.)
    {Cls::Reaction, "recv_dmg_type", Kind::Int, kCombat, true},
    {Cls::Reaction, "reels", Kind::Int, kCombat, true},
    {Cls::GripNode, "throw_state", Kind::Int, kCombat, false},
    {Cls::SaveData, "play_time", Kind::Int, kPlayer, false},
    {Cls::SaveData, "death_count", Kind::Int, kPlayer, false},
    // How many times the game was finished with this character. Where the layout lacks it, every journey reads as the
    // first: right for a character on its first, and a later one would keep the one before's memories and stages. So a
    // development build does without it and a release doesn't (release_must).
    {Cls::SaveData, "ng_level", Kind::Int, kPlayer, true},
    {Cls::SaveData, "boss_fight", Kind::Int, kPlayer, true},
    {Cls::SaveData, "player_data", Kind::Ptr, kPlayer, false},
    {Cls::SaveData, "settings", Kind::Ptr, kUi, true},
    {Cls::Settings, "show_subtitles", Kind::Int, kUi, true},
    {Cls::PlayerData, "level", Kind::Int, kPlayer, false},
    {Cls::PlayerData, "archetype", Kind::Int, kPlayer, false},
    {Cls::PlayerData, "body", Kind::Int, kPlayer, false},
    {Cls::PlayerData, "keepsake", Kind::Int, kPlayer, false},
    {Cls::PlayerData, "runes", Kind::Int, kPlayer, false},
    {Cls::PlayerData, "name", Kind::Text, kPlayer, false},
    // Solo play (O230): these two and the lobby's state must read as solo where the layout carries them, and are not
    // asked where it doesn't; the player set, which must hold one, always is. One the layout carries and cannot be read
    // by (another kind) is no absence: its group has a gap (Bound::gap).
    {Cls::PlayerData, "multiplay_role", Kind::Int, kSession, true},
    {Cls::PlayerData, "is_my_world", Kind::Int, kSession, true},
    {Cls::PlayerData, "gear", Kind::Array, kPlayer, true},
    {Cls::ItemId, "id", Kind::Int, kPlayer, true},
    {Cls::GameState, "save_slot", Kind::Int, kPlayer, false},
    {Cls::GameState, "talk_cam_id", Kind::Int, kUi, true},
    // The place's name by the area's own number. No build's table has it: the nearest row of the place names' sheet, or
    // the nearest lit grace, is to say it instead (Engine's K439). Without it the group reads the time of day alone.
    {Cls::FieldArea, "place_id", Kind::Int, kPlace, true},
    {Cls::Session, "lobby_state", Kind::Int, kSession, true},
    {Cls::Hud, "hud_state", Kind::Int, kUi, false},
    {Cls::Hud, "banner_id", Kind::Int, kUi, true},  // without it no banner is known: nothing waits for one to pass
    {Cls::Hud, "boss_bars", Kind::Array, kUi, false},
    {Cls::BossBar, "handle", Kind::Int, kUi, false},
    {Cls::BossBar, "name_id", Kind::Int, kUi, false},
    {Cls::BossBar, "damage_taken", Kind::Int, kUi, false},
    {Cls::Menus, "screen_state", Kind::Int, kUi, false},
    // Which kinds of the game's menus are up, a bit a kind (the twenty-fourth round; Engine's name, WHY§833):
    // nothing with none up. The bits' names are the layout's to give, a build at a time.
    {Cls::Menus, "open_kinds", Kind::Int, kUi, true},
    {Cls::Menus, "popup", Kind::Ptr, kUi, true},
    {Cls::Popup, "talk_id", Kind::Int, kUi, true},
    {Cls::Loading, "load_counter", Kind::Int, kUi, true},
    {Cls::WorldClock, "hour", Kind::Int, kPlace, false},
    {Cls::WorldClock, "minute", Kind::Int, kPlace, false},
    {Cls::Camera, "view", Kind::Ptr, kCamera, false},
    {Cls::View, "matrix", Kind::Mat4, kCamera, false},
    {Cls::View, "fov", Kind::F32, kCamera, false},
    {Cls::View, "aspect", Kind::F32, kCamera, true},
    {Cls::EventFlags, "divisor", Kind::Int, kFlags, false},
    {Cls::EventFlags, "map", Kind::Map, kFlags, false},
    {Cls::EventFlags, "holder_base", Kind::Ptr, kFlags, false},
    {Cls::FlagNode, "left", Kind::Ptr, kFlags, false},
    {Cls::FlagNode, "parent", Kind::Ptr, kFlags, false},
    {Cls::FlagNode, "right", Kind::Ptr, kFlags, false},
    {Cls::FlagNode, "key", Kind::Int, kFlags, false},
    {Cls::FlagNode, "mode", Kind::Int, kFlags, false},
    {Cls::FlagNode, "value", Kind::Int, kFlags, false},
    {Cls::Messages, "tables", Kind::Ptr, kText, false},
    {Cls::Messages, "count", Kind::Int, kText, false},
    {Cls::Fmg, "group_count", Kind::Int, kText, false},
    {Cls::Fmg, "size", Kind::Int, kText, true},  // the table's own length: the bound of its strings, where it stands
    {Cls::Fmg, "offsets_off", Kind::Int, kText, false},
    {Cls::FmgGroup, "offset_index", Kind::Int, kText, false},
    {Cls::FmgGroup, "first_id", Kind::Int, kText, false},
    {Cls::FmgGroup, "last_id", Kind::Int, kText, false},
    // A param table's block (package 50): how many rows it has, where the first one's data begin and where the last
    // one's have ended; and a row's reference, its id and where its data begin. Every place is from the block's start.
    {Cls::ParamTable, "row_count", Kind::Int, kParams, false},
    {Cls::ParamTable, "data_off", Kind::Int, kParams, false},
    {Cls::ParamTable, "data_end", Kind::Int, kParams, false},
    {Cls::ParamTable, "type", Kind::Int, kParams, true},  // where its own name stands
    {Cls::ParamRow, "id", Kind::Int, kParams, false},
    {Cls::ParamRow, "data", Kind::Int, kParams, false},
    // The state of the subtitle of a talk's line and of an event's line (the twenty-seventh round; Engine's names,
    // WHY§1005): a byte each, leads. What a value says is the layout's to note, a build at a time.
    {Cls::Menus, "subtitle_talk", Kind::Int, kUi, true},
    {Cls::Menus, "subtitle_event", Kind::Int, kUi, true},
    // The player's summoned spirits (the twenty-seventh round's leads, read through the layout from the
    // twenty-eighth): the manager's pointer to their list and the two counts beside it; in the list's object the
    // character at its start and the slots after it; in a slot the character.
    {Cls::Characters, "summon_list", Kind::Ptr, kWorld, true},
    {Cls::Characters, "summon_groups", Kind::Int, kWorld, true},
    {Cls::Characters, "summon_count", Kind::Int, kWorld, true},
    {Cls::Summons, "head", Kind::Ptr, kWorld, true},
    {Cls::Summons, "slots", Kind::Array, kWorld, true},
    {Cls::SummonSlot, "chr", Kind::Ptr, kWorld, true},
    // The game's talk record (the thirty-first and thirty-second rounds' leads; Engine's K155, K158, K159): in the
    // object of the layout's lead item talk_world a pointer to the record, and in the record who speaks, who spoke
    // last and the line's number. Read where the build's table places the talks' static (Item::TalkWorld).
    {Cls::TalkWorld, "record", Kind::Ptr, kUi, true},
    {Cls::TalkRecord, "speaker", Kind::Int, kUi, true},
    {Cls::TalkRecord, "last_speaker", Kind::Int, kUi, true},
    {Cls::TalkRecord, "line", Kind::Int, kUi, true},
    // Beside the talk record, confirmed by the thirty-fourth round (Engine's K211): the record's fraction that
    // fades after a talk; the offer to talk (in the object of the item speech_a the kind of act offered and whether
    // the offer is on screen, in speech_b's the character the offer is with), read where the build's table places
    // the two statics (Item::SpeechA, Item::SpeechB); and a character's part that names whom it speaks to.
    {Cls::TalkRecord, "fade", Kind::F32, kUi, true},
    {Cls::SpeechA, "offer_kind", Kind::Int, kUi, true},
    {Cls::SpeechA, "offer_shown", Kind::F32, kUi, true},
    {Cls::SpeechB, "at_hand", Kind::Ptr, kUi, true},
    {Cls::Parts, "speech", Kind::Ptr, kWorld, true},
    {Cls::Speech, "spoken_to", Kind::Int, kWorld, true},
    {Cls::Speech, "looks_at", Kind::Int, kWorld, true},  // a lead: whom the character is asked to look at in a talk
    // LEADS for the game's menus (the thirty-fifth round; Engine's K211, named by K264): three of that round's
    // fifteen, each seen in all five holds of ten seconds by EldenNet's reader. Read by world_alone only where the
    // caller asks (set_menu_leads). menu_up: one value of its top byte with no menu and through a talk's lines,
    // another with an NPC's list, a page under it, a shop, the main menu or the map. npc_menu: as at
    // Ui::talk_entry (en/proto/snapshot.hpp). hud_state (class hud_leads: the HUD's
    // object read a second time, at its own size, so that a layout can bind it without binding the HUD's class,
    // whose state the ui group's check and every snapshot would then ask for): its low two bits tell the HUD up,
    // hidden, and the main menu apart. Not yet seen through a fade, on a grace's seat or around a death.
    //
    // RETIRED by the thirty-fifth round (2026-12-19), by their labels in that round's layout: not to be proposed
    // again unread. Each was read in every frame of the round by the reader.
    //   menus.lead_a (+0x18)         never changed; the tape's "nothing" there was its text rule's run
    //   menus.lead_b (+0x20)         never changed; the same run
    //   menus.lead_c (+0xA4)         one byte differs in the main menu, and for six seconds with no menu up
    //   menus.lead_f (+0x8E0)        half an address, one for each page: a pointer, no state
    //   menus.child_a (+0x80)        a pointer that stood throughout (read again since round 66, as the way to the
    //                                window a talk opens: menus.windows, below)
    //   menus.child_b (+0x88)        a pointer that stood throughout
    //   menus.child_c (+0x31E8)      a pointer that stood throughout
    //   menu_child_a.lead_a (+0x58)  nothing or one with any menu: says no more than menu_up, one object further
    //   menu_child_b.lead_a (+0x148) the same
    //   menu_child_b.lead_b (+0x18C) the upper half of an address that reads all ones with any menu
    //   menu_child_c.lead_a (+0x660) never changed
    //   menu_child_c.lead_b (+0x664) never changed
    {Cls::Menus, "menu_up", Kind::Int, kUi, true},
    {Cls::Menus, "npc_menu", Kind::Int, kUi, true},
    {Cls::HudLeads, "hud_state", Kind::Int, kUi, true},
    // Who felled a character: its killer's handle, by package 50's third job, and nothing at a blow (Engine's K351:
    // a field of its own, so that a death reads it and a blow only last_hit_by). Of the world's group, beside `dead`:
    // a lead, read where the build's table binds it.
    {Cls::Character, "felled_by", Kind::Int, kWorld, true},
    // Round 39's leads, which nothing of the snapshot reads yet: the slot each hand uses, 0 to 2 of its three among the
    // gear; and in the talk record the handle of who struck the player last, the player alone.
    {Cls::PlayerData, "left_slot", Kind::Int, kPlayer, true},
    {Cls::PlayerData, "right_slot", Kind::Int, kPlayer, true},
    {Cls::TalkRecord, "player_struck_by", Kind::Int, kCombat, true},
    // Round 45's tape: the word before the two slots says how the weapons are held.
    {Cls::PlayerData, "hold", Kind::Int, kPlayer, true},
    // The tapes of rounds 38 and 40: beside each other in the main player's object the place where it stands in its own
    // map, which does not move when the game shifts the world's origin as motion.pos does, and the map's number. What
    // the rows of graces and of places are to be compared with (Engine's K439).
    {Cls::PlayerCharacter, "map_pos", Kind::Vec3, kPlayer, true},
    {Cls::PlayerCharacter, "map_id", Kind::Int, kPlayer, true},
    // Round 39's tape: the throw's state is not in the part itself but in what its pointer leads to.
    {Cls::Grip, "node", Kind::Ptr, kCombat, false},
    // Round 48's tapes, leads both (Engine's K707). The number of the animation a character is in: 700 to 799 while it
    // rests in a pose. And how far it has noticed the player: 1 before, more after, nothing once it is dead. A snapshot
    // says either only where the table calls the field confirmed; a job reads them as they are.
    {Cls::Parts, "animation", Kind::Ptr, kWorld, true},
    {Cls::Animation, "number", Kind::Int, kWorld, true},
    {Cls::Vitals, "noticed", Kind::Int, kWorld, true},
    // Round 51's tapes, a lead: set while the game has the body switched on. A snapshot says `off` by it only where the
    // table calls it confirmed (Engine's K830); a job reads it as it is.
    {Cls::Character, "switched_on", Kind::Bit, kWorld, true},
    // Round 55's tapes, leads: the way from a character to the table of its body's joints, one row of three times four
    // floats each (its turn, and its place in the world's axes). Which rows are whose neck and head, [joints] says, a
    // body a row. Read for the words over somebody's head alone (render_feed), with checks of their own.
    {Cls::Character, "figure", Kind::Ptr, kWorld, true},
    {Cls::Figure, "pose", Kind::Ptr, kWorld, true},
    {Cls::FigurePose, "joints", Kind::Ptr, kWorld, true},
    // Round 60's file, leads: a second table of the body's joints, a row of a place, a turn and a size in the body's
    // own axes; and the turn of the body itself, which with its place brings them into the world's.
    {Cls::Figure, "rig", Kind::Ptr, kWorld, true},
    {Cls::FigureRig, "joints", Kind::Ptr, kWorld, true},
    {Cls::Motion, "turn", Kind::Vec4, kWorld, true},
    // Round 38's tape, leads both, which nothing of the snapshot reads (O280): in the HUD's object the view's heading in
    // degrees, and a byte beside it that reads nothing while the HUD is put away and in a great foe's fight.
    {Cls::HudLeads, "compass_heading", Kind::F32, kUi, true},
    {Cls::HudLeads, "compass_on", Kind::Int, kUi, true},
    // Round 65: 1 while a menu is open, 0 in the world. For the trials' own look alone (switch_place).
    {Cls::HudLeads, "compass_cover", Kind::Int, kUi, true},
    // Rounds 52 to 60's tapes, leads all: a body's heading as an upright quaternion (0, y, 0, w), twice in the part that
    // moves it, and twice more in the part at slot 24. 0 looks along the negative third axis. No snapshot reads them:
    // they are for the trials' own look alone (turn_place).
    {Cls::Motion, "turns", Kind::Array, kWorld, true},
    {Cls::Parts, "turn_copies", Kind::Ptr, kWorld, true},
    {Cls::TurnCopies, "turns", Kind::Array, kWorld, true},
    // Round 66's tapes, leads all: the window a talk opens (Ui::talk_choice, talk_list, talk_question). Behind the menus'
    // object stands one of the windows: whether one is up, the one that was opened last, and the number of the entry
    // chosen there (all ones until one is; the script's own number, not the line's place). The opened one holds either
    // a list's lines or a question's answers, each with how many there are and which is lit, from 0. Which of the two
    // it is, `kind` tells: the place in the game's image that the object's first word points to.
    {Cls::Menus, "windows", Kind::Ptr, kUi, true},
    {Cls::Windows, "up", Kind::Int, kUi, true},
    {Cls::Windows, "window", Kind::Ptr, kUi, true},
    {Cls::Windows, "choice", Kind::Int, kUi, true},
    {Cls::Window, "kind", Kind::Ptr, kUi, true},
    {Cls::Window, "list", Kind::Ptr, kUi, true},
    {Cls::Window, "question", Kind::Ptr, kUi, true},
    {Cls::WindowList, "count", Kind::Int, kUi, true},
    {Cls::WindowList, "lit", Kind::Int, kUi, true},
    {Cls::WindowQuestion, "count", Kind::Int, kUi, true},
    {Cls::WindowQuestion, "lit", Kind::Int, kUi, true},
    // A shop's page (rounds 73 and 74), for a build that looks: in the window, where it is a shop's, the cells of the
    // goods (which is lit, from 0 and by rows, the empty cells of a row that isn't full counted; how many stand in a row,
    // how many rows are seen) and the row of kinds over them (which is shown, and how many there are). Behind the menus'
    // object the box that asks how many pieces: the number in it, the least and the most, and what the larger step adds.
    {Cls::Window, "goods", Kind::Ptr, kUi, true},
    {Cls::WindowGoods, "cells", Kind::Ptr, kUi, true},
    {Cls::GoodsCells, "lit", Kind::Int, kUi, true},
    {Cls::GoodsCells, "columns", Kind::Int, kUi, true},
    {Cls::GoodsCells, "rows", Kind::Int, kUi, true},
    {Cls::Window, "kinds", Kind::Ptr, kUi, true},
    {Cls::WindowKinds, "row", Kind::Ptr, kUi, true},
    {Cls::KindsRow, "lit", Kind::Int, kUi, true},
    {Cls::KindsRow, "count", Kind::Int, kUi, true},
    {Cls::Menus, "amounts", Kind::Ptr, kUi, true},
    {Cls::AmountDesk, "box", Kind::Ptr, kUi, true},
    {Cls::AmountBox, "amount", Kind::Ptr, kUi, true},
    {Cls::Amount, "most", Kind::Int, kUi, true},
    {Cls::Amount, "number", Kind::Int, kUi, true},
    {Cls::Amount, "least", Kind::Int, kUi, true},
    {Cls::Amount, "step", Kind::Int, kUi, true},
    // Package 79's (rounds 75 and 76): how many cells the page has, and behind the same object as the cells its own
    // list, from the first entry to the end of the last: of each cell how many of the thing there are, its number with
    // its kind in the four highest bits as in the player's list, and its handle there. Of the menus: whether a box is
    // up over the page.
    {Cls::GoodsCells, "count", Kind::Int, kUi, true},
    {Cls::WindowGoods, "things", Kind::Ptr, kUi, true},
    {Cls::PageThings, "first", Kind::Ptr, kUi, true},
    {Cls::PageThings, "end", Kind::Ptr, kUi, true},
    {Cls::PageThing, "many", Kind::Int, kUi, true},
    {Cls::PageThing, "thing", Kind::Int, kUi, true},
    {Cls::PageThing, "handle", Kind::Int, kUi, true},
    {Cls::Menus, "box", Kind::Int, kUi, true},
    // Package 80's: the control on top and what holds it. Each leads to one object while the page is lit, to another while
    // a box is up, and back (rounds 73, 74 and 76). A search begins at them (job_file.hpp, `top`); no reader goes by them.
    {Cls::Menus, "top", Kind::Ptr, kUi, true},
    {Cls::Menus, "top_holder", Kind::Ptr, kUi, true},
    // What the player carries (rounds 44 to 47, by a job's own list; package 79 by these): the sheet's object once more,
    // at its own size, so that no snapshot copies more of the sheet for it. The list's rows, what it has room for and how
    // many are in use; and the handles of what is worn, by the places of `gear`. A row: the handle, the thing's number with
    // its kind in the four highest bits, and how many. Read by bag_look alone.
    {Cls::Bag, "rooms", Kind::Int, kPlayer, true},
    {Cls::Bag, "rows", Kind::Ptr, kPlayer, true},
    {Cls::Bag, "used", Kind::Int, kPlayer, true},
    {Cls::Bag, "worn", Kind::Array, kPlayer, true},
    {Cls::BagRow, "handle", Kind::Int, kPlayer, true},
    {Cls::BagRow, "thing", Kind::Int, kPlayer, true},
    {Cls::BagRow, "many", Kind::Int, kPlayer, true},
}};

constexpr std::string_view kLobbyNames[] = {"None", "Hosting", "Joined", "Other"};
constexpr std::string_view kRoleNames[] = {"Host", "Cooperator", "Invader", "Other"};
constexpr std::string_view kScreenNames[] = {"InGame", "Loading", "Title"};
constexpr std::string_view kHudNames[] = {"HideAll", "ShowAll", "PopupMenu", "Default"};
constexpr std::string_view kBodyNames[] = {"A", "B"};
constexpr std::string_view kRideNames[] = {"OnFoot", "Riding"};
constexpr std::string_view kHoldNames[] = {"OneEach", "RightInBoth", "LeftInBoth"};
constexpr std::array<EnumSpec, kEnumCount> kEnums = {{
    {"lobby", Fld::Lobby, kLobbyNames},
    {"multiplay_role", Fld::Role, kRoleNames},
    {"screen", Fld::Screen, kScreenNames},
    {"hud", Fld::HudState, kHudNames},
    {"body", Fld::Body, kBodyNames},
    {"ride", Fld::PlayerRide, kRideNames},
    {"hold", Fld::HowHeld, kHoldNames},
}};

constexpr Item kSessionItems[] = {Item::Session, Item::SaveData, Item::Characters};
constexpr Item kWorldItems[] = {Item::Characters};
constexpr Item kPlayerItems[] = {Item::SaveData, Item::GameState, Item::Characters};
constexpr Item kFlagsItems[] = {Item::EventFlags};
constexpr Item kTextItems[] = {Item::Messages};
constexpr Item kUiItems[] = {Item::Hud, Item::Menus};
constexpr Item kPlaceItems[] = {Item::FieldArea, Item::WorldClock};
constexpr Item kCameraItems[] = {Item::Camera};
constexpr Item kParamsItems[] = {Item::ParamStore};

// Fields of another group's that a group's reads go through (combat's characters are world's walk; session's sheet is
// reached through the save data).
constexpr Fld kSessionAlso[] = {Fld::SavePlayerData};
constexpr Fld kCombatAlso[] = {Fld::MainPlayer, Fld::ByDistance, Fld::NearChr, Fld::NearDistance, Fld::ChrHandle,
                               Fld::ChrParts};
constexpr Fld kPlayerAlso[] = {Fld::MainPlayer};
std::span<const Fld> also_of(Group g) {
  switch (g) {
    case Group::Session: return kSessionAlso;
    case Group::Combat: return kCombatAlso;
    case Group::Player: return kPlayerAlso;
    default: return {};
  }
}

bool is_int(FieldType t) {
  switch (t) {
    case FieldType::U8:
    case FieldType::U16:
    case FieldType::U32:
    case FieldType::U64:
    case FieldType::I32:
    case FieldType::Bool8:
    case FieldType::Bits:
    case FieldType::Handle: return true;
    default: return false;
  }
}

}  // namespace

const ItemInfo& info(Item item) noexcept { return kItems[index(item)]; }
std::string_view label(Cls c) noexcept { return kClasses[static_cast<std::size_t>(c)]; }
const FieldSpec& spec(Fld f) noexcept { return kFields[index(f)]; }
bool release_must(Fld f) noexcept { return f == Fld::NgLevel; }
const EnumSpec& spec(Enum e) noexcept { return kEnums[static_cast<std::size_t>(e)]; }

std::optional<Cls> class_of(Item item) noexcept {
  switch (item) {
    case Item::RegisterTask:
    case Item::ModuleHandle: return std::nullopt;
    case Item::SaveData: return Cls::SaveData;
    case Item::GameState: return Cls::GameState;
    case Item::FieldArea: return Cls::FieldArea;
    case Item::TaskHub: return Cls::TaskHub;
    case Item::Characters: return Cls::Characters;
    case Item::Session: return Cls::Session;
    case Item::EventFlags: return Cls::EventFlags;
    case Item::Hud: return Cls::Hud;
    case Item::Menus: return Cls::Menus;
    case Item::Loading: return Cls::Loading;
    case Item::WorldClock: return Cls::WorldClock;
    case Item::Camera: return Cls::Camera;
    case Item::ParamStore: return Cls::ParamStore;
    case Item::Messages: return Cls::Messages;
    case Item::TalkWorld: return Cls::TalkWorld;
    case Item::SpeechA: return Cls::SpeechA;
    case Item::SpeechB: return Cls::SpeechB;
  }
  return std::nullopt;
}

bool kind_matches(Kind kind, FieldType type) noexcept {
  switch (kind) {
    case Kind::Int: return is_int(type);
    case Kind::Ptr: return type == FieldType::Ptr;
    case Kind::Bit: return type == FieldType::Bit || type == FieldType::Bool8;
    case Kind::F32: return type == FieldType::F32;
    case Kind::Vec3: return type == FieldType::Vec3f;
    case Kind::Vec4: return type == FieldType::Vec4f;
    case Kind::Mat4: return type == FieldType::Mat4f;
    case Kind::Text: return type == FieldType::Utf16;
    case Kind::Array: return type == FieldType::Array;
    case Kind::Vector: return type == FieldType::DlVector;
    case Kind::Map: return type == FieldType::DlMap;
  }
  return false;
}

std::span<const Item> items_of(Group g) noexcept {
  switch (g) {
    case Group::Session: return kSessionItems;
    case Group::World:
    case Group::Combat: return kWorldItems;
    case Group::Player: return kPlayerItems;
    case Group::Flags: return kFlagsItems;
    case Group::Text: return kTextItems;
    case Group::Ui: return kUiItems;
    case Group::Place: return kPlaceItems;
    case Group::Camera: return kCameraItems;
    case Group::Params: return kParamsItems;
    case Group::Status: return {};
  }
  return {};
}

Bound::Bound(const Layout& layout) noexcept
    : param_list_(layout.param_list().has_value()), fmg_(layout.fmg().has_value()) {
  for (std::size_t c = 0; c < kClsCount; ++c) cls_[c] = layout.find_class(kClasses[c]);
  for (std::size_t f = 0; f < kFldCount; ++f) {
    const ClassLayout* c = cls_[static_cast<std::size_t>(kFields[f].cls)];
    const FieldLayout* field = c != nullptr ? c->field(kFields[f].name) : nullptr;
    fld_[f] = field != nullptr && kind_matches(kFields[f].kind, field->type) ? field : nullptr;
  }
  for (std::size_t e = 0; e < kEnumCount; ++e) {
    const FieldLayout* field = fld_[index(kEnums[e].field)];
    const EnumTable* t = field != nullptr && !field->enum_table.empty() ? layout.find_enum(field->enum_table) : nullptr;
    // Every value it gives must be a name the snapshot knows.
    if (t != nullptr) {
      for (const auto& [raw, name] : t->values) {
        if (std::find(kEnums[e].names.begin(), kEnums[e].names.end(), name) == kEnums[e].names.end()) t = nullptr;
        if (t == nullptr) break;
      }
    }
    enum_[e] = t;
  }
}

bool Bound::carries(Fld f) const noexcept {
  const ClassLayout* c = cls(spec(f).cls);
  return c != nullptr && c->field(spec(f).name) != nullptr;
}

std::uint32_t Bound::size_of(Cls c) const noexcept {
  const ClassLayout* k = cls(c);
  if (k == nullptr) return 0;
  return k->buffer_size();  // the copy (or the stride, for an element class), and the far fields' own bytes
}

std::uint32_t Bound::stride_of(Cls c) const noexcept {
  const ClassLayout* k = cls(c);
  if (k == nullptr) return 0;
  return k->stride ? *k->stride : k->copy_size.value_or(0);
}

namespace {
std::optional<Bound::Gap> check_field(const Bound& b, Fld f) {
  const FieldSpec& s = kFields[index(f)];
  if (b.cls(s.cls) == nullptr) return Bound::Gap{label(s.cls), "is not a class of the layout"};
  if (b.size_of(s.cls) == 0) return Bound::Gap{label(s.cls), "has no copy size or stride"};
  if (b.field(f) == nullptr) return Bound::Gap{s.name, "is missing from its class, or of another kind"};
  return std::nullopt;
}
}  // namespace

std::optional<Bound::Gap> Bound::gap(Group g) const noexcept {
  if (g == Group::Status) return Gap{"status", "is off until S8 verifies it (O40)"};
  for (std::size_t f = 0; f < kFldCount; ++f) {
    const FieldSpec& s = kFields[f];
    if (s.use.boot || s.use.group != g) continue;
    // Of the session's fields one the layout carries has to be read, optional or not: it says whether play is solo.
    if (s.optional && !(g == Group::Session && carries(static_cast<Fld>(f)))) continue;
    if (auto gap = check_field(*this, static_cast<Fld>(f))) return gap;
  }
  for (const Fld f : also_of(g)) {
    if (auto gap = check_field(*this, f)) return gap;
  }
  if (g == Group::Text && !fmg_) return Gap{"fmg", "is missing: the way to the text tables, and where their groups begin"};
  if (g == Group::Params) {
    if (!param_list_) return Gap{"param_list", "is missing: where the param tables' list is"};
    if (size_of(Cls::ParamStore) == 0) return Gap{label(Cls::ParamStore), "has no copy size or stride"};
  }
  for (std::size_t e = 0; e < kEnumCount; ++e) {
    const FieldSpec& s = kFields[index(kEnums[e].field)];
    if (s.use.boot || s.use.group != g || fld_[index(kEnums[e].field)] == nullptr) continue;
    if (enum_[e] == nullptr) return Gap{kEnums[e].table, "is missing, or names a value the snapshot does not know"};
  }
  return std::nullopt;
}

std::optional<Bound::Gap> Bound::boot_gap() const noexcept {
  for (std::size_t f = 0; f < kFldCount; ++f) {
    if (!kFields[f].use.boot) continue;
    if (auto gap = check_field(*this, static_cast<Fld>(f))) return gap;
  }
  return std::nullopt;
}

}  // namespace en::gal::roles
