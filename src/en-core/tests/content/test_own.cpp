// The characters of the player's own (profile.hpp, own.hpp; NPC §4.5, §4.7; S15.1.c): their file read, written and read
// back, what refuses one file alone, the bio it makes, whom it binds, and the editor's check. Every text is invented.
#include <doctest.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "../identity/who_rig.hpp"
#include "../test_files.hpp"
#include "en/core/core.hpp"
#include "en/core/identity.hpp"
#include "en/core/knowledge.hpp"
#include "en/core/npc_types.hpp"
#include "en/core/own_list.hpp"
#include "en/core/profile.hpp"
#include "en/core/stubs.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::string_view kPath = "characters/p70100.toml";
constexpr std::string_view kHead = R"(schema = 1
id = "p70100"
rev = 3
seen = [{ param = 70100, name_id = 1201, entity = 55, bar = 0 }]
)";
constexpr std::string_view kWho = "identity = \"You cut reeds by the lake, as your mother did.\"\n";

std::string text(std::string_view more) { return std::string(kHead) + std::string(kWho) + std::string(more); }

ContentFile own(std::string t, std::string path = std::string(kPath)) {
  return ContentFile{std::move(path), std::move(t), ContentOrigin::Override};
}

std::vector<LayerFinding> read(const std::string& t, std::optional<PersonaLayer>* out = nullptr) {
  std::vector<LayerFinding> found;
  auto l = read_layer(own(t), found);
  CHECK(l.has_value() == std::none_of(found.begin(), found.end(), [](const LayerFinding& f) { return f.error; }));
  if (out != nullptr) *out = std::move(l);
  return found;
}

bool only(const std::vector<LayerFinding>& fs, std::string_view field, LayerProblem p, int item = -1) {
  return fs.size() == 1 && fs[0].field == field && fs[0].problem == p && fs[0].item == item && fs[0].error;
}

std::vector<ContentFile> with(std::vector<ContentFile> more) {
  std::vector<ContentFile> files = content_with_overrides();
  files.insert(files.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
  return files;
}

proto::Chr reed(std::uint32_t param = 70100, std::uint32_t entity = 55) {
  proto::Chr c;
  c.handle = proto::ChrHandle{0x700};
  c.param = param;
  c.entity = entity;
  c.team = kFriendly;
  return c;
}

}  // namespace

TEST_CASE("own: its id is the row they were met by, or their bar, and its path stands in the characters' folder") {
  CHECK(own_id({70100, 1201, 55, 0}) == "p70100");
  CHECK(own_id({70100, 1201, 55, 905000}) == "p70100");
  CHECK(own_id({0, 0, 0, 905000}) == "b905000");
  CHECK(own_id({}).empty());
  for (const std::string_view id : {"p70100", "b905000", "p4294967295"}) CHECK(is_own_id(id));
  for (const std::string_view id : {"", "p", "p0", "p0123", "kale", "p12a", "x12", "p42949672950"}) CHECK_FALSE(is_own_id(id));
  CHECK(layer_path("p70100", LayerOf::Own) == kPath);
  CHECK(layer_target(kPath) == LayerTarget{"p70100", LayerOf::Own});
  CHECK_FALSE(layer_target("characters/kale.toml"));
}

