#include "check.h"
#include "sprint_filter.h"

using namespace ts;
using KA = KeyAction;

namespace {
SprintFilter inGameFilter(std::vector<int> keys = {17}) {
  SprintFilter f;
  f.setSprintKeys(std::move(keys));
  CHECK(!f.sync(true).has_value());  // enter game view
  return f;
}
}  // namespace

static void non_sprint_keys_always_pass() {
  auto f = inGameFilter();
  CHECK(f.onKey(87, KA::Press, true) == Verdict::Pass);
  CHECK(f.onKey(87, KA::Release, true) == Verdict::Pass);
  CHECK(!f.armed());
}

static void first_tap_arms_and_holds() {
  auto f = inGameFilter();
  CHECK(f.onKey(17, KA::Press, true) == Verdict::Pass);
  CHECK(f.armed() && f.gameHeld());
  CHECK(f.onKey(17, KA::Release, true) == Verdict::Swallow);
  CHECK(f.gameHeld());
}

static void second_tap_disarms() {
  auto f = inGameFilter();
  f.onKey(17, KA::Press, true);
  f.onKey(17, KA::Release, true);
  CHECK(f.onKey(17, KA::Press, true) == Verdict::Swallow);
  CHECK(!f.armed());
  CHECK(f.onKey(17, KA::Release, true) == Verdict::Pass);
  CHECK(!f.gameHeld());
}

static void repeat_swallowed_while_armed() {
  auto f = inGameFilter();
  f.onKey(17, KA::Press, true);
  CHECK(f.onKey(17, KA::Repeat, true) == Verdict::Swallow);
  f.onKey(17, KA::Release, true);
  f.onKey(17, KA::Press, true);
  f.onKey(17, KA::Release, true);
  CHECK(!f.armed());
  CHECK(f.onKey(17, KA::Repeat, true) == Verdict::Pass);
}

static void menu_keys_pass_through_untouched() {
  SprintFilter f;
  f.setSprintKeys({17});
  CHECK(f.onKey(17, KA::Press, false) == Verdict::Pass);
  CHECK(!f.armed());
  CHECK(f.gameHeld());
  CHECK(f.onKey(17, KA::Release, false) == Verdict::Pass);
  CHECK(!f.armed());
  CHECK(!f.gameHeld());
}

static void orphan_release_passes() {
  SprintFilter f;
  CHECK(f.onKey(17, KA::Release, true) == Verdict::Pass);
  CHECK(!f.gameHeld());
}

static void two_bound_keys_either_toggles() {
  auto f = inGameFilter({17, 16});
  CHECK(f.onKey(16, KA::Press, true) == Verdict::Pass);
  CHECK(f.armed() && f.heldKey() == 16);
  CHECK(f.onKey(16, KA::Release, true) == Verdict::Swallow);
  CHECK(f.onKey(17, KA::Press, true) == Verdict::Swallow);
  CHECK(!f.armed());
  CHECK(f.onKey(17, KA::Release, true) == Verdict::Swallow);
  auto s = f.sync(true);
  CHECK(s.has_value() && *s == false);
  f.onInjected(false);
  CHECK(!f.gameHeld());
  CHECK(!f.sync(true).has_value());
}

static void rebind_while_armed_keeps_armed_on_new_key() {
  auto f = inGameFilter({17});
  f.onKey(17, KA::Press, true);
  f.onKey(17, KA::Release, true);
  f.setSprintKeys({16});
  CHECK(f.onKey(17, KA::Press, true) == Verdict::Pass);
  CHECK(f.armed());
  CHECK(f.onKey(16, KA::Press, true) == Verdict::Swallow);
  CHECK(!f.armed());
  auto s = f.sync(true);
  CHECK(s.has_value() && *s == false);
}

static void steady_state_sync_is_noop() {
  SprintFilter f;
  f.setSprintKeys({17});
  CHECK(!f.sync(true).has_value());
  f.onKey(17, KA::Press, true);
  CHECK(!f.sync(true).has_value());
  f.onKey(17, KA::Release, true);
  CHECK(!f.sync(true).has_value());
}

