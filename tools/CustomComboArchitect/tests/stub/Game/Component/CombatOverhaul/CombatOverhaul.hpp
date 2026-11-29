#pragma once
struct CCombatOverhaul { static float s_fLate; static bool s_bOn;
  static float GetComboLateWindow(void) { return s_fLate; } static bool IsEnabled(void) { return s_bOn; } };
