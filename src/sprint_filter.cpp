#include "sprint_filter.h"

#include <algorithm>
#include <utility>

namespace ts {

void SprintFilter::setSprintKeys(std::vector<int> keys) {
  if (keys.empty()) keys = {kDefaultSprintKey};
  keys_ = std::move(keys);
  if (!gameHeld_ || isSprintKey(heldKey_)) return;
  // The held key was rebound away: its events now pass untracked, so drop any
  // pending pair state for it.
  swallowNextRelease_ = false;
  passNextRelease_ = false;
  if (physical_) {
    gameHeld_ = false;  // the user's own hold of what is now a normal key
    physical_ = false;
  } else {
    staleHold_ = true;  // sync() releases it, then presses the new key
  }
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
      physical_ = true;
    } else if (action == KeyAction::Release && gameHeld_ && key == heldKey_) {
      gameHeld_ = false;
      physical_ = false;
    }
    return Verdict::Pass;
  }

  switch (action) {
    case KeyAction::Press:
      physical_ = false;  // a new press: any earlier hold was released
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
      if (physical_ && armed_ && gameHeld_ && key == heldKey_) {
        physical_ = false;  // held in from a menu: the toggle keeps the hold
        return Verdict::Swallow;
      }
      if (swallowNextRelease_) {
        swallowNextRelease_ = false;
        return Verdict::Swallow;
      }
      if (passNextRelease_) passNextRelease_ = false;
      if (gameHeld_ && key == heldKey_) {
        gameHeld_ = false;
        physical_ = false;
      }
      return Verdict::Pass;
  }
  return Verdict::Pass;
}

std::optional<bool> SprintFilter::sync(bool inGame, long long nowMs) {
  if (inGame != lastInGame_) {
    swallowNextRelease_ = false;
    passNextRelease_ = false;
    lastInGame_ = inGame;
    if (inGame) inGameSinceMs_ = nowMs;
  }
  if (staleHold_ && gameHeld_) return false;
  // The game is mid press/release pair for a physical key, or holds a key the
  // user is physically holding: leave it alone.
  if (passNextRelease_ || physical_) return std::nullopt;
  const bool want = inGame && armed_;
  if (want == gameHeld_) return std::nullopt;
  if (want && nowMs - inGameSinceMs_ < resumeDelayMs_) return std::nullopt;
  return want;
}

void SprintFilter::onInjected(bool down) {
  gameHeld_ = down;
  physical_ = false;
  staleHold_ = false;
  if (down) heldKey_ = keys_.front();  // the key the injector sends
}

}  // namespace ts
