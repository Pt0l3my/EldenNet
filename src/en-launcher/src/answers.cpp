// What the tester says of each step (answers.hpp).
#include "en/launcher/answers.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>

namespace en::launcher {

const char* to_string(Answer a) noexcept {
  switch (a) {
    case Answer::AsExpected:
      return "expected";
    case Answer::Wrong:
      return "wrong";
    case Answer::Skipped:
      return "skipped";
    case Answer::None:
      break;
  }
  return "none";
}

namespace {

// How two of a step's lines begin (steps_tasks).
constexpr std::string_view kWhereHead = "Where: ";
constexpr std::string_view kAboutHead = "About ";

std::string line_of(const nlohmann::ordered_json& j) {
  // A title is printable ASCII by the file's reader; whatever else came would be replaced, never thrown at.
  return j.dump(-1, ' ', true, nlohmann::ordered_json::error_handler_t::replace) + "\n";
}

}  // namespace

std::string answers_begin_line(std::string_view id, std::size_t steps, std::uint64_t ms, const ListStart& start) {
  nlohmann::ordered_json j{{"schema", 1}, {"list", std::string(id)}, {"steps", steps}, {"t", ms}};
  if (!start.sum.empty()) {
    j["sum"] = start.sum;
    j["before"] = nlohmann::ordered_json::array();
    for (const Answer a : start.before) j["before"].push_back(to_string(a));
  }
  return line_of(j);
}

std::vector<Answer> answers_so_far(std::string_view text, std::string_view sum, std::size_t steps) {
  std::vector<Answer> out;
  const auto take = [&](const nlohmann::json& word) {
    for (const Answer a : {Answer::None, Answer::AsExpected, Answer::Wrong, Answer::Skipped}) {
      if (word.is_string() && word.get_ref<const std::string&>() == to_string(a)) {
        out.push_back(a);
        return true;
      }
    }
    return false;
  };
  for (bool first = true; !text.empty(); first = false) {
    const std::string_view line = text.substr(0, text.find('\n'));
    text.remove_prefix(std::min(text.size(), line.size() + 1));
    const nlohmann::json j = nlohmann::json::parse(line, nullptr, false);
    if (!j.is_object()) {
      if (first) return {};
      break;  // the crash cut this line short: what stands before it holds
    }
    if (first) {
      const auto s = j.find("sum"), before = j.find("before");
      if (s == j.end() || !s->is_string() || s->get_ref<const std::string&>() != sum || before == j.end() ||
          !before->is_array()) {
        return {};
      }
      for (const nlohmann::json& word : *before) {
        if (!take(word)) return {};
      }
      continue;
    }
    const auto n = j.find("step"), answer = j.find("answer");
    if (n == j.end()) continue;  // the start's end
    if (!n->is_number_unsigned() || n->get<std::uint64_t>() != out.size() + 1) break;
    if (answer == j.end() || !take(*answer)) break;
  }
  if (out.size() >= steps) out.clear();
  return out;
}

std::string answer_line(const TaskRow& row, std::size_t n, std::size_t of, std::string_view by, std::uint64_t ms,
                        std::string_view save) {
  nlohmann::json line = {{"step", n},
                         {"of", of},
                         {"title", row.title},
                         {"answer", to_string(row.answer)},
                         {"by", std::string(by)},
                         {"t", ms},
                         {"took_s", row.elapsed_s}};
  if (!save.empty()) line["save"] = std::string(save);
  return line_of(line);
}

std::string answers_end_line(std::size_t done, std::size_t of, bool crashed, std::uint64_t ms) {
  return line_of({{"end", crashed ? "crash" : "closed"}, {"done", done}, {"of", of}, {"t", ms}});
}

bool at_end(const std::vector<TaskRow>& rows) {
  for (const TaskRow& r : rows) {
    if (r.state == TaskState::Now) return r.kind == TaskKind::End;
  }
  return !rows.empty() && rows.back().state == TaskState::Done;
}

std::vector<MoreButton> more_buttons(const MoreKeys& keys, const std::vector<TaskRow>& rows) {
  std::vector<MoreButton> out;
  const bool asks = std::ranges::any_of(
      rows, [](const TaskRow& r) { return r.state == TaskState::Now && r.kind == TaskKind::Do; });
  if (keys.answers && asks) {
    out.push_back({More::Wrong, !keys.wrong_key ? "Went wrong" : keys.wrong_end ? "Went wrong (End)" : "Went wrong (F10)"});
    out.push_back({More::Skip, keys.skip_key ? "Skip (F8)" : "Skip"});
  }
  if (keys.picture) out.push_back({More::Picture, keys.picture_key ? "Picture (F9)" : "Picture"});
  if (keys.packs && !keys.pack_asked && at_end(rows)) {
    out.push_back({More::Pack, keys.pack_key ? "Pack for sending (F7)" : "Pack for sending"});
  }
  return out;
}

std::string panel_title(const std::vector<TaskRow>& rows) {
  if (rows.size() == 1 && rows[0].kind == TaskKind::End) return "EldenNet: the steps";  // unread_list
  for (std::size_t i = 0; i < rows.size(); ++i) {
    if (rows[i].state == TaskState::Now) {
      return "EldenNet: step " + std::to_string(i + 1) + " of " + std::to_string(rows.size());
    }
  }
  const bool done = !rows.empty() && rows.back().state == TaskState::Done;
  return done ? "EldenNet: every step is done" : "EldenNet: the steps";
}

std::string row_text(const TaskRow& row) {
  switch (row.state) {
    case TaskState::Now:
      return row.detail;
    case TaskState::Later:
      return {};
    case TaskState::Done:
      break;
  }
  std::string said = row.answer == Answer::Wrong ? "Went wrong." : row.answer == Answer::Skipped ? "Skipped." : "";
  if (row.answer == Answer::Skipped) return said;  // what a skipped step gathered is nobody's question
  const std::string gathered = gathered_text(row);
  if (!said.empty() && !gathered.empty()) said += ' ';
  return said + gathered;
}

proto::steps::View steps_view(const std::vector<TaskRow>& rows, std::string_view footer, bool pause,
                              const MoreKeys& more, std::string note) {
  namespace st = proto::steps;
  st::View v;
  if (!pause || rows.empty()) return v;
  v.heading = panel_title(rows);
  v.foot = footer;
  v.note = std::move(note);
  bool theirs = false;
  for (const TaskRow& r : rows) {
    st::Row row{r.title, timer_text(r), st::Sign::Later, {}};
    if (r.state == TaskState::Done) {
      row.sign = r.answer == Answer::Wrong     ? st::Sign::Wrong
                 : r.answer == Answer::Skipped ? st::Sign::Skipped
                                               : st::Sign::Done;
      if (r.answer != Answer::Skipped) row.said = gathered_text(r);
    } else if (r.state == TaskState::Now) {
      row.sign = st::Sign::Now;
      theirs = r.kind == TaskKind::Do;
      if (theirs) v.keys.push_back((r.button.empty() ? std::string("Done") : r.button) + ": Pause");
      // Where the step is and how long it takes are read before the menu is opened (steps_tasks writes the lines).
      std::string_view rest = r.detail;
      while (!rest.empty()) {
        const std::string_view line = rest.substr(0, rest.find('\n'));
        rest.remove_prefix(std::min(rest.size(), line.size() + 1));
        if (line.empty()) continue;
        v.words.emplace_back(line);
        if (line.starts_with(kWhereHead) || line.starts_with(kAboutHead)) continue;
        if (!v.brief.empty()) v.brief += ' ';
        v.brief += line;
      }
    }
    v.rows.push_back(std::move(row));
  }
  if (theirs && more.wrong_key) v.keys.emplace_back(more.wrong_end ? "Went wrong: End" : "Went wrong: F10");
  if (theirs && more.skip_key) v.keys.emplace_back("Skip: F8");
  if (more.picture && more.picture_key) v.keys.emplace_back("Picture: F9");
  if (more.packs && more.pack_key && at_end(rows)) {
    if (!more.pack_asked) v.keys.emplace_back("Pack your files for sending: F7");
  } else if (more.move_key) {
    v.keys.emplace_back("Move this list: F7");
  }
  return v;
}

std::vector<AnswerHook> parse_answer_hook(std::string_view text) {
  std::vector<AnswerHook> out;
  while (!text.empty()) {
    const std::string_view part = text.substr(0, text.find('|'));
    text.remove_prefix(std::min(text.size(), part.size() + 1));
    const std::size_t eq = part.find('=');
    if (eq == 0 || eq == std::string_view::npos || eq > 2) return {};
    AnswerHook h;
    for (const char c : part.substr(0, eq)) {
      if (c < '0' || c > '9') return {};
      h.step = h.step * 10 + static_cast<std::size_t>(c - '0');
    }
    const std::string_view what = part.substr(eq + 1);
    if (h.step == 0) return {};
    if (what == "wrong") {
      h.what = More::Wrong;
    } else if (what == "skip") {
      h.what = More::Skip;
    } else if (what == "picture") {
      h.what = More::Picture;
    } else if (what == "pack") {
      h.what = More::Pack;
    } else {
      return {};
    }
    out.push_back(h);
  }
  return out;
}

en::gal::job::StepsFile unread_list() {
  en::gal::job::StepsFile file;
  file.end_title = "The list of steps can't be read";
  file.end_detail =
      "The file steps.toml beside the launcher has a fault, so no steps are shown. The game runs as usual: play as you "
      "like, and say so when you send your logs. This panel closes by itself.";
  return file;
}

std::vector<Task> steps_tasks(const en::gal::job::StepsFile& file) {
  std::vector<Task> out;
  for (const en::gal::job::PlayStep& s : file.steps) {
    std::string text;
    const auto add = [&](std::string line) {
      if (!text.empty()) text += '\n';
      text += line;
    };
    if (!s.where.empty()) add(std::string(kWhereHead) + s.where);
    if (!s.task.empty()) add(s.task);
    if (!s.should.empty()) add("What should happen: " + s.should);
    if (s.minutes != 0) add(std::string(kAboutHead) + std::to_string(s.minutes) + (s.minutes == 1 ? " minute." : " minutes."));
    Task t;
    t.kind = s.wait_s != 0 ? TaskKind::Wait : TaskKind::Do;
    t.title = s.title;
    t.detail = std::move(text);
    t.seconds = s.wait_s;
    t.mark = s.wait_s == 0;
    if (s.wait_s == 0) t.button = s.button.empty() ? std::string("As expected") : s.button;
    out.push_back(std::move(t));
  }
  Task end;
  end.kind = TaskKind::End;
  end.title = file.end_title.empty() ? std::string("That was all") : file.end_title;
  end.detail = file.end_detail.empty() ? std::string("Thank you. F7: your logs, notes and pictures will be packed into "
                                                     "one file for sending, once the game has closed. Play on as you like, or quit "
                                                     "the game. This panel closes by itself in a minute.")
                                       : file.end_detail;
  out.push_back(std::move(end));
  return out;
}

}  // namespace en::launcher
