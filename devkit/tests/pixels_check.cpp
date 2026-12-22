// The devkit's packed pixels for tests/pixels_check.py: blocks of the format named, from standard input, each as 16
// pixels of red, green, blue and alpha on standard output.
#include <array>
#include <cstdio>
#include <span>
#include <string_view>

#include "en/dk/pixels.hpp"

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const bool bc1 = std::string_view(argv[1]) == "bc1";
  std::array<std::byte, 16> block{};
  en::dk::BlockPixels out{};
  while (std::fread(block.data(), bc1 ? 8 : 16, 1, stdin) == 1) {
    if (bc1) {
      en::dk::read_bc1(std::span(block).first<8>(), out);
    } else {
      en::dk::read_bc7(block, out);
    }
    if (std::fwrite(out.data(), out.size(), 1, stdout) != 1) return 1;
  }
  return 0;
}
