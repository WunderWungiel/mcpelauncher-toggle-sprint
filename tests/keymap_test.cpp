#include "check.h"
#include "keymap.h"

int main() {
  CHECK(ts::androidKeyCode(17) == 113);
  CHECK(ts::androidKeyCode(16) == 59);
  CHECK(ts::androidKeyCode(82) == 46);   // 'R'
  CHECK(ts::androidKeyCode(48) == 7);
  CHECK(ts::androidKeyCode(112) == 131);
  CHECK(ts::androidKeyCode(999) == 0);
  return 0;
}
