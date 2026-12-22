// The RSA public operation for tests/power_check.py: each line of standard input is a modulus, an exponent and a number,
// in hexadecimal; the answer is number^exponent mod modulus, or "refused".
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#include "en/dk/rsa.hpp"

namespace {

std::vector<std::byte> bytes_of(const std::string& hex) {
  std::vector<std::byte> out(hex.size() / 2);
  for (std::size_t i = 0; i < out.size(); ++i) {
    out[i] = static_cast<std::byte>(std::stoul(hex.substr(2 * i, 2), nullptr, 16));
  }
  return out;
}

}  // namespace

int main() {
  std::string modulus, exponent, number;
  while (std::cin >> modulus >> exponent >> number) {
    const auto key = en::dk::PublicKey::make(bytes_of(modulus), bytes_of(exponent));
    std::vector<std::byte> out(modulus.size() / 2);
    if (!key || !key->open(bytes_of(number), out)) {
      std::puts("refused");
      continue;
    }
    for (const std::byte b : out) std::printf("%02x", std::to_integer<unsigned>(b));
    std::puts("");
  }
  return 0;
}
