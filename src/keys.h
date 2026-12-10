#pragma once
namespace ts {
// Confirmed by the Task 1 probe (game 1.26.70.3, x86_64): Press=0, Release=2.
// Repeat=1 follows the launcher's { PRESS, REPEAT, RELEASE } order but was never
// observed: the launcher sent no repeat events while keys were held.
//
// options.txt format (confirmed): `keyboard_type_0_key.sprint:17`
// (also `keyboard_type_1_key.sprint:17`, `ctrl_type_{0,1}_key.sprint:9` for controller).
enum class KeyAction : int { Press = 0, Repeat = 1, Release = 2 };
constexpr int kDefaultSprintKey = 17;  // LEFT_CTRL (Windows VK numbering)
}  // namespace ts
