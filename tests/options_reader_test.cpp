#include "check.h"
#include "options_reader.h"

using namespace ts;
using V = std::vector<int>;

static void parses_default_ctrl() {
  CHECK(parseSprintKeys("gfx_fov:70\nkeyboard_type_0_key.sprint:17\nkeyboard_type_0_key.sneak:16\n") == V{17});
}
static void parses_rebound_key() { CHECK(parseSprintKeys("keyboard_type_0_key.sprint:82\n") == V{82}); }
static void parses_multiple_values() { CHECK(parseSprintKeys("keyboard_type_0_key.sprint:17,82\n") == (V{17, 82})); }
static void ignores_non_keyboard_values() {
  CHECK(parseSprintKeys("keyboard_type_0_key.sprint:-99\n").empty());
  CHECK(parseSprintKeys("keyboard_type_0_key.sprint:0\n").empty());
}
static void ignores_sneak_and_lookalikes() {
  CHECK(parseSprintKeys("keyboard_type_0_key.sprint_toggle:5\nkeyboard_type_1_key.sprint:20\n").empty());
}
static void handles_crlf() { CHECK(parseSprintKeys("keyboard_type_0_key.sprint:17\r\n") == V{17}); }
static void missing_file_returns_empty() {
  CHECK(readSprintKeys("/nonexistent/options.txt").empty());
  CHECK(fileMtime("/nonexistent/options.txt") == -1);
}
static void options_path_from_mod_dir() {
  CHECK(optionsPathFromModDir("/a/mcpelauncher/mods") == "/a/mcpelauncher/games/com.mojang/minecraftpe/options.txt");
}

int main() {
  parses_default_ctrl();
  parses_rebound_key();
  parses_multiple_values();
  ignores_non_keyboard_values();
  ignores_sneak_and_lookalikes();
  handles_crlf();
  missing_file_returns_empty();
  options_path_from_mod_dir();
  std::puts("options_reader: all passed");
  return 0;
}