static void focus_lost_releases_held_key() {
  auto f = inGameFilter();
  f.onKey(17, KA::Press, true);
  f.onKey(17, KA::Release, true);
  auto s = f.sync(false);
  CHECK(s.has_value() && *s == false);
  f.onInjected(false);
  CHECK(!f.gameHeld());
  CHECK(f.armed());
  CHECK(!f.sync(false).has_value());
}

static void focus_regained_represses_when_armed() {
  auto f = inGameFilter();
  f.onKey(17, KA::Press, true);
  f.onKey(17, KA::Release, true);
  f.sync(false);
  f.onInjected(false);
  auto s = f.sync(true);
  CHECK(s.has_value() && *s == true);
  f.onInjected(true);
  CHECK(f.gameHeld());
  CHECK(f.heldKey() == 17);
  CHECK(!f.sync(true).has_value());
}

// A re-press waits until the game view has been active for the resume delay.
static void repress_waits_for_resume_delay() {
  auto f = inGameFilter();
  f.setResumeDelayMs(150);
  f.onKey(17, KA::Press, true);
  f.onKey(17, KA::Release, true);
  f.sync(false, 1000);
  f.onInjected(false);
  CHECK(!f.sync(true, 2000).has_value());  // just back in the game view
  CHECK(!f.sync(true, 2149).has_value());
  auto s = f.sync(true, 2150);
  CHECK(s.has_value() && *s == true);
  f.onInjected(true);
  CHECK(!f.sync(true, 2200).has_value());
}

static void release_on_menu_open_is_not_delayed() {
  auto f = inGameFilter();
  f.setResumeDelayMs(150);
  f.sync(true, 0);
  f.onKey(17, KA::Press, true);
  f.onKey(17, KA::Release, true);
  auto s = f.sync(false, 10);
  CHECK(s.has_value() && *s == false);
}

static void menu_flicker_restarts_resume_delay() {
  auto f = inGameFilter();
  f.setResumeDelayMs(150);
  f.onKey(17, KA::Press, true);
  f.onKey(17, KA::Release, true);
  f.sync(false, 0);
  f.onInjected(false);
  f.sync(true, 100);
  f.sync(false, 200);  // reopened before the delay ran out
  f.sync(true, 300);
  CHECK(!f.sync(true, 400).has_value());
  auto s = f.sync(true, 450);
  CHECK(s.has_value() && *s == true);
}

static void focus_change_without_toggle_is_noop() {
  auto f = inGameFilter();
  CHECK(!f.sync(false).has_value());
  CHECK(!f.sync(true).has_value());
}

static void focus_change_clears_pending_swallow() {
  auto f = inGameFilter();
  f.onKey(17, KA::Press, true);  // first tap: release now pending swallow
  f.sync(false);
  f.onInjected(false);
  CHECK(f.onKey(17, KA::Release, false) == Verdict::Pass);
  // The stale swallow must not leak back into the game view either.
  f.sync(true);
  f.onInjected(true);
  CHECK(f.onKey(17, KA::Release, true) == Verdict::Pass);
}

static void uninjected_request_is_repeated() {
  auto f = inGameFilter();
  f.onKey(17, KA::Press, true);
  f.onKey(17, KA::Release, true);
  auto a = f.sync(false);
  CHECK(a.has_value() && *a == false);
  auto b = f.sync(false);
  CHECK(b.has_value() && *b == false);
}

// Review #1: a key the user physically holds in a menu (Ctrl+V) must never be
// released behind their back by sync().
static void menu_held_key_is_not_released_by_sync() {
  auto f = inGameFilter();
  f.sync(false);  // open chat, toggle off
  CHECK(f.onKey(17, KA::Press, false) == Verdict::Pass);
  CHECK(!f.sync(false).has_value());
  CHECK(f.onKey(17, KA::Release, false) == Verdict::Pass);
  CHECK(!f.gameHeld());
  CHECK(!f.sync(false).has_value());
}

static void menu_held_key_is_not_released_while_armed() {
  auto f = inGameFilter();
  f.onKey(17, KA::Press, true);
  f.onKey(17, KA::Release, true);
  f.sync(false);
  f.onInjected(false);  // mod released its hold for the menu
  CHECK(f.onKey(17, KA::Press, false) == Verdict::Pass);
  CHECK(!f.sync(false).has_value());
  CHECK(f.onKey(17, KA::Release, false) == Verdict::Pass);
  CHECK(!f.sync(false).has_value());
}

