#pragma once
#include <string>
#include <string_view>
#include <vector>

// options.txt format (confirmed in Task 1): one `key:value` per line, e.g.
//   keyboard_type_0_key.sprint:17
// Only the keyboard_type_0 entry counts (type 1 and ctrl_type_* are other devices).
namespace ts {
std::vector<int> parseSprintKeys(std::string_view optionsText);  // keyboard codes 1..511 only
std::vector<int> readSprintKeys(const std::string& path);        // empty if unreadable
std::string optionsPathFromModDir(const std::string& modDir);    // <modDir>/../games/com.mojang/minecraftpe/options.txt
long long fileMtime(const std::string& path);                    // ns since epoch; -1 if missing
}  // namespace ts
