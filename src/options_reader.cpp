#include "options_reader.h"

#include <sys/stat.h>

#include <charconv>
#include <fstream>
#include <sstream>

namespace ts {
namespace {
constexpr std::string_view kSprintKey = "keyboard_type_0_key.sprint";
}

std::vector<int> parseSprintKeys(std::string_view text) {
  std::vector<int> keys;
  while (!text.empty()) {
    size_t nl = text.find('\n');
    std::string_view line = text.substr(0, nl);
    text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);

    size_t colon = line.find(':');
    if (colon == std::string_view::npos || line.substr(0, colon) != kSprintKey) continue;

    std::string_view values = line.substr(colon + 1);
    while (!values.empty()) {
      size_t comma = values.find(',');
      std::string_view tok = values.substr(0, comma);
      values = comma == std::string_view::npos ? std::string_view{} : values.substr(comma + 1);
      int v = 0;
      auto [p, ec] = std::from_chars(tok.data(), tok.data() + tok.size(), v);
      if (ec == std::errc() && p == tok.data() + tok.size() && v >= 1 && v <= 511) keys.push_back(v);
    }
  }
  return keys;
}

std::vector<int> readSprintKeys(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return {};
  std::stringstream ss;
  ss << in.rdbuf();
  return parseSprintKeys(ss.str());
}

std::string optionsPathFromModDir(const std::string& modDir) {
  std::string base = modDir;
  while (base.size() > 1 && base.back() == '/') base.pop_back();
  size_t slash = base.rfind('/');
  std::string parent = slash == std::string::npos ? "." : base.substr(0, slash);
  return parent + "/games/com.mojang/minecraftpe/options.txt";
}

long long fileMtime(const std::string& path) {
  struct stat st;
  if (stat(path.c_str(), &st) != 0) return -1;
  // Nanoseconds, so two writes within the same second still differ.
  return static_cast<long long>(st.st_mtim.tv_sec) * 1000000000LL + st.st_mtim.tv_nsec;
}
}  // namespace ts
