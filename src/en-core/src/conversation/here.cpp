#include "en/core/here.hpp"

#include <algorithm>
#include <array>

#include "en/core/heard.hpp"

namespace en::core {

std::string time_word(const proto::Clock& c) {
  if (c.h >= 5 && c.h < 8) return "at dawn";
  if (c.h >= 8 && c.h < 17) return "by day";
  if (c.h >= 17 && c.h < 20) return "at dusk";
  return "at night";
}

std::string_view wound_word(const proto::Meter& hp) noexcept {
  if (hp.max == 0) return "unhurt";
  const double share = static_cast<double>(std::min(hp.cur, hp.max)) / static_cast<double>(hp.max);
  return share >= 0.75 ? "unhurt" : share >= 0.5 ? "bloodied" : share >= 0.25 ? "badly hurt" : "barely standing";
}

std::string_view spoken_piece(std::string_view name) noexcept {
  if (!name.ends_with(')')) return name;
  const std::size_t open = name.rfind('(');
  if (open == std::string_view::npos || open == 0) return name;
  std::string_view bare = name.substr(0, open);
  while (bare.ends_with(' ')) bare.remove_suffix(1);
  return bare.empty() ? name : bare;
}

std::string tarnished_look(const TarnishedLook& t) {
  std::string out;
  const auto add = [&](std::string_view part) {
    if (!out.empty()) out += ", ";
    out += part;
  };
  if (t.body != proto::BodyType::Unknown) add(t.body == proto::BodyType::A ? "he" : "she");
  if (!t.seen) return out;
  if (!t.worn.empty()) add("in " + std::string(spoken_piece(t.worn)));
  if (!t.held.empty()) add("carrying " + std::string(spoken_piece(t.held)));
  const std::string_view wounds = wound_word(t.hp);
  if (t.hp.max != 0 && (!out.empty() || wounds != "unhurt")) add(wounds);
  return out;
}

std::string look_before(const TarnishedLook& now, std::string_view worn_then, std::string_view held_then) {
  if (!now.seen) return {};
  const auto other = [](std::string_view is, std::string_view was) {
    return !is.empty() && !was.empty() && spoken_piece(is) != spoken_piece(was);
  };
  std::string out;
  if (other(now.worn, worn_then)) out = "in other armour";
  if (other(now.held, held_then)) out += out.empty() ? "carrying another weapon" : ", carrying another weapon";
  return out;
}

namespace {

// A count in words, as one would say how many stand there.
std::string count_word(std::size_t n) {
  constexpr std::array<std::string_view, 7> kWords = {"no", "one", "two", "three", "four", "five", "six"};
  return n < kWords.size() ? std::string(kWords[n]) : std::string("many");
}

// A card's label for more than one: ours are few and plain English ("castle soldier", "ragged watchman").
std::string many_of(std::string label) {
  const auto ends = [&](std::string_view e) { return label.ends_with(e); };
  if (ends("man")) return label.replace(label.size() - 2, 1, "e");
  if (ends("lf")) return label.replace(label.size() - 1, 1, "ves");
  if (ends("s") || ends("x") || ends("ch") || ends("sh")) return label + "es";
  const bool vowel = label.size() > 1 && std::string_view("aeiou").find(label[label.size() - 2]) != std::string_view::npos;
  if (ends("y") && !vowel) return label.replace(label.size() - 1, 1, "ies");
  return label + "s";
}

}  // namespace

void name_kind(NearOne& n, std::string_view brief) {
  if (brief.empty() && n.spirit) {
    brief = "a summoned spirit";
    n.spirit = false;  // said by the name itself
  }
  n.card = false;
  for (const std::string_view article : {"a ", "an "}) {
    if (!brief.starts_with(article)) continue;
    brief.remove_prefix(article.size());
    n.card = true;
    break;
  }
  n.name = brief;
}

std::vector<std::string> near_words(std::vector<NearOne> near) {
  std::erase_if(near, [](const NearOne& n) { return n.name.empty(); });
  std::stable_sort(near.begin(), near.end(), [](const NearOne& a, const NearOne& b) {
    return a.dead != b.dead ? b.dead : a.dist_m < b.dist_m;
  });
  struct Group {
    const NearOne* first = nullptr;
    std::size_t n = 0;
  };
  std::vector<Group> groups;
  for (const NearOne& n : near) {
    const auto same = std::find_if(groups.begin(), groups.end(), [&](const Group& g) {
      return n.card && g.first->card && g.first->name == n.name && g.first->dead == n.dead &&
             g.first->fights == n.fights && g.first->foe == n.foe && g.first->spirit == n.spirit;
    });
    if (same != groups.end()) {
      ++same->n;
    } else {
      groups.push_back({&n, 1});
    }
  }
  if (groups.size() > kSceneOthers) groups.resize(kSceneOthers);
  std::vector<std::string> out;
  for (const Group& g : groups) {
    std::string one = card_named(g.first->name);  // "a castle soldier"
    std::string line = !g.first->card ? g.first->name
                       : g.n == 1     ? one
                                      : count_word(g.n) + " " + many_of(one.substr(one.find(' ') + 1));
    if (g.first->dead) {
      line += ", dead";
    } else if (g.first->fights) {
      line += ", fighting the Tarnished";
    } else if (g.first->spirit) {
      line += g.n == 1 ? ", a summoned spirit" : ", summoned spirits";
    } else if (g.first->foe) {
      line += ", hostile to the Tarnished";
    }
    out.push_back(std::move(line));
  }
  return out;
}

}  // namespace en::core
