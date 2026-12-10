#include "keymap.h"

namespace ts {
int androidKeyCode(int vk) {
  if (vk >= 48 && vk <= 57) return vk - 48 + 7;      // 0-9 -> AKEYCODE_0..9
  if (vk >= 65 && vk <= 90) return vk - 65 + 29;     // A-Z -> AKEYCODE_A..Z
  if (vk >= 112 && vk <= 123) return vk - 112 + 131; // F1-F12
  switch (vk) {
    case 17: return 113;        // LEFT_CTRL
    case 17 | 256: return 114;  // RIGHT_CTRL
    case 16: return 59;         // LEFT_SHIFT
    case 16 | 256: return 60;   // RIGHT_SHIFT
    case 0x12: return 57;       // LEFT_ALT
    case 0x12 | 256: return 58; // RIGHT_ALT
    case 9: return 61;          // TAB
    case 20: return 115;        // CAPS_LOCK
    default: return 0;
  }
}
}  // namespace ts
