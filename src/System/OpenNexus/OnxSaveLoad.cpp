#include "OnxSaveLoad.hpp"
#include "OnxFramework.hpp"
#include "Save/SaveProfileManager.hpp"
#include "System/Common/SaveLoad/SaveLoadData.hpp"

#include <cstring>
#include <filesystem>
#include <iostream>
#include <vector>

COnxSaveLoadFlow::COnxSaveLoadFlow(MODE mode, CSaveLoadFrameBase* pFrame, CSaveLoadDataBase* pData)
    : CSaveLoadFlow(mode, pFrame, pData) {}

COnxSaveLoadFlow::~COnxSaveLoadFlow(void) {}

void COnxSaveLoadFlow::Initialize(void) {
    m_done = false;
}

void COnxSaveLoadFlow::Terminate(void) {}

bool COnxSaveLoadFlow::Run(void) {
    if (m_done) return true;
    m_done = true;

    const auto& opts = COnxFramework::GetLaunchOptions();
    const std::filesystem::path savesDir = opts.rootDir.empty()
        ? (std::filesystem::current_path() / "saves")
        : (opts.rootDir / "saves");
    const std::string profile = opts.profile.empty() ? "vanilla" : opts.profile;
    opennexus::SaveProfileManager mgr(savesDir);
    std::string err;

    switch (m_mode) {
    case MODE_CHECK: {
        std::error_code ec;
        m_bNewSave = !std::filesystem::exists(mgr.ProfileSavePath(profile), ec);
        return true;
    }
    case MODE_LOAD: {
        opennexus::ModernSaveData save;
        if (!mgr.LoadProfile(profile, save, err)) {
            m_bNewSave = true;
            return true;
        }
        save.payload.option.play.difficulty = opennexus::ModernSaveData::NormalizeDifficulty(
            save.payload.option.play.difficulty, save.normalizedFromLegacyDifficulty);
        if (m_pData) {
            const auto bin = save.ToLegacyBinary();
            if (!bin.empty()) {
                m_pData->Initialize(bin.data(), static_cast<uint32>(bin.size()));
            }
        }
        m_bNewSave = false;
        std::cout << "[OpenNexus Save] Loaded profile '" << profile << "' (difficulty="
                  << save.payload.option.play.difficulty << ")\n";
        return true;
    }
    case MODE_SAVE:
    case MODE_AUTOSAVE: {
        opennexus::ModernSaveData save = opennexus::ModernSaveData::CreateDefault(profile);
        if (m_pData && m_pData->GetData() && m_pData->GetSize() > 0) {
            const auto* raw = static_cast<const uint8_t*>(m_pData->GetData());
            std::vector<uint8_t> bytes(raw, raw + m_pData->GetSize());
            opennexus::ModernSaveData parsed;
            if (opennexus::ModernSaveData::FromLegacyBinary(bytes, profile, parsed, err)) {
                save = std::move(parsed);
            }
        }
        save.payload.option.play.difficulty = opennexus::ModernSaveData::NormalizeDifficulty(
            save.payload.option.play.difficulty, save.normalizedFromLegacyDifficulty);
        if (!mgr.SaveProfile(profile, save, err)) {
            std::cerr << "[OpenNexus Save] Failed saving profile '" << profile << "': " << err << "\n";
        } else {
            m_bNewSave = false;
            std::cout << "[OpenNexus Save] Saved profile '" << profile << "' to "
                      << mgr.ProfileSavePath(profile).string() << "\n";
        }
        return true;
    }
    default:
        return true;
    }
}
