#pragma once
// Work shared by threads, until it is done or the time is up.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <functional>
#include <new>
#include <thread>
#include <vector>

namespace en::dk::cmd {

// Runs `one(i, part)` for 0 to count, shared by the threads, until the time is up; answers how many were begun, and
// adds the threads' parts together. A file that finds no memory left is counted by `full`.
template <class Part, class One, class Full, class Join>
std::size_t share(std::size_t count, unsigned threads, std::chrono::steady_clock::time_point deadline, const One& one,
                  const Full& full, const Join& join) {
  std::atomic<std::size_t> next{0};
  std::vector<Part> parts(std::max(1u, threads));
  const auto work = [&](Part& part) {
    for (;;) {
      if (std::chrono::steady_clock::now() >= deadline) return;
      const std::size_t i = next.fetch_add(1);
      if (i >= count) return;
      try {
        one(i, part);
      } catch (const std::bad_alloc&) {
        full(part);
      }
    }
  };
  std::vector<std::thread> running;
  for (std::size_t i = 1; i < parts.size(); ++i) running.emplace_back(work, std::ref(parts[i]));
  work(parts[0]);
  for (std::thread& t : running) t.join();
  for (Part& part : parts) join(part);
  return std::min(next.load(), count);
}

}  // namespace en::dk::cmd
