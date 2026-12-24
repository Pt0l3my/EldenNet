// What check.py must find, and what it must leave alone (test_check.py). Never built.
#include <string>
#include <string_view>
#include <vector>

struct Person {
  std::string name;
  std::string at(int) const { return name; }
  const std::string& kept() const { return name; }
};
struct Context {
  std::string_view name;
};

std::size_t member(const Person& p) { Context c; c.name = p.at(1); return c.name.size(); }                  // found
std::size_t local(const Person& p) { std::string_view v; v = p.at(1); return v.size(); }                   // found
std::size_t either(const Person& p, bool b) { std::string_view v; v = b ? std::string_view(p.at(1)) : std::string_view(); return v.size(); }  // found
std::size_t listed(const Person& p) { std::vector<std::string_view> l; l.push_back(p.at(1)); return l.size(); }  // found
std::size_t kept(const Person& p) { std::string_view v; v = p.kept(); return v.size(); }
std::size_t copied(const Person& p) { std::vector<std::string> l; l.push_back(p.at(1)); return l.size(); }
