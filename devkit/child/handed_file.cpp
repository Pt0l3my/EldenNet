#include "handed_file.hpp"

#include <span>
#include <utility>
#include <variant>

#include "en/dk/voice_file.hpp"
#include "told.hpp"
#include "wma.hpp"

namespace en::dk::child {

using messages::Outcome;

namespace {

messages::FileTaken::Kind kind_of(VoiceFileKind kind) noexcept {
  using Kind = messages::FileTaken::Kind;
  switch (kind) {
    case VoiceFileKind::Other: break;
    case VoiceFileKind::Wav: return Kind::Wav;
    case VoiceFileKind::Mp3: return Kind::Mp3;
    case VoiceFileKind::Xwm: return Kind::Xwm;
    case VoiceFileKind::Fuz: return Kind::Fuz;
    case VoiceFileKind::Ogg: return Kind::Ogg;
  }
  return Kind::Other;
}

}  // namespace

messages::Answer HandedFile::reply(const messages::File& question) {
  static_assert(kMostVoiceFile == messages::kMostFile && kVoiceFileRate == messages::kFileRate &&
                kVoiceFileRate * kMostVoiceFileSeconds == messages::kMostFileSamples &&
                kMostRateRead <= messages::kMostRate);
  if (question.from == 0) {
    file_.clear(), sound_ = {};
    total_ = question.total;
  } else if (question.total != total_ || question.from != file_.size()) {
    file_ = {}, total_ = 0;
    return messages::Fault{question.id, Outcome::Malformed};
  }
  file_ += question.bytes;
  messages::FileTaken out{.id = question.id};
  if (file_.size() < total_) return out;
  const std::string file = std::exchange(file_, {});
  total_ = 0;
  static_assert(kLeastRateRead == messages::kLeastFileRate && kMostRateRead == messages::kMostRate &&
                kMostChannelsRead == messages::kMostFileChannels);
  VoiceFile read = read_voice_file(std::as_bytes(std::span(file)), decode_wma);
  out.whole = true;
  out.kind = kind_of(read.kind);
  out.why = read.fault ? word(read.fault->kind) : Outcome::Ok;
  if (read.rate <= messages::kMostRate) out.rate = read.rate;
  if (read.channels <= 0xff) out.channels = read.channels;
  sound_ = std::move(read.samples);
  out.total = static_cast<std::uint32_t>(sound_.size());
  out.longer = read.longer;
  return out;
}

messages::Answer HandedFile::reply(const messages::FileSound& question) const {
  messages::SoundFound out;
  out.id = question.id;
  if (sound_.empty()) return out;
  out.rate = kVoiceFileRate, out.total = static_cast<std::uint32_t>(sound_.size());
  out.sound = some_of(sound_, question.from);
  return out;
}

std::optional<messages::Answer> HandedFile::answer(const messages::Question& question) {
  try {
    if (const auto* file = std::get_if<messages::File>(&question)) return reply(*file);
    if (const auto* sound = std::get_if<messages::FileSound>(&question)) return reply(*sound);
    return std::nullopt;
  } catch (...) {
    return messages::Fault{messages::id_of(question), Outcome::Failed};
  }
}

}  // namespace en::dk::child
