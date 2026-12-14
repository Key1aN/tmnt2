#pragma once
struct CPCModFeatures { static bool s_bAssist; static bool IsComboAssistEnabled(void) { return s_bAssist; } static bool IsDebugToolsEnabled(void) { return true; } static bool s_bPackage; static bool IsCustomComboEnabled(void) { return s_bPackage; } static bool IsPlayableShredderEnabled(void) { return false; } };