TEST_CASE("own: a file reads whole, and its text reads back as it was") {
  std::optional<PersonaLayer> l;
  REQUIRE(read(text(R"x(pronouns = "she"
brief = "the reed-cutter"
knows = ["The lake was once a field.", "Reeds cut at dusk last longest."]
subjects = ["the price of reeds"]
instructions = "Hums while working."
register = "formal"
reply_words_max = 25
[public]
summary = "A woman knee-deep in the shallows, with a curved knife and a bundle of reeds."
[private]
personality = "Patient, and proud of her work."
[voice]
cadence = "Slow, one thought at a time."
diction = "Plain, with a cutter's words for weather."
[[knows_when]]
when = "knows('castle_fallen')"
text = "No one from the cliffs buys reeds any more."
)x"), &l).empty());
  REQUIRE(l.has_value());
  CHECK(l->persona == "p70100");
  CHECK(l->of == LayerOf::Own);
  CHECK(l->rev == 3);
  CHECK(l->seen == std::vector<SeenRecord>{{70100, 1201, 55, 0}});
  CHECK(l->fields.size() == kOwnFields.size());
  CHECK(l->fields["summary"].get<std::string>().starts_with("A woman"));
  CHECK(l->fields["later"] == nlohmann::json::array({nlohmann::json{
                                  {"text", "No one from the cliffs buys reeds any more."}, {"choice", "castle_fallen"}}}));
  l->assisted = true;
  l->fields["identity"] = "Two\nlines, \"quoted\" and a \\ in them.";
  l->seen.push_back({0, 0, 0, 905000});
  std::optional<PersonaLayer> back;
  REQUIRE(read(layer_text(*l), &back).empty());
  REQUIRE(back.has_value());
  l->fields["identity"] = "Two lines, \"quoted\" and a \\ in them.";  // one paragraph
  CHECK(*back == *l);
}

TEST_CASE("own: what refuses a file, by its field and item") {
  CHECK(only(read("schema = 1\nid = \"p70100\"\n" + std::string(kWho)), "", LayerProblem::Seen));  // of no one
  CHECK(only(read(text("").replace(text("").find("p70100"), 6, "p70101")), "", LayerProblem::Seen));
  CHECK(only(read("schema = 1\nid = \"p70100\"\nseen = [{ param = 0, bar = 0 }]\n" + std::string(kWho)), "",
             LayerProblem::Seen));
  CHECK(only(read("schema = 1\nid = \"p70100\"\nseen = [{ param = 1, name = 2 }]\n" + std::string(kWho)), "",
             LayerProblem::Seen));
  CHECK(only(read(std::string(kHead)), "identity", LayerProblem::Empty));  // who they are
  CHECK(only(read(std::string(kHead) + "identity = \"\"\n"), "identity", LayerProblem::Empty));
  CHECK(only(read("schema = 2\nid = \"p70100\"\n"), "", LayerProblem::NewerSchema));
  CHECK(only(read("schema = = 1\n"), "", LayerProblem::NotRead));
  CHECK(only(read(text("stages = []\n")), "", LayerProblem::UnknownKey));
  CHECK(only(read(text("[public]\nstanding = \"x\"\n")), "", LayerProblem::UnknownKey));
  CHECK(only(read(text("pronouns = \"we\"\n")), "pronouns", LayerProblem::NotAChoice));
  CHECK(only(read(text("register = \"loud\"\n")), "register", LayerProblem::NotAChoice));
  CHECK(only(read(text("reply_words_max = 5\n")), "reply_words_max", LayerProblem::OutOfRange));
  CHECK(only(read(text("brief = \"someone with a very long name\"\n")), "brief", LayerProblem::TooManyChars));
  CHECK(only(read(text("knows = [\"One.\", 2]\n")), "knows", LayerProblem::WrongType, 1));
  // A later truth waits for one turn of the land, by what they have heard of it alone (MEM §6.2).
  const auto later = [](std::string_view when, std::string_view rest) {
    return "[[knows_when]]\nwhen = \"" + std::string(when) + "\"\n" + std::string(rest);
  };
  for (const std::string_view when : {"world('castle_fallen')", "true", "knows('castle_fallen') || true", "knows('')",
                                      "knows('Castle')", "", "castle_fallen"}) {
    CAPTURE(when);
    const std::vector<LayerFinding> found = read(text(later(when, "text = \"It fell.\"\n")));
    CHECK(only(found, "later", LayerProblem::NotAChoice, 0));
    CHECK(words(found.at(0)) == "Choose the turn of the land it waits for from the list.");
  }
  CHECK(only(read(text(later("knows('castle_fallen')", ""))), "later", LayerProblem::WrongType, 0));
  CHECK(only(read(text(later("knows('castle_fallen')", "text = \"It fell.\"\nspoiler = 0\n"))), "later",
             LayerProblem::WrongType, 0));
  CHECK(only(read(text(later("knows('castle_fallen')", "text = \"\"\n"))), "later", LayerProblem::Empty, 0));
  CHECK(only(read(text("knows_when = \"one\"\n")), "later", LayerProblem::WrongType));
  std::string five;
  for (int i = 0; i < 5; ++i) five += later("knows('castle_fallen')", "text = \"It fell.\"\n");
  CHECK(only(read(text(five)), "later", LayerProblem::TooManyItems));
  CHECK(only(read(text("knows = [\"1\", \"2\", \"3\", \"4\", \"5\", \"6\", \"7\"]\n")), "knows", LayerProblem::TooManyItems));
  const std::vector<LayerFinding> f = read(text("pronouns = \"we\"\n"));
  CHECK(words(f.at(0)) == "Not one of he, she, they and it.");
  CHECK(words(read(std::string(kHead)).at(0)).starts_with("Say who they are"));
}

TEST_CASE("own: its caps are the bio's, so whatever reads makes a bio") {
  const auto many = [](std::size_t n) {
    std::string s;
    for (std::size_t i = 0; i < n; ++i) s += (i == 0 ? "" : " ") + std::string("reed");
    return s;
  };
  const auto lines = [&](std::size_t n, std::size_t w) {
    std::string s = "[";
    for (std::size_t i = 0; i < n; ++i) s += (i == 0 ? "" : ", ") + ("\"" + many(w) + "\"");
    return s + "]";
  };
  const std::string t = std::string(kHead) + "identity = \"" + many(40) + "\"\nbrief = \"a reed-cutter by the la\"\n" +
                        "pronouns = \"it\"\nknows = " + lines(6, 20) + "\nsubjects = " + lines(8, 10) +
                        "\ninstructions = \"" + many(35) + "\"\nregister = \"chant\"\nreply_words_max = 60\n" +
                        "[public]\nsummary = \"" + many(60) + "\"\n[private]\npersonality = \"" + many(80) +
                        "\"\n[voice]\ncadence = \"" + many(60) + "\"\ndiction = \"" + many(40) + "\"\n";
  CHECK(read(t).empty());
  const ContentPack pack = pack_of(with({own(t)}));
  CHECK(pack.layer_findings.empty());
  CHECK(pack.persona("p70100") != nullptr);
}

TEST_CASE("own: a profile among the others, with EldenNet's words where the player wrote none") {
  const ContentPack before = pack_of(content_with_overrides());
  const ContentPack pack = pack_of(with({own(text(""))}));
  CHECK(pack.personas.size() == before.personas.size() + 1);
  CHECK(pack.hash != before.hash);
  const PersonaRow* row = pack.row("p70100");
  REQUIRE(row != nullptr);
  CHECK(row->own);
  CHECK(row->character);
  CHECK(row->npc_params.empty());
  const Persona* p = pack.persona("p70100");
  REQUIRE(p != nullptr);
  REQUIRE(p->character.has_value());
  CHECK(p->character->own);
  CHECK(p->origin == ContentOrigin::Override);
  CHECK(p->display_name_fallback == "a stranger");
  CHECK(p->deflections.size() == 3);
  CHECK(p->resolved(0)["stage"]["identity"] == "You cut reeds by the lake, as your mother did.");
  CHECK(p->resolved(0)["pronouns"] == "they");
  // A save of the same words is the same profile: no prepared line of theirs goes stale.
  std::string saved = text("");
  saved.replace(saved.find("rev = 3"), 7, "rev = 4");
  CHECK(pack_of(with({own(saved)})).persona("p70100")->hash == p->hash);
  // EldenNet ships none, and the player's own word for one may be a name.
  CHECK_FALSE(load_content(std::vector<ContentFile>(with({ContentFile{std::string(kPath), text(""), ContentOrigin::Shipped}})))
                  .has_value());
  CHECK(pack_of(with({own(text("brief = \"Old Marra\"\n"))})).persona("p70100")->display_name_fallback == "Old Marra");
}

TEST_CASE("own: an error refuses that file alone, a template mark in any field among them") {
  stubs::StubSpeech speech;
  Core core{speech.parts()};
  const std::string other = with_replaced(text(""), "p70100", "p70300");
  REQUIRE(core.load_content(with({own(text("[public]\nsummary = \"{{ a }}\"\n")), own(other, "characters/p70300.toml"),
                                  own("nothing = 1\n", "characters/p70400.toml")}),
                            Realm::Eval)
              .empty());
  CHECK_FALSE(core.directory().find("p70100").has_value());
  CHECK(core.directory().pack().row("p70100") == nullptr);
  CHECK_FALSE(core.directory().find("p70400").has_value());
  REQUIRE(core.directory().find("p70300").has_value());
  const std::vector<LayerFinding>& f = core.layer_findings();
  CHECK(std::any_of(f.begin(), f.end(), [](const LayerFinding& x) {
    return x.file == kPath && x.field == "summary" && x.problem == LayerProblem::Template && x.error;
  }));
}

TEST_CASE("own: a later truth is said once they have heard of its turn, and one EldenNet has no turn for is left out") {
  const std::string t = text(R"x(knows = ["Reeds cut at dusk last longest."]
[[knows_when]]
when = "knows('castle_fallen')"
text = "No one from the cliffs buys reeds any more."
[[knows_when]]
when = "knows('mill_burned')"
text = "The mill is ash."
)x");
  const ContentPack pack = pack_of(with({own(t)}));
  const Persona* p = pack.persona("p70100");
  REQUIRE(p != nullptr);
  REQUIRE(p->character.has_value());
  REQUIRE(p->character->knows_when.size() == 1);
  CHECK(p->character->knows_when[0].when == "knows('castle_fallen')");
  CHECK(p->character->knows_when[0].spoiler == 1);  // the turn's own (world/stages.toml)
  REQUIRE(pack.layer_findings.size() == 1);
  const LayerFinding& f = pack.layer_findings[0];
  CHECK((f.file == kPath && f.field == "later" && f.item == 1 && f.problem == LayerProblem::NotAChoice && !f.error));
  CHECK(words(f) == "Left out: this EldenNet has no such turn of the land.");

  const auto k = Knowledge::build(pack);
  REQUIRE(k.has_value());
  const auto state = [&](const char* name) {
    auto fs = k->fixture(test_file("tests/fixtures/flagstates/" + std::string(name) + ".toml"));
    REQUIRE(fs.has_value());
    return *fs;
  };
  const auto says = [&](const FlagState& fs) {
    const auto lines = k->knowledge_lines(*k->subject("p70100"), fs, k->derive(fs), TurnTalk{});
    return std::any_of(lines.begin(), lines.end(), [](const KnowledgeLine& l) { return l.id == "bio_knows_when_0"; });
  };
  CHECK_FALSE(says(state("fresh")));
  CHECK(says(state("after_godrick")));

  // The turns a page may offer: never one told through a tie alone, and no other said to hold before it does (SP1).
  const auto held = [&](const FlagState& fs) {
    std::vector<std::string> ids;
    for (const Knowledge::LandTurn& x : k->land_turns(fs)) {
      CHECK_FALSE(x.words.empty());
      if (x.holds) ids.push_back(x.id);
    }
    return ids;
  };
  CHECK(held(FlagState{}).empty());
  CHECK(held(state("fresh")).empty());
  CHECK(held(state("after_godrick")) == std::vector<std::string>{"castle_fallen"});
  const auto all = k->land_turns(state("fresh"));
  CHECK(all.size() < k->stages().size());
  CHECK(std::none_of(all.begin(), all.end(), [](const auto& x) { return x.id == "blood_lord_fallen"; }));
}

TEST_CASE("own: what is written warns past the prompt's room for it, and speaks as it stands (PL4, PL5, PL9)") {
  // Every field within its own words, and together past their block's room.
  const auto many = [](std::size_t n, std::string_view word) {
    std::string out(word);
    for (std::size_t i = 1; i < n; ++i) out += " " + std::string(word);
    return out;
  };
  Core core;
  const std::string who = "identity = \"" + many(40, "immeasurably") + "\"\n[public]\nsummary = \"" +
                          many(60, "immeasurably") + "\"\n[voice]\ncadence = \"" + many(60, "immeasurably") +
                          "\"\ndiction = \"" + many(40, "immeasurably") + "\"\n";
  REQUIRE(core.load_content(with({own(std::string(kHead) + who)}), Realm::Eval).empty());
  REQUIRE(core.directory().find("p70100").has_value());
  const auto found = [&](std::string_view field, LayerProblem p, int item = -1) {
    const std::vector<LayerFinding>& f = core.layer_findings();
    return std::count_if(f.begin(), f.end(), [&](const LayerFinding& x) {
      return x.file == kPath && x.field == field && x.problem == p && x.item == item && !x.error;
    });
  };
  CHECK(found("identity", LayerProblem::Block2) == 1);
  CHECK(found("instructions", LayerProblem::Block4) == 1);
  for (const LayerFinding& f : core.layer_findings()) {
    if (f.problem == LayerProblem::Block2 || f.problem == LayerProblem::Block4) CHECK(f.value > f.limit);
  }
  // The wording is told of, never refused: it is the player's own text.
  REQUIRE(core.load_content(with({own(text("knows = [\"The mill is shut.\", \"They call it \\\"the drowned mill\\\".\"]\n"
                                           "subjects = [\"the reeds\", \"ask me about the lake\"]\n"))}),
                            Realm::Eval)
              .empty());
  REQUIRE(core.directory().find("p70100").has_value());
  CHECK(found("knows", LayerProblem::Quote, 1) == 1);
  CHECK(found("subjects", LayerProblem::NounPhrase, 1) == 1);
  CHECK(found("identity", LayerProblem::Block2) == 0);
}

TEST_CASE("own: it binds whoever agrees with every number of a record, after a persona and before a shipped character") {
  const std::string two = with_replaced(
      text(""), "bar = 0 }]", "bar = 0 }, { param = 70100, name_id = 1201, entity = 0, bar = 905000 }]");
  const IdentityIndex ix = IdentityIndex::build(pack_of(with({own(two)})), Realm::Eval);
  const auto b = ix.resolve(reed());
  REQUIRE(b.has_value());
  CHECK(b->character);
  CHECK(b->verified);
  CHECK_FALSE(ix.resolve(reed(70100, 56)).has_value());  // the same row at another place: not met there
  CHECK_FALSE(ix.resolve(reed(70101, 55)).has_value());
  CHECK(ix.resolve_bar(reed(70100, 0), 905000).has_value());  // behind the bar they were met with
  CHECK_FALSE(ix.resolve_bar(reed(70101, 0), 905000).has_value());
  CHECK_FALSE(ix.resolve_bar(reed(70100, 0), 905001).has_value());
  proto::Chr mount = reed();
  mount.model = kMountModel;
  CHECK_FALSE(ix.resolve(mount).has_value());
  // One of EldenNet's personas is never the player's to replace, and a shipped character is where they were met.
  const std::string kale = with_replaced(
      with_replaced(text(""), "param = 70100, name_id = 1201, entity = 55", "param = 81100, name_id = 0, entity = 0"),
      "\"p70100\"", "\"p81100\"");
  const ContentPack pack = pack_of(with({own(kale, "characters/p81100.toml")}));
  const auto k = IdentityIndex::build(pack, Realm::Eval).resolve(reed(81100, 0));
  REQUIRE(k.has_value());
  CHECK_FALSE(k->character);
}

TEST_CASE("own: a record whose row bears another name by now binds no one, and no shipped profile suffers for it") {
  IdentityIndex ix = IdentityIndex::build(pack_of(with({own(text(""))})), Realm::Eval);
  const std::vector<CheckedRow>& rows = ix.checks();
  const auto row = std::find_if(rows.begin(), rows.end(), [](const CheckedRow& r) { return r.own; });
  REQUIRE(row != rows.end());
  CHECK(*row == CheckedRow{70100, 1201, true, true});
  PackCheck c;
  c.state = PackCheck::State::Ok;
  c.own_refused = {*row};
  ix.apply(c);
  CHECK_FALSE(ix.resolve(reed()).has_value());
}

TEST_CASE("own: its allowances are its own slot's") {
  CHECK(own_slots("p70100").profile == "mine:p70100");
}

TEST_CASE("own: the editor's check runs the same load") {
  const std::vector<ContentFile> files = content_with_overrides();
  const LayerCheck good = check_layer(files, own(text("")));
  CHECK(good.ok());
  REQUIRE(good.layer.has_value());
  CHECK(good.layer->rev == 3);
  const LayerCheck bad = check_layer(files, own(text("[voice]\ncadence = \"{% x %}\"\n")));
  CHECK_FALSE(bad.ok());
  CHECK_FALSE(bad.layer.has_value());
  const LayerCheck warned = check_layer(files, own(text("[private]\npersonality = \"Gruff and mysterious.\"\n")));
  CHECK(warned.ok());
  CHECK(std::any_of(warned.findings.begin(), warned.findings.end(), [](const LayerFinding& f) {
    return f.field == "personality" && f.problem == LayerProblem::Effect && !f.error;
  }));
}

TEST_CASE("own: one load answers for every file of the player's at once") {
  const ContentFile mine = own(text(""));
  const ContentFile broken = own("nothing = 1\n", "characters/p70400.toml");
  const ContentFile layer{"layers/persona-kale.toml",
                          "schema = 1\ntarget = \"persona:kale\"\nrev = 2\ninstructions = \"Slower.\"\n",
                          ContentOrigin::Override};
  const ContentFile card{"layers/card-no_such_card.toml", "schema = 1\ntarget = \"card:no_such_card\"\nrev = 1\n",
                         ContentOrigin::Override};
  std::vector<ContentFile> files = builtin_content();
  CHECK(check_layers(files).empty());
  for (const ContentFile& f : {mine, broken, layer, card}) files.push_back(f);
  const std::map<std::string, LayerCheck> all = check_layers(files);
  REQUIRE(all.size() == 4);
  for (const ContentFile& f : {mine, broken, layer, card}) {  // each as its own check says
    CAPTURE(f.path);
    const LayerCheck alone = check_layer(files, f);
    CHECK(all.at(f.path).findings == alone.findings);
    CHECK(all.at(f.path).ok() == alone.ok());
    CHECK(all.at(f.path).layer.has_value() == alone.layer.has_value());
  }
  CHECK(all.at(mine.path).layer.has_value());
  CHECK(all.at(layer.path).layer.has_value());
  CHECK_FALSE(all.at(broken.path).ok());
}

TEST_CASE("own: the editor's list: every file of the player's, and everyone met whom no profile of ours binds") {
  stubs::StubSpeech speech;
  Core core{speech.parts()};
  const std::vector<ContentFile> files =
      with({own(text("")), own("nothing = 1\n", "characters/p70400.toml")});  // the second is refused
  REQUIRE(core.load_content(files, Realm::Eval).empty());
  const Directory& d = core.directory();
  const auto person = [](std::uint32_t param, std::uint32_t entity, std::string name, std::uint32_t bar = 0,
                         bool foe = false) {
    return MetPerson{proto::SightingRow{param, entity, 1201, bar, 5, foe}, std::move(name), std::nullopt};
  };
  // Nobody met: the player's files alone, the refused one among them.
  CHECK(own_list(files, {}, d) == std::vector<OwnListed>{{"p70100", "", {{70100, 1201, 55, 0}}, true, false, false},
                                                         {"p70400", "", {}, true, false, false}});
  std::vector<MetPerson> met = {person(70100, 55, "Reed Cutter"), person(70200, 60, "Net Mender"),
                                person(70200, 61, "Net Mender"),  person(70200, 60, "Net Mender"),
                                person(70300, 70, "Lake Horror", 905000, true),
                                person(70301, 71, "Red Hood", 0, true)};
  met[0].persona = d.find("p70100");
  REQUIRE(met[0].persona.has_value());
  std::vector<OwnListed> l = own_list(files, met, d);
  REQUIRE(l.size() == 3);  // never a great foe or an invader
  CHECK(l[0] == OwnListed{"p70100", "Reed Cutter", {{70100, 1201, 55, 0}}, true, true, false});
  CHECK(l[1] == OwnListed{"p70200", "Net Mender", {{70200, 1201, 60, 0}, {70200, 1201, 61, 0}}, false, true, false});
  CHECK(l[2].id == "p70400");
  // The same one at another place since the save: a save adds them there.
  met = {person(70100, 56, "Reed Cutter")};
  l = own_list(files, met, d);
  CHECK(l[0] == OwnListed{"p70100", "Reed Cutter", {{70100, 1201, 55, 0}, {70100, 1201, 56, 0}}, true, true, true});
  // Past eight places no more are kept.
  met.clear();
  for (std::uint32_t i = 0; i < 12; ++i) met.push_back(person(70200, 100 + i, "Net Mender"));
  CHECK(own_list(files, met, d)[1].seen.size() == kOwnSeenMax);
  // One of EldenNet's own is never offered.
  met = {person(81100, 0, "Keeper")};
  const auto ours = d.index().resolve(reed(81100, 0));
  if (ours) met[0].persona = ours->persona;
  REQUIRE(met[0].persona.has_value());
  CHECK(own_list(files, met, d).size() == 2);
}
