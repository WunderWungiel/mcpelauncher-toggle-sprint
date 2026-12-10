#include "sprint_filter.h"

#include <algorithm>
#include <utility>

namespace ts {

void SprintFilter::setSprintKeys(std::vector<int> keys) {
  if (keys.empty()) keys = {kDefaultSprintKey};
  keys_ = std::move(keys);
}

bool SprintFilter::isSprintKey(int key) const {
  return std::find(keys_.begin(), keys_.end(), key) != keys_.end();
}

Verdict SprintFilter::onKey(int key, KeyAction action, bool inGame) {
  if (!isSprintKey(key)) return Verdict::Pass;

  // Outside the game view the key behaves normally (Ctrl+V etc.); just track
  // what the game believes so sync() stays consistent.
  if (!inGame) {
    if (action == KeyAction::Press) {
      gameHeld_ = true;
      heldKey_ = key;
    } else if (action == KeyAction::Release && gameHeld_ && key == heldKey_) {
      gameHeld_ = false;
    }
    return Verdict::Pass;
  }

  switch (action) {
    case KeyAction::Press:
      if (!armed_) {
        armed_ = true;
        gameHeld_ = true;
        heldKey_ = key;
        swallowNextRelease_ = true;
        return Verdict::Pass;
      }
      armed_ = false;
      if (gameHeld_ && key == heldKey_) {
        passNextRelease_ = true;  // let the game see the matching release
      } else {
        swallowNextRelease_ = true;  // sync() releases heldKey_ instead
      }
      return Verdict::Swallow;
    case KeyAction::Repeat:
      return (armed_ || swallowNextRelease_) ? Verdict::Swallow : Verdict::Pass;
    case KeyAction::Release:
      if (swallowNextRelease_) {
        swallowNextRelease_ = false;
        return Verdict::Swallow;
      }
      if (passNextRelease_) passNextRelease_ = false;
      if (gameHeld_ && key == heldKey_) gameHeld_ = false;
      return Verdict::Pass;
  }
  return Verdict::Pass;
}

std::optional<bool> SprintFilter::sync(bool inGame) {
  if (inGame != lastInGame_) {
    swallowNextRelease_ = false;
    passNextRelease_ = false;
    lastInGame_ = inGame;
  }
  // The game is mid press/release pair for a physical key: leave it alone.
  if (passNextRelease_) return std::nullopt;
  const bool want = inGame && armed_;
  if (want == gameHeld_) return std::nullopt;
  return want;
}

void SprintFilter::onInjected(bool down) {
  gameHeld_ = down;
  if (down) heldKey_ = keys_.front();  // the key the injector sends
}

}  // namespace ts
