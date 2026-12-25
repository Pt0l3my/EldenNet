// The next speaker (NPC §9.2; ARCH §11.8; O97): the decision call's options and messages.
#include "en/core/next_speaker.hpp"

#include <exception>
#include <map>
#include <memory>

#include <nlohmann/json.hpp>

#include "en/prompt/environment.hpp"
#include "en/prompt/messages.hpp"

namespace en::core {

namespace {

using nlohmann::json;

std::vector<proto::Message> render(const NextSpeakerInput& in, std::span<const ContentFile> files) {
  std::map<std::string, std::string> mine;
  for (const ContentFile& f : files) {
    if (f.path.rfind("prompts/decisions/", 0) == 0) mine[f.path] = f.text;
  }
  if (!mine.contains(std::string(kNextSpeakerTemplate))) return {};
  json speakers = json::array();
  for (const NextSpeaker& s : in.speakers) {
    speakers.push_back({{"label", s.label},
                        {"summary", s.summary.empty() ? std::string("(no summary)") : s.summary},
                        {"stirs", s.stirs},
                        {"has_stirs", !s.stirs.empty()}});
  }
  json others = json::array();
  for (const NextSpeaker& o : in.others) {
    others.push_back({{"label", o.label}, {"summary", o.summary.empty() ? std::string("(no summary)") : o.summary}});
  }
  json options = json::array();
  json keys = json::array();
  for (const NextSpeakerPair& p : in.pairs) {
    options.push_back({{"key", p.key}, {"text", pair_text(p)}});
    keys.push_back(p.key);
  }
  options.push_back({{"key", kSilenceKey}, {"text", "no one speaks up"}});
  keys.push_back(kSilenceKey);
  const json context = {{"moment", in.moment}, {"speakers", speakers}, {"others", others},
                        {"has_others", !in.others.empty()}, {"options", options}, {"keys", keys}};
  try {
    const prompt::Environment env(std::make_shared<const prompt::MemorySource>(std::move(mine)));
    std::vector<proto::Message> out;
    for (const prompt::Message& m : env.render(std::string(kNextSpeakerTemplate), context)) {
      proto::Message msg;
      msg.role = m.role == prompt::Role::system ? proto::Role::System : proto::Role::User;
      for (const prompt::Part& p : m.parts) msg.parts.push_back(proto::Part{p.text, p.cache});
      proto::normalise(msg);
      out.push_back(std::move(msg));
    }
    return out;
  } catch (const std::exception&) {
    return {};  // the built-in layout: the call still goes, with the same records
  }
}

}  // namespace

std::string pair_text(const NextSpeakerPair& p) {
  return p.speaker + ", to " + (p.to.empty() ? std::string("no one") : p.to);
}

proto::DecisionCall next_speaker_call(const NextSpeakerInput& in, std::span<const ContentFile> files) {
  proto::DecisionCall call;
  call.task = std::string(kNextSpeakerTask);
  call.kind = proto::DecisionKind::Choice;
  call.question = std::string(kNextSpeakerQuestion);
  call.state.push_back(proto::DecisionRecord{"the moment", in.moment});
  for (const NextSpeaker& s : in.speakers) {
    std::string text = s.summary.empty() ? std::string("(no summary)") : s.summary;
    if (!s.stirs.empty()) {
      text += " Stirred by: ";
      for (std::size_t i = 0; i < s.stirs.size(); ++i) text += (i == 0 ? "" : "; ") + s.stirs[i];
      text += ".";
    }
    call.state.push_back(proto::DecisionRecord{s.label, std::move(text)});
  }
  for (const NextSpeaker& o : in.others) {
    call.state.push_back(proto::DecisionRecord{o.label, o.summary.empty() ? std::string("(no summary)") : o.summary});
  }
  for (const NextSpeakerPair& p : in.pairs) call.options.push_back(proto::DecisionOption{p.key, pair_text(p)});
  call.options.push_back(proto::DecisionOption{std::string(kSilenceKey), "no one speaks up"});
  call.rule = in.rule;
  call.messages = render(in, files);
  return call;
}

}  // namespace en::core
