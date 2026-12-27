// The trials' side of the reader (O268; docs/ops/spikes/2026-12-25-first-writes.md §6): only in the eldennet.dll of the
// package of the trials (EN_TRIAL). It hands what the reader saw to the plan of the job (en-trial's Director) and the
// plan's asks to eldennet-trial.dll, which alone writes and looks at each place again before it does. Counts and
// times go to the report; no address, no handle and no number of a line does.
#pragma once

#include <cstdint>
#include <mutex>
#include <vector>

#include "en/gal/backend.hpp"
#include "en/gal/job_file.hpp"
#include "en/gal/lodestar.hpp"
#include "en/trial/director.hpp"

namespace eldennet {

class Trials final : private en::trial::Hands, private en::trial::Rows {
 public:
  Trials(const en::trial::Api& api, const en::gal::job::JobFile& job);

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

  // T1: once the reader's thread is parked, and for the report.
  void leave() noexcept;
  [[nodiscard]] en::gal::lodestar::TrialsFound found() const;

 private:
  std::int32_t open(const en::trial::Ask& ask) noexcept override { return api_.open(&ask); }
  void close(std::int32_t id) noexcept override { api_.close(id); }
  void close_all() noexcept override { api_.close_all(); }
  bool row(std::uint32_t id, en::trial::RowPlace& out) noexcept override;
  bool last(en::trial::RowPlace& out) noexcept override;
  void tell(en::gal::lodestar::TrialsFound& out) const;
  [[nodiscard]] bool row_stands() const noexcept;  // a number of a row is ours in the game now, by the file's own look

  const en::trial::Api& api_;
  std::vector<en::trial::Span> spans_;
  en::trial::Director director_;
  const en::proto::GameThread* gt_ = nullptr;  // of the look under way
  en::gal::ErBackend* backend_ = nullptr;
  std::uint32_t looks_ = 0;
  std::uint32_t sheet_ = 0;       // TrialsFound's word for the sheet of lines; 0 where no step needs it
  std::int32_t hp_ = 0;           // the Tarnished's health at the look before
  std::uint32_t marks_ = 0;
  std::uint64_t chosen_ = 0;      // whom the game offered to talk with, for as long as the press lasts
  mutable std::mutex mutex_;      // the reader's thread only ever tries it
  en::gal::lodestar::TrialsFound mine_, shared_;
};

}  // namespace eldennet
