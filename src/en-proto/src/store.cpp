// The store's messages' words (store.hpp).
#include "en/proto/store.hpp"

namespace en::proto {

const char* to_string(How h) noexcept {
  switch (h) {
    case How::Direct:
      return "direct";
    case How::Overheard:
      return "overheard";
    case How::Witnessed:
      return "witnessed";
  }
  return "?";
}

std::optional<How> how_from(std::string_view word) noexcept {
  if (word == "direct") return How::Direct;
  if (word == "overheard") return How::Overheard;
  if (word == "witnessed") return How::Witnessed;
  return std::nullopt;
}

const char* to_string(JobKind k) noexcept { return k == JobKind::Lived ? "lived" : "journal"; }

const char* to_string(JobCause c) noexcept {
  switch (c) {
    case JobCause::None:
      return "";
    case JobCause::Conversation:
      return "conversation";
    case JobCause::Exchange:
      return "exchange";
    case JobCause::Witness:
      return "witness";
  }
  return "";
}

const char* to_string(JobState s) noexcept {
  switch (s) {
    case JobState::Queued:
      return "queued";
    case JobState::Running:
      return "running";
    case JobState::Deferred:
      return "deferred";
    case JobState::Parked:
      return "parked";
    case JobState::Done:
      return "done";
  }
  return "?";
}

const char* db::to_string(SavedCharacter::State s) noexcept {
  switch (s) {
    case SavedCharacter::State::Ready:
      return "ready";
    case SavedCharacter::State::Older:
      return "older";
    case SavedCharacter::State::Newer:
      return "newer";
    case SavedCharacter::State::Damaged:
      return "damaged";
  }
  return "?";
}

const char* db::to_string(Fault f) noexcept {
  switch (f) {
    case Fault::Busy:
      return "busy";
    case Fault::Full:
      return "full";
    case Fault::IoErr:
      return "ioerr";
    case Fault::Corrupt:
      return "corrupt";
    case Fault::NotADb:
      return "notadb";
    case Fault::Constraint:
      return "constraint";
    case Fault::TooNew:
      return "too_new";
    case Fault::NotOpen:
      return "not_open";
    case Fault::Invalid:
      return "invalid";
    case Fault::Reading:
      return "reading";
    case Fault::Backup:
      return "backup";
    case Fault::Other:
      return "other";
  }
  return "?";
}

const char* db::to_string(RollbackItem::Kind k) noexcept {
  switch (k) {
    case RollbackItem::Kind::Turn:
      return "turn";
    case RollbackItem::Kind::Addressed:
      return "addressed";
    case RollbackItem::Kind::Witnessed:
      return "witnessed";
    case RollbackItem::Kind::Memory:
      return "memory";
    case RollbackItem::Kind::Stage:
      return "stage";
    case RollbackItem::Kind::Journey:
      return "journey";
  }
  return "?";
}

bool db::is_item(std::string_view item) noexcept {
  return item == kTalkItem || item_words_max(item) != 0;
}

std::size_t db::item_words_max(std::string_view item) noexcept {
  if (item == kSummaryItem) return 900;
  if (item == kNameItem) return 32;
  if (item == kFeelingItem || item == "s" || item == "m") return 200;
  if (item.size() < 2 || item.size() > 11 || std::string_view("ktal").find(item.front()) == std::string_view::npos) {
    return 0;
  }
  for (const char c : item.substr(1)) {
    if (c < '0' || c > '9') return 0;
  }
  return 200;
}

bool DbRequest::speech() const noexcept {
  if (std::holds_alternative<db::AppendPage>(op)) return true;
  if (const auto* a = std::get_if<db::Append>(&op)) return a->event.kind == "PlayerSaid" || a->event.kind == "NpcSaid";
  return false;
}

}  // namespace en::proto
