// The trials' side of the reader (O268; docs/ops/spikes/2026-12-25-first-writes.md §6): only in the eldennet.dll of the
// package of the trials (EN_TRIAL). It hands what the reader saw to the plan of the job (en-trial's Director) and the
// plan's asks to eldennet-trial.dll, which alone writes and looks at each place again before it does. Counts and
// times go to the report; no address, no handle and no number of a line does.
//
// Where a step wants a silent sound of the game's own, the devkit's reader is asked for it, once. T1 starts the process
// when the sheet of lines is proved, and asks when the reader's thread knows whose voice, from the first line learned;
// the answer goes to the plan at the next look. Its numbers stand in memory alone.
#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "en/gal/backend.hpp"
#include "en/gal/job_file.hpp"
#include "en/gal/lodestar.hpp"
#include "en/shell/silent_ask.hpp"
#include "en/trial/director.hpp"
#include "reader_process.hpp"

namespace eldennet {

class Trials final : private en::trial::Hands, private en::trial::Rows {
 public:
  // `reader`: the full path of the devkit's reader; `game`: of the player's game.
  Trials(const en::trial::Api& api, const en::gal::job::JobFile& job, std::wstring reader, std::string game);

  struct Look {
    std::uint32_t marks = 0, since_mark_ms = 0;
    bool busy = false;  // the page for quitting, or a great foe's bar
    std::uint64_t now_us = 0;
  };
  // The reader's thread, a frame of the world read a moment ago.
  void look(const en::proto::GameThread& gt, en::gal::ErBackend& backend,
            const en::gal::ErBackend::WorldAlone& alone, const Look& look) noexcept;

  // The same thread, at each of its steps: the line spoken now, where a step of the job listens to a talk.
  void hear(const en::proto::GameThread& gt, en::gal::ErBackend& backend, std::uint32_t marks, std::uint64_t now_us) noexcept;

  // T1, about twice a second: the asking for a silent sound. True once, when it has come to its end; `silence` has what
  // may be said of it.
  bool ask(std::uint64_t now_ms);
  struct Silence {
    std::string_view how, why;  // found, none or failed, and why it failed
    std::uint32_t starts = 0, told = 0;
    std::uint64_t open_ms = 0, took_ms = 0, most_kb = 0, cpu_ms = 0;
  };
  [[nodiscard]] Silence silence() const noexcept;
  // The same thread: true once, when the tester's key has been struck. Nothing is changed any more from then on.
  bool struck() noexcept;

  // T1: once the reader's thread is parked, and for the report.
  void leave() noexcept;
  [[nodiscard]] en::gal::lodestar::TrialsFound found() const;

 private:
  std::int32_t open(const en::trial::Ask& ask) noexcept override { return api_.open(&ask); }
  void close(std::int32_t id) noexcept override { api_.close(id); }
  void close_all() noexcept override { api_.close_all(); }
  bool row(std::uint32_t id, en::trial::RowPlace& out) noexcept override;
  bool last(en::trial::RowPlace& out) noexcept override;
  bool give(const en::trial::Mutes& mutes) noexcept override { return api_.give(mutes.longest, mutes.shorter) == 1; }
  std::int32_t turn(const en::trial::TurnAsk& ask) noexcept override { return api_.turn(&ask); }
  void turn_aim(float to) noexcept override { api_.turn_aim(to); }
  void turn_back(bool now) noexcept override { api_.turn_back(now ? 1u : 0u); }
  bool turn_open() noexcept override { return api_.turn_open() != 0; }
  std::int32_t switch_off(const en::trial::SwitchAsk& ask) noexcept override { return api_.switch_off(&ask); }
  void switch_back() noexcept override { api_.switch_back(); }
  bool switch_open() noexcept override { return api_.switch_open() != 0; }
  void hand_sounds() noexcept;
  void tell(en::gal::lodestar::TrialsFound& out) const;
  [[nodiscard]] bool row_stands() const noexcept;  // a number of a row is ours in the game now, by the file's own look

  const en::trial::Api& api_;
  std::vector<en::trial::Span> spans_;
  bool turns_ = false;  // a step turns somebody: how they stand is read too
  bool switches_ = false;  // a step puts the compass away: where its switch stands is read
  en::trial::Director director_;
  const en::proto::GameThread* gt_ = nullptr;  // of the look under way
  en::gal::ErBackend* backend_ = nullptr;
  std::uint32_t looks_ = 0;
  std::uint32_t sheet_ = 0;       // TrialsFound's word for the sheet of lines; 0 where no step needs it
  std::array<std::uint32_t, 5> sound_{};  // and its words for the silent sounds
  std::atomic<bool> begin_{false};        // the reader's thread to T1: the reader may be started
  std::atomic<std::uint32_t> voice_{0};   // the same: a voice's number of the person who speaks
  std::atomic<bool> answered_{false};     // T1 to the reader's thread: ask_ is over, and nobody changes it any more
  ReaderPipe pipe_;               // T1's, as ask_ is until then
  en::shell::SilentAsk ask_;
  ReaderPipe::Use use_;
  bool struck_ = false;           // T1's: the tester's key was told of
  std::int32_t hp_ = 0;           // the Tarnished's health at the look before
  std::uint32_t marks_ = 0;
  std::uint64_t chosen_ = 0;      // whom the game offered to talk with, for as long as the press lasts
  std::uint64_t chosen_at_ = 0;   // where they stood on the list of who is near, and when they last did
  std::uint64_t chosen_us_ = 0;
  float chosen_m_ = -1.0f;        // and how far off, by that list, and when it last said so
  std::uint64_t chosen_m_us_ = 0;
  std::optional<std::uint64_t> hand_us_;  // and when the game last offered a talk with them
  mutable std::mutex mutex_;      // the reader's thread only ever tries it
  en::gal::lodestar::TrialsFound mine_, shared_;
};

}  // namespace eldennet