static void key_held_from_menu_into_game_is_not_released() {
  SprintFilter f;
  f.setSprintKeys({17});
  f.sync(false);
  f.onKey(17, KA::Press, false);
  CHECK(!f.sync(true).has_value());  // user still holds it: leave it alone
  CHECK(f.onKey(17, KA::Release, true) == Verdict::Pass);
  CHECK(!f.gameHeld());
  CHECK(!f.armed());
  CHECK(!f.sync(true).has_value());
}

static void key_held_from_menu_into_game_while_armed_is_adopted() {
  auto f = inGameFilter();
  f.onKey(17, KA::Press, true);
  f.onKey(17, KA::Release, true);
  f.sync(false);
  f.onInjected(false);
  f.onKey(17, KA::Press, false);
  CHECK(!f.sync(true).has_value());  // game already holds it, physically
  // Its release must not end the toggle's hold.
  CHECK(f.onKey(17, KA::Release, true) == Verdict::Swallow);
  CHECK(f.armed() && f.gameHeld());
  CHECK(!f.sync(true).has_value());
  CHECK(f.onKey(17, KA::Press, true) == Verdict::Swallow);  // next tap disarms
  CHECK(!f.armed());
  CHECK(f.onKey(17, KA::Release, true) == Verdict::Pass);
  CHECK(!f.gameHeld());
}

// Review #4: the reload lands after the re-press on return from settings.
static void rebind_after_repress_moves_hold_to_new_key() {
  auto f = inGameFilter();
  f.onKey(17, KA::Press, true);
  f.onKey(17, KA::Release, true);
  f.sync(false);
  f.onInjected(false);
  f.sync(true);
  f.onInjected(true);  // re-pressed the old key 17
  f.setSprintKeys({82});
  auto up = f.sync(true);
  CHECK(up.has_value() && *up == false);
  CHECK(f.heldKey() == 17);  // the key-up goes to the old key
  f.onInjected(false);
  auto down = f.sync(true);
  CHECK(down.has_value() && *down == true);
  f.onInjected(true);
  CHECK(f.armed() && f.gameHeld() && f.heldKey() == 82);
  CHECK(!f.sync(true).has_value());
}

static void rebind_forgets_physical_hold_of_old_key() {
  auto f = inGameFilter();
  f.sync(false);
  f.onKey(17, KA::Press, false);  // held in settings while rebinding
  f.setSprintKeys({82});
  CHECK(f.onKey(17, KA::Release, false) == Verdict::Pass);  // now a normal key
  CHECK(!f.gameHeld());
  CHECK(!f.sync(true).has_value());
  CHECK(f.onKey(82, KA::Press, true) == Verdict::Pass);
  CHECK(f.armed());
  CHECK(f.onKey(82, KA::Release, true) == Verdict::Swallow);
  auto s = f.sync(false);
  CHECK(s.has_value() && *s == false);
}

int main() {
  menu_held_key_is_not_released_by_sync();
  menu_held_key_is_not_released_while_armed();
  key_held_from_menu_into_game_is_not_released();
  key_held_from_menu_into_game_while_armed_is_adopted();
  rebind_after_repress_moves_hold_to_new_key();
  rebind_forgets_physical_hold_of_old_key();
  non_sprint_keys_always_pass();
  first_tap_arms_and_holds();
  second_tap_disarms();
  repeat_swallowed_while_armed();
  menu_keys_pass_through_untouched();
  orphan_release_passes();
  two_bound_keys_either_toggles();
  rebind_while_armed_keeps_armed_on_new_key();
  steady_state_sync_is_noop();
  focus_lost_releases_held_key();
  focus_regained_represses_when_armed();
  repress_waits_for_resume_delay();
  release_on_menu_open_is_not_delayed();
  menu_flicker_restarts_resume_delay();
  focus_change_without_toggle_is_noop();
  focus_change_clears_pending_swallow();
  uninjected_request_is_repeated();
  std::puts("sprint_filter: all passed");
  return 0;
}
