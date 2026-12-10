#pragma once
#include <optional>
#include <vector>

#include "keys.h"

namespace ts {
enum class Verdict { Pass, Swallow };

// Pure toggle state machine; no Android or launcher dependencies.
class SprintFilter {
 public:
  void setSprintKeys(std::vector<int> keys);  // empty -> {kDefaultSprintKey}
  Verdict onKey(int key, KeyAction action, bool inGame);
  // Called every frame with the current mouse-lock state. Returns the synthetic
  // event the game needs now, if any: true = key-down, false = key-up.
  // Detects focus transitions itself (remembers the last inGame value).
  std::optional<bool> sync(bool inGame);
  void onInjected(bool down);  // record that a synthetic event was delivered
  bool armed() const { return armed_; }
  bool gameHeld() const { return gameHeld_; }
  int heldKey() const { return heldKey_; }  // valid if gameHeld()

 private:
  bool isSprintKey(int key) const;

  std::vector<int> keys_{kDefaultSprintKey};
  bool armed_ = false;
  bool gameHeld_ = false;
  int heldKey_ = kDefaultSprintKey;
  bool lastInGame_ = false;
  bool swallowNextRelease_ = false;  // physical release the game must not see
  bool passNextRelease_ = false;     // physical release that ends the game's hold
  bool physical_ = false;   // the game's hold is a key the user holds, not the toggle's
  bool staleHold_ = false;  // the toggle's hold is on a key that is no longer bound
};
}  // namespace ts
