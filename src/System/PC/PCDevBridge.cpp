#if defined(TMNT2_DEBUG_TOOLS)

#include "PCDevBridge.hpp"
#include "PCDevBridgeServer.hpp"
#include "PCDevModAPI.hpp"
#include "PCCrashReporter.hpp"
#include "PCEnhancedGraphics.hpp"
#include "PCFrameStats.hpp"
#include "PCSpecific.hpp"

#include "System/Common/Configure.hpp"
#include "System/Common/Screen.hpp"

#include "Game/Component/CombatLab/CombatLab.hpp"
#include "Game/Component/GameData/GameData.hpp"
#include "Game/Component/GameMain/DebugDifficulty.hpp"
#include "Game/Component/GameMain/GamePlayer.hpp"
#include "Game/Component/GameMain/GameProperty.hpp"
#include "Game/Component/GameMain/GameStage.hpp"
#include "Game/Component/GameMain/StageID.hpp"
#include "Game/Component/Player/PlayerID.hpp"
#include "Game/System/Lighting/CoolLighting.hpp"

#include <Windows.h>
#ifdef GetObject
#undef GetObject
#endif

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

namespace
{
    const unsigned short DEFAULT_PORT = 20042;
    const size_t MAX_OVERRIDE_HISTORY = 64;
    const uint32 ADX_SECTOR_SIZE = 2048;

    struct DEVBRIDGE_JOB
    {
        DEVBRIDGE_HTTP_REQUEST  request;
        DEVBRIDGE_HTTP_RESPONSE response;
        HANDLE                  doneEvent;
    };

    struct STAGE_NAME_ENTRY
    {
        const char*    name;
        STAGEID::VALUE id;
    };

    static const STAGE_NAME_ENTRY s_aStageNames[] =
    {
        { "st01t", STAGEID::ID_ST01T }, { "st02n", STAGEID::ID_ST02N }, { "st02nb", STAGEID::ID_ST02NB },
        { "st03s", STAGEID::ID_ST03S }, { "st04n", STAGEID::ID_ST04N }, { "st04nb", STAGEID::ID_ST04NB },
        { "st05n", STAGEID::ID_ST05N }, { "st06r", STAGEID::ID_ST06R }, { "st09n", STAGEID::ID_ST09N },
        { "st10n", STAGEID::ID_ST10N }, { "st11j", STAGEID::ID_ST11J }, { "st12n", STAGEID::ID_ST12N },
        { "st13r", STAGEID::ID_ST13R }, { "st14n", STAGEID::ID_ST14N }, { "st15n", STAGEID::ID_ST15N },
        { "st17n", STAGEID::ID_ST17N }, { "st18f", STAGEID::ID_ST18F }, { "st18fb", STAGEID::ID_ST18FB },
        { "st19n", STAGEID::ID_ST19N }, { "st20f", STAGEID::ID_ST20F }, { "st20fb", STAGEID::ID_ST20FB },
        { "st21n", STAGEID::ID_ST21N }, { "st21nb", STAGEID::ID_ST21NB }, { "st22r", STAGEID::ID_ST22R },
        { "st23n", STAGEID::ID_ST23N }, { "st24n", STAGEID::ID_ST24N }, { "st25j", STAGEID::ID_ST25J },
        { "st26n", STAGEID::ID_ST26N }, { "st27n", STAGEID::ID_ST27N }, { "st28n", STAGEID::ID_ST28N },
        { "st29n", STAGEID::ID_ST29N }, { "st30n", STAGEID::ID_ST30N }, { "st30nb", STAGEID::ID_ST30NB },
        { "st31nb", STAGEID::ID_ST31NB }, { "st32r", STAGEID::ID_ST32R }, { "st33j", STAGEID::ID_ST33J },
        { "st34n", STAGEID::ID_ST34N }, { "st35n", STAGEID::ID_ST35N }, { "st36n", STAGEID::ID_ST36N },
        { "st37n", STAGEID::ID_ST37N }, { "st38nb", STAGEID::ID_ST38NB }, { "st39n", STAGEID::ID_ST39N },
        { "st40ob", STAGEID::ID_ST40OB }, { "st41n", STAGEID::ID_ST41N }, { "st42nb", STAGEID::ID_ST42NB },
        { "st43n", STAGEID::ID_ST43N }, { "st44n", STAGEID::ID_ST44N }, { "st44nb", STAGEID::ID_ST44NB },
        { "st45n", STAGEID::ID_ST45N }, { "st46r", STAGEID::ID_ST46R }, { "st47o", STAGEID::ID_ST47O },
        { "st47ob", STAGEID::ID_ST47OB }, { "st48n", STAGEID::ID_ST48N }, { "st49n", STAGEID::ID_ST49N },
        { "st50nb", STAGEID::ID_ST50NB }, { "st52f", STAGEID::ID_ST52F }, { "st52fb", STAGEID::ID_ST52FB },
        { "st53f", STAGEID::ID_ST53F }, { "st53fb", STAGEID::ID_ST53FB }, { "st54f", STAGEID::ID_ST54F },
        { "st54fb", STAGEID::ID_ST54FB }, { "st55f", STAGEID::ID_ST55F }, { "st55fb", STAGEID::ID_ST55FB },
        { "st56nb", STAGEID::ID_ST56NB }, { "st57nb", STAGEID::ID_ST57NB }, { "st58ob1", STAGEID::ID_ST58OB1 },
        { "st58ob2", STAGEID::ID_ST58OB2 },
        { "st60x_a01", STAGEID::ID_ST60X_A01 }, { "st60x_a02", STAGEID::ID_ST60X_A02 }, { "st60x_a03", STAGEID::ID_ST60X_A03 },
        { "st60x_a04", STAGEID::ID_ST60X_A04 }, { "st60x_a05", STAGEID::ID_ST60X_A05 }, { "st60x_a06", STAGEID::ID_ST60X_A06 },
        { "st60x_a07", STAGEID::ID_ST60X_A07 }, { "st60x_a08", STAGEID::ID_ST60X_A08 }, { "st60x_a09", STAGEID::ID_ST60X_A09 },
        { "st60x_a10", STAGEID::ID_ST60X_A10 },
        { "st60x_b01", STAGEID::ID_ST60X_B01 }, { "st60x_b02", STAGEID::ID_ST60X_B02 }, { "st60x_b03", STAGEID::ID_ST60X_B03 },
        { "st60x_b04", STAGEID::ID_ST60X_B04 }, { "st60x_b05", STAGEID::ID_ST60X_B05 }, { "st60x_b06", STAGEID::ID_ST60X_B06 },
        { "st60x_b07", STAGEID::ID_ST60X_B07 }, { "st60x_b08", STAGEID::ID_ST60X_B08 }, { "st60x_b09", STAGEID::ID_ST60X_B09 },
        { "st60x_b10", STAGEID::ID_ST60X_B10 },
        { "st60x_c01", STAGEID::ID_ST60X_C01 }, { "st60x_c02", STAGEID::ID_ST60X_C02 }, { "st60x_c03", STAGEID::ID_ST60X_C03 },
        { "st60x_c04", STAGEID::ID_ST60X_C04 }, { "st60x_c05", STAGEID::ID_ST60X_C05 }, { "st60x_c06", STAGEID::ID_ST60X_C06 },
        { "st60x_c07", STAGEID::ID_ST60X_C07 }, { "st60x_c08", STAGEID::ID_ST60X_C08 }, { "st60x_c09", STAGEID::ID_ST60X_C09 },
        { "st60x_c10", STAGEID::ID_ST60X_C10 },
        { "st60x_d01", STAGEID::ID_ST60X_D01 }, { "st60x_d02", STAGEID::ID_ST60X_D02 }, { "st60x_d03", STAGEID::ID_ST60X_D03 },
        { "st60x_d04", STAGEID::ID_ST60X_D04 }, { "st60x_d05", STAGEID::ID_ST60X_D05 }, { "st60x_d06", STAGEID::ID_ST60X_D06 },
        { "st60x_d07", STAGEID::ID_ST60X_D07 }, { "st60x_d08", STAGEID::ID_ST60X_D08 }, { "st60x_d09", STAGEID::ID_ST60X_D09 },
        { "st60x_d10", STAGEID::ID_ST60X_D10 },
    };

    struct LIVEMOD_INSTANCE
    {
        HMODULE                    hModule;
        void*                      pUserState;
        PFN_TMNT2DevMod_OnLoad     pfnOnLoad;
        PFN_TMNT2DevMod_OnFrame    pfnOnFrame;
        PFN_TMNT2DevMod_OnRender   pfnOnRender;
        PFN_TMNT2DevMod_OnUnload   pfnOnUnload;
        std::string                sourcePath;
        std::string                liveCopyPath;
        unsigned int               generation;
    };

    struct SCREENSHOT_REQ
    {
        bool        pending;
        std::string outPath;
        HANDLE      doneEvent;
        bool        ok;
        int         width;
        int         height;
        std::string error;
    };

    CRITICAL_SECTION             s_jobCs;
    bool                         s_bCsInit = false;
    std::deque<DEVBRIDGE_JOB*>   s_jobQueue;

    CRITICAL_SECTION             s_overrideCs;
    bool                         s_bOverrideEnabled = false;
    std::string                  s_overrideDir;
    std::vector<std::string>     s_overrideHits;
    unsigned int                 s_overrideHitCount = 0;

    bool                         s_bInitialized = false;
    unsigned short               s_port = DEFAULT_PORT;

    bool                         s_bPendingBootStage = false;
    STAGEID::VALUE               s_bootStageId = STAGEID::ID_NONE;
    PLAYERID::VALUE              s_bootCharId = PLAYERID::ID_LEO;

    bool                         s_bPendingWarp = false;
    bool                         s_bWarpToCombatLab = false;
    STAGEID::VALUE               s_warpStageId = STAGEID::ID_NONE;
    PLAYERID::VALUE              s_warpCharId = PLAYERID::ID_LEO;

    LIVEMOD_INSTANCE             s_liveMod = {};
    SCREENSHOT_REQ               s_screenshot = {};

    std::string EscapeJson(const std::string& s)
    {
        std::string out;
        out.reserve(s.size() + 8);
        for (size_t i = 0; i < s.size(); ++i)
        {
            unsigned char c = static_cast<unsigned char>(s[i]);
            switch (c)
            {
            case '\"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20)
                {
                    char tmp[8];
                    std::snprintf(tmp, sizeof(tmp), "\\u%04x", static_cast<unsigned int>(c));
                    out += tmp;
                }
                else
                {
                    out.push_back(static_cast<char>(c));
                }
                break;
            }
        }
        return out;
    }

    int HexVal(char c)
    {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }

    std::string UrlDecode(const std::string& src)
    {
        std::string out;
        out.reserve(src.size());
        for (size_t i = 0; i < src.size(); ++i)
        {
            if (src[i] == '+')
            {
                out.push_back(' ');
            }
            else if (src[i] == '%' && i + 2 < src.size())
            {
                int hi = HexVal(src[i + 1]);
                int lo = HexVal(src[i + 2]);
                if (hi >= 0 && lo >= 0)
                {
                    out.push_back(static_cast<char>((hi << 4) | lo));
                    i += 2;
                }
                else
                {
                    out.push_back(src[i]);
                }
            }
            else
            {
                out.push_back(src[i]);
            }
        }
        return out;
    }

    bool GetQueryParam(const std::string& query, const char* key, std::string& outVal)
    {
        size_t keyLen = std::strlen(key);
        size_t pos = 0;
        while (pos < query.size())
        {
            size_t amp = query.find('&', pos);
            std::string pair = (amp == std::string::npos) ? query.substr(pos) : query.substr(pos, amp - pos);
            size_t eq = pair.find('=');
            std::string k = (eq == std::string::npos) ? pair : pair.substr(0, eq);
            if (k.size() == keyLen && std::strncmp(k.c_str(), key, keyLen) == 0)
            {
                outVal = (eq == std::string::npos) ? "" : UrlDecode(pair.substr(eq + 1));
                return true;
            }
            if (amp == std::string::npos)
                break;
            pos = amp + 1;
        }
        return false;
    }

    std::string ToLowerAscii(const std::string& s)
    {
        std::string out = s;
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
        return out;
    }

    std::string GetExeDir(void)
    {
        char buf[MAX_PATH] = {};
        DWORD len = GetModuleFileNameA(nullptr, buf, MAX_PATH);
        if (len == 0 || len >= MAX_PATH)
            return ".";
        char* slash = std::strrchr(buf, '\\');
        if (!slash)
            return ".";
        *slash = '\0';
        return std::string(buf);
    }

    bool NormalizeRelativePath(const char* pszLogicalPath, std::string& outRel)
    {
        if (!pszLogicalPath || !pszLogicalPath[0])
            return false;
        if (pszLogicalPath[0] == '/' || pszLogicalPath[0] == '\\')
            return false;

        std::string norm;
        norm.reserve(std::strlen(pszLogicalPath));
        for (const char* p = pszLogicalPath; *p; ++p)
        {
            char c = (*p == '/') ? '\\' : *p;
            if (c == ':')
                return false;
            norm.push_back(c);
        }

        // Reject any ".." path segment traversal.
        size_t pos = 0;
        while (pos < norm.size())
        {
            size_t next = norm.find('\\', pos);
            std::string seg = (next == std::string::npos) ? norm.substr(pos) : norm.substr(pos, next - pos);
            if (seg == "..")
                return false;
            if (next == std::string::npos)
                break;
            pos = next + 1;
        }

        outRel = norm;
        return !outRel.empty();
    }

    STAGEID::VALUE ParseStageId(const std::string& raw)
    {
        if (raw.empty())
            return STAGEID::ID_NONE;

        std::string low = ToLowerAscii(raw);
        // Allow "m42nb" shorthand as alias for "st42nb".
        if (low.size() >= 2 && low[0] == 'm' && std::isdigit(static_cast<unsigned char>(low[1])))
            low = std::string("st") + low.substr(1);

        for (size_t i = 0; i < COUNT_OF(s_aStageNames); ++i)
        {
            if (low == s_aStageNames[i].name)
                return s_aStageNames[i].id;
        }

        char* endPtr = nullptr;
        long val = std::strtol(raw.c_str(), &endPtr, 10);
        if (endPtr && *endPtr == '\0' && val > STAGEID::ID_NONE && val < STAGEID::ID_MAX)
            return static_cast<STAGEID::VALUE>(val);

        return STAGEID::ID_NONE;
    }

    const char* StageIdToName(STAGEID::VALUE id)
    {
        for (size_t i = 0; i < COUNT_OF(s_aStageNames); ++i)
        {
            if (s_aStageNames[i].id == id)
                return s_aStageNames[i].name;
        }
        return "none";
    }

    PLAYERID::VALUE ParsePlayerId(const std::string& raw)
    {
        std::string low = ToLowerAscii(raw);
        if (low == "leo" || low == "leonardo") return PLAYERID::ID_LEO;
        if (low == "rap" || low == "raph" || low == "raphael") return PLAYERID::ID_RAP;
        if (low == "mic" || low == "mikey" || low == "michelangelo") return PLAYERID::ID_MIC;
        if (low == "don" || low == "donny" || low == "donatello") return PLAYERID::ID_DON;
        if (low == "sla" || low == "slashuur") return PLAYERID::ID_SLA;
        if (low == "cas" || low == "casey") return PLAYERID::ID_CAS;
        if (low == "kar" || low == "karai") return PLAYERID::ID_KAR;
        if (low == "spl" || low == "splinter") return PLAYERID::ID_SPL;
        return PLAYERID::ID_LEO;
    }

    void ApplyStagePlayParam(STAGEID::VALUE stageId, PLAYERID::VALUE charId)
    {
        CGamePlayParam& pp = CGameData::PlayParam();
        pp.Clear();
        pp.SetAreaPlaymode(CGamePlayParam::AREAPLAYMODE_ONE_STAGE);
        pp.SetStage(stageId);
        pp.ClearPlayer();
        pp.AddPlayerCharacter(0, charId, GAMETYPES::COSTUME_NONE);
        pp.InitForArea();
        pp.InitForStage();
        CGameData::ClearNewGameFlag();
    }

    // ---- Host API callbacks for hot-reloadable LiveMod DLLs ----

    void HostLog(const char* pszMsg)
    {
        if (pszMsg)
            CPCCrashReporter::Breadcrumb("LIVEMOD %s", pszMsg);
    }

    int HostGetCurrentStageId(void)
    {
        if (!CGameStage::GetCurrent())
            return static_cast<int>(STAGEID::ID_NONE);
        return static_cast<int>(CGameData::PlayParam().GetStage());
    }

    int HostGetPlayerCount(void)
    {
        return CGameStage::GetCurrent() ? CGameProperty::GetPlayerNum() : 0;
    }

    bool HostGetPlayerPos(int playerIndex, float* px, float* py, float* pz)
    {
        if (!CGameStage::GetCurrent() || playerIndex < 0 || playerIndex >= CGameProperty::GetPlayerNum())
            return false;
        IGamePlayer* p = CGameProperty::Player(playerIndex);
        if (!p)
            return false;
        RwV3d pos = {};
        p->GetPosition(&pos);
        if (px) *px = pos.x;
        if (py) *py = pos.y;
        if (pz) *pz = pos.z;
        return true;
    }

    bool HostSetPlayerPos(int playerIndex, float x, float y, float z)
    {
        if (!CGameStage::GetCurrent() || playerIndex < 0 || playerIndex >= CGameProperty::GetPlayerNum())
            return false;
        IGamePlayer* p = CGameProperty::Player(playerIndex);
        if (!p)
            return false;
        RwV3d pos = { x, y, z };
        p->Relocation(&pos, p->GetRotY(), false);
        return true;
    }

    int HostGetPlayerHP(int playerIndex)
    {
        if (!CGameStage::GetCurrent() || playerIndex < 0 || playerIndex >= CGameProperty::GetPlayerNum())
            return 0;
        IGamePlayer* p = CGameProperty::Player(playerIndex);
        return p ? p->GetHP() : 0;
    }

    void HostSetPlayerHP(int playerIndex, int hp)
    {
        if (!CGameStage::GetCurrent() || playerIndex < 0 || playerIndex >= CGameProperty::GetPlayerNum())
            return;
        IGamePlayer* p = CGameProperty::Player(playerIndex);
        if (!p)
            return;
        p->AddHP(hp - p->GetHP());
    }

    void* HostGetD3D9Device(void)
    {
        return RwD3D9GetCurrentD3DDevice();
    }

    bool HostSetGraphicsKey(const char* pszKey, float fValue)
    {
        int32 k = CEnhancedGraphics::FindKey(pszKey);
        if (k < 0)
            return false;
        CEnhancedGraphics::SetKeyValue(k, fValue);
        return true;
    }

    bool HostSetLightingKey(const char* pszKey, float fValue)
    {
        if (!pszKey)
            return false;
        for (int i = 0; i < CCoolLighting::KEY_NUM; ++i)
        {
            if (_stricmp(CCoolLighting::GetKeyName(i), pszKey) == 0)
            {
                CCoolLighting::SetKeyValue(i, fValue);
                return true;
            }
        }
        return false;
    }

    void HostRequestStageReload(void)
    {
        if (CCombatLab::IsPlaying())
        {
            CCombatLab::RequestRestart();
            return;
        }
        CGameStage* pStage = CGameStage::GetCurrent();
        if (pStage)
        {
            s_bPendingWarp = true;
            s_bWarpToCombatLab = false;
            s_warpStageId = CGameData::PlayParam().GetStage();
            if (CGameProperty::GetPlayerNum() > 0 && CGameProperty::Player(0))
                s_warpCharId = CGameProperty::Player(0)->GetCurrentCharacterID();
            pStage->NotifyGameOver();
        }
    }

    static const TMNT2DevHostAPI s_hostApi =
    {
        TMNT2_DEVMOD_API_VERSION,
        HostLog,
        HostGetCurrentStageId,
        HostGetPlayerCount,
        HostGetPlayerPos,
        HostSetPlayerPos,
        HostGetPlayerHP,
        HostSetPlayerHP,
        HostGetD3D9Device,
        HostSetGraphicsKey,
        HostSetLightingKey,
        HostRequestStageReload,
    };

    void UnloadLiveMod(void)
    {
        if (s_liveMod.hModule)
        {
            if (s_liveMod.pfnOnUnload)
                s_liveMod.pfnOnUnload(s_liveMod.pUserState);
            FreeLibrary(s_liveMod.hModule);
            s_liveMod.hModule = nullptr;
            s_liveMod.pUserState = nullptr;
            s_liveMod.pfnOnLoad = nullptr;
            s_liveMod.pfnOnFrame = nullptr;
            s_liveMod.pfnOnRender = nullptr;
            s_liveMod.pfnOnUnload = nullptr;
            if (!s_liveMod.liveCopyPath.empty())
                DeleteFileA(s_liveMod.liveCopyPath.c_str());
            s_liveMod.liveCopyPath.clear();
        }
    }

    bool LoadLiveMod(const std::string& dllPath, std::string& outErr)
    {
        if (dllPath.empty())
        {
            outErr = "empty dll path";
            return false;
        }

        DWORD attrs = GetFileAttributesA(dllPath.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES)
        {
            outErr = "dll file not found";
            return false;
        }

        UnloadLiveMod();

        unsigned int nextGen = s_liveMod.generation + 1;
        char copyBuf[MAX_PATH * 2];
        std::snprintf(copyBuf, sizeof(copyBuf), "%s.live_%u.dll", dllPath.c_str(), nextGen);
        if (!CopyFileA(dllPath.c_str(), copyBuf, FALSE))
        {
            outErr = "failed to shadow-copy dll";
            return false;
        }

        HMODULE hMod = LoadLibraryA(copyBuf);
        if (!hMod)
        {
            DeleteFileA(copyBuf);
            outErr = "LoadLibrary failed";
            return false;
        }

        PFN_TMNT2DevMod_OnLoad pfnOnLoad =
            reinterpret_cast<PFN_TMNT2DevMod_OnLoad>(GetProcAddress(hMod, "TMNT2DevMod_OnLoad"));
        PFN_TMNT2DevMod_OnFrame pfnOnFrame =
            reinterpret_cast<PFN_TMNT2DevMod_OnFrame>(GetProcAddress(hMod, "TMNT2DevMod_OnFrame"));
        PFN_TMNT2DevMod_OnRender pfnOnRender =
            reinterpret_cast<PFN_TMNT2DevMod_OnRender>(GetProcAddress(hMod, "TMNT2DevMod_OnRender"));
        PFN_TMNT2DevMod_OnUnload pfnOnUnload =
            reinterpret_cast<PFN_TMNT2DevMod_OnUnload>(GetProcAddress(hMod, "TMNT2DevMod_OnUnload"));

        void* pUserState = nullptr;
        if (pfnOnLoad && !pfnOnLoad(&s_hostApi, &pUserState))
        {
            FreeLibrary(hMod);
            DeleteFileA(copyBuf);
            outErr = "TMNT2DevMod_OnLoad returned false";
            return false;
        }

        s_liveMod.hModule = hMod;
        s_liveMod.pUserState = pUserState;
        s_liveMod.pfnOnLoad = pfnOnLoad;
        s_liveMod.pfnOnFrame = pfnOnFrame;
        s_liveMod.pfnOnRender = pfnOnRender;
        s_liveMod.pfnOnUnload = pfnOnUnload;
        s_liveMod.sourcePath = dllPath;
        s_liveMod.liveCopyPath = copyBuf;
        s_liveMod.generation = nextGen;
        CPCCrashReporter::Breadcrumb("DEVBRIDGE dll_reloaded gen=%u path=%s", nextGen, dllPath.c_str());
        return true;
    }

    bool SaveWindowToBmp(const std::string& outPath, int* pOutW, int* pOutH, std::string& outErr)
    {
        HWND hWnd = CPCSpecific::m_hWnd;
        if (!hWnd)
        {
            outErr = "window handle is null";
            return false;
        }

        RECT rc = {};
        if (!GetClientRect(hWnd, &rc))
        {
            outErr = "GetClientRect failed";
            return false;
        }

        int width = rc.right - rc.left;
        int height = rc.bottom - rc.top;
        if (width <= 0 || height <= 0)
        {
            outErr = "invalid client rect";
            return false;
        }

        HDC hDcScr = GetDC(nullptr);
        if (!hDcScr)
        {
            outErr = "GetDC failed";
            return false;
        }

        HDC hMemDc = CreateCompatibleDC(hDcScr);
        HBITMAP hBmp = hMemDc ? CreateCompatibleBitmap(hDcScr, width, height) : nullptr;
        bool ok = false;

        if (hMemDc && hBmp)
        {
            HGDIOBJ hOld = SelectObject(hMemDc, hBmp);
            PrintWindow(hWnd, hMemDc, PW_CLIENTONLY);

            int rowBytes = ((width * 3 + 3) & ~3);
            DWORD imgSize = static_cast<DWORD>(rowBytes * height);

            BITMAPINFOHEADER bih = {};
            bih.biSize = sizeof(bih);
            bih.biWidth = width;
            bih.biHeight = height;
            bih.biPlanes = 1;
            bih.biBitCount = 24;
            bih.biCompression = BI_RGB;
            bih.biSizeImage = imgSize;

            std::vector<unsigned char> pixels(imgSize);
            if (GetDIBits(hMemDc, hBmp, 0, static_cast<UINT>(height), pixels.data(),
                          reinterpret_cast<BITMAPINFO*>(&bih), DIB_RGB_COLORS) > 0)
            {
                BITMAPFILEHEADER bfh = {};
                bfh.bfType = 0x4D42;
                bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
                bfh.bfSize = bfh.bfOffBits + imgSize;

                FILE* fp = std::fopen(outPath.c_str(), "wb");
                if (fp)
                {
                    std::fwrite(&bfh, sizeof(bfh), 1, fp);
                    std::fwrite(&bih, sizeof(bih), 1, fp);
                    std::fwrite(pixels.data(), 1, imgSize, fp);
                    std::fclose(fp);
                    ok = true;
                }
                else
                {
                    outErr = "failed to open output bmp";
                }
            }
            else
            {
                outErr = "GetDIBits failed";
            }

            SelectObject(hMemDc, hOld);
        }
        else
        {
            outErr = "CreateCompatibleBitmap failed";
        }

        if (hBmp) DeleteObject(hBmp);
        if (hMemDc) DeleteDC(hMemDc);
        ReleaseDC(nullptr, hDcScr);

        if (ok)
        {
            if (pOutW) *pOutW = width;
            if (pOutH) *pOutH = height;
        }
        return ok;
    }

    DEVBRIDGE_HTTP_RESPONSE ExecuteJobOnMainThread(const DEVBRIDGE_HTTP_REQUEST& req)
    {
        DEVBRIDGE_HTTP_RESPONSE resp = { 200, "" };
        const std::string& p = req.path;

        if (p == "/ping")
        {
            char buf[512];
            std::snprintf(buf, sizeof(buf),
                          "{\"ok\":true,\"apiVersion\":%u,\"pid\":%lu,\"port\":%u,"
                          "\"overrideEnabled\":%s,\"overrideDir\":\"%s\","
                          "\"dllLoaded\":%s,\"dllGen\":%u}",
                          TMNT2_DEVMOD_API_VERSION,
                          static_cast<unsigned long>(GetCurrentProcessId()),
                          static_cast<unsigned int>(s_port),
                          s_bOverrideEnabled ? "true" : "false",
                          EscapeJson(s_overrideDir).c_str(),
                          s_liveMod.hModule ? "true" : "false",
                          s_liveMod.generation);
            resp.body = buf;
            return resp;
        }

        if (p == "/state")
        {
            CGameStage* pStage = CGameStage::GetCurrent();
            STAGEID::VALUE stageId = pStage ? CGameData::PlayParam().GetStage() : STAGEID::ID_NONE;
            int32 waterMat = 0, waterTri = 0;
            bool waterBroken = false;
            CEnhancedGraphics::GetWaterStats(&waterMat, &waterTri, &waterBroken);
            float fps = 0.0f, postMs = 0.0f, waterMs = 0.0f;
            CEnhancedGraphics::GetLastPerf(&fps, &postMs, &waterMs);

            std::string json;
            json.reserve(1024);
            char head[256];
            std::snprintf(head, sizeof(head),
                          "{\"ok\":true,\"stageId\":%d,\"stageName\":\"%s\",\"fps\":%.2f,\"players\":[",
                          static_cast<int>(stageId), StageIdToName(stageId), fps);
            json += head;

            if (pStage)
            {
                int32 numPlayers = CGameProperty::GetPlayerNum();
                for (int32 i = 0; i < numPlayers; ++i)
                {
                    IGamePlayer* pl = CGameProperty::Player(i);
                    if (!pl) continue;
                    RwV3d pos = {};
                    pl->GetPosition(&pos);
                    char pb[256];
                    std::snprintf(pb, sizeof(pb),
                                  "%s{\"index\":%d,\"id\":%d,\"hp\":%d,\"hpMax\":%d,\"pos\":[%.3f,%.3f,%.3f]}",
                                  (i > 0 ? "," : ""), i, static_cast<int>(pl->GetCurrentCharacterID()),
                                  pl->GetHP(), pl->GetHPMax(), pos.x, pos.y, pos.z);
                    json += pb;
                }
            }

            char tail[768];
            std::snprintf(tail, sizeof(tail),
                          "],\"enemyCount\":%d,"
                          "\"enhancedGraphics\":{\"available\":%s,\"enabled\":%s,\"preset\":\"%s\",\"waterMaterials\":%d,\"waterTriangles\":%d,\"waterBroken\":%s},"
                          "\"coolLighting\":{\"available\":%s,\"enabled\":%s,\"mood\":\"%s\",\"activeLights\":%d},"
                          "\"combatLab\":{\"active\":%s,\"playing\":%s,\"alive\":%d},"
                          "\"override\":{\"enabled\":%s,\"dir\":\"%s\",\"hitCount\":%u},"
                          "\"dll\":{\"loaded\":%s,\"path\":\"%s\",\"gen\":%u}}",
                          pStage ? CGameProperty::GetGameEnemyNum() : 0,
                          CEnhancedGraphics::IsAvailable() ? "true" : "false",
                          CEnhancedGraphics::IsEnhanced() ? "true" : "false",
                          CEnhancedGraphics::GetPresetName(CEnhancedGraphics::GetPreset()),
                          waterMat, waterTri, waterBroken ? "true" : "false",
                          CCoolLighting::IsAvailable() ? "true" : "false",
                          CCoolLighting::IsOn() ? "true" : "false",
                          CCoolLighting::GetMoodName() ? CCoolLighting::GetMoodName() : "",
                          CCoolLighting::GetActiveLightCount(),
                          CCombatLab::IsActive() ? "true" : "false",
                          CCombatLab::IsPlaying() ? "true" : "false",
                          CCombatLab::IsPlaying() ? CCombatLab::GetSpawnedAliveNum() : 0,
                          s_bOverrideEnabled ? "true" : "false",
                          EscapeJson(s_overrideDir).c_str(),
                          s_overrideHitCount,
                          s_liveMod.hModule ? "true" : "false",
                          EscapeJson(s_liveMod.sourcePath).c_str(),
                          s_liveMod.generation);
            json += tail;
            resp.body = json;
            return resp;
        }

        if (p == "/reload/graphics")
        {
            CEnhancedGraphics::ReloadIni();
            resp.body = "{\"ok\":true,\"reloaded\":\"graphics\"}";
            return resp;
        }

        if (p == "/reload/lighting")
        {
            CCoolLighting::ReloadIni();
            resp.body = "{\"ok\":true,\"reloaded\":\"lighting\"}";
            return resp;
        }

        if (p == "/reload/shaders")
        {
            std::string dir;
            if (!GetQueryParam(req.query, "dir", dir) || dir.empty())
                dir = GetExeDir() + "\\eg_shaders";
            char report[256] = {};
            bool ok = CEnhancedGraphics::ReloadShadersFromDirectory(dir.c_str(), report, sizeof(report));
            resp.statusCode = ok ? 200 : 400;
            resp.body = std::string("{\"ok\":") + (ok ? "true" : "false") +
                        ",\"dir\":\"" + EscapeJson(dir) + "\",\"report\":\"" + EscapeJson(report) + "\"}";
            return resp;
        }

        if (p == "/graphics/set")
        {
            std::string val;
            if (GetQueryParam(req.query, "enabled", val))
            {
                CEnhancedGraphics::SetEnhanced(std::atoi(val.c_str()) != 0);
                resp.body = "{\"ok\":true}";
                return resp;
            }
            if (GetQueryParam(req.query, "preset", val))
            {
                int pr = std::atoi(val.c_str());
                if (pr >= 0 && pr < CEnhancedGraphics::PRESET_NUM)
                {
                    CEnhancedGraphics::SetPreset(static_cast<CEnhancedGraphics::PRESET>(pr));
                    resp.body = "{\"ok\":true}";
                    return resp;
                }
                resp.statusCode = 400;
                resp.body = "{\"ok\":false,\"error\":\"invalid preset\"}";
                return resp;
            }
            std::string key;
            if (GetQueryParam(req.query, "key", key) && GetQueryParam(req.query, "value", val))
            {
                int32 k = CEnhancedGraphics::FindKey(key.c_str());
                if (k >= 0)
                {
                    CEnhancedGraphics::SetKeyValue(k, static_cast<float>(std::atof(val.c_str())));
                    resp.body = "{\"ok\":true}";
                    return resp;
                }
                resp.statusCode = 404;
                resp.body = "{\"ok\":false,\"error\":\"unknown graphics key\"}";
                return resp;
            }
            resp.statusCode = 400;
            resp.body = "{\"ok\":false,\"error\":\"expected key+value, enabled, or preset\"}";
            return resp;
        }

        if (p == "/lighting/set")
        {
            std::string val;
            if (GetQueryParam(req.query, "enabled", val))
            {
                CCoolLighting::SetOn(std::atoi(val.c_str()) != 0);
                resp.body = "{\"ok\":true}";
                return resp;
            }
            std::string key;
            if (GetQueryParam(req.query, "key", key) && GetQueryParam(req.query, "value", val))
            {
                int idx = -1;
                char* endPtr = nullptr;
                long parsed = std::strtol(key.c_str(), &endPtr, 10);
                if (endPtr && *endPtr == '\0' && parsed >= 0 && parsed < CCoolLighting::KEY_NUM)
                {
                    idx = static_cast<int>(parsed);
                }
                else
                {
                    for (int i = 0; i < CCoolLighting::KEY_NUM; ++i)
                    {
                        if (_stricmp(CCoolLighting::GetKeyName(i), key.c_str()) == 0)
                        {
                            idx = i;
                            break;
                        }
                    }
                }
                if (idx >= 0)
                {
                    CCoolLighting::SetKeyValue(idx, static_cast<float>(std::atof(val.c_str())));
                    resp.body = "{\"ok\":true}";
                    return resp;
                }
                resp.statusCode = 404;
                resp.body = "{\"ok\":false,\"error\":\"unknown lighting key\"}";
                return resp;
            }
            resp.statusCode = 400;
            resp.body = "{\"ok\":false,\"error\":\"expected key+value or enabled\"}";
            return resp;
        }

        if (p == "/difficulty/set")
        {
            std::string val;
            GAMETYPES::DIFFICULTY diff = CGameData::Option().Play().GetDifficulty();
            if (GetQueryParam(req.query, "preset", val))
            {
                int pr = std::atoi(val.c_str());
                if (pr >= 0 && pr < CDebugDifficulty::PRESET_NUM)
                {
                    CDebugDifficulty::SetPreset(static_cast<CDebugDifficulty::PRESET>(pr), diff);
                    CDebugDifficulty::RefreshLiveEnemies();
                    resp.body = "{\"ok\":true}";
                    return resp;
                }
                resp.statusCode = 400;
                resp.body = "{\"ok\":false,\"error\":\"invalid difficulty preset\"}";
                return resp;
            }
            std::string settingStr;
            if (GetQueryParam(req.query, "setting", settingStr) && GetQueryParam(req.query, "value", val))
            {
                int s = std::atoi(settingStr.c_str());
                if (s >= 0 && s < CDebugDifficulty::SETTING_NUM)
                {
                    CDebugDifficulty::SetCustomValue(static_cast<CDebugDifficulty::SETTING>(s),
                                                     static_cast<float>(std::atof(val.c_str())), diff);
                    CDebugDifficulty::RefreshLiveEnemies();
                    resp.body = "{\"ok\":true}";
                    return resp;
                }
            }
            resp.statusCode = 400;
            resp.body = "{\"ok\":false,\"error\":\"expected setting+value or preset\"}";
            return resp;
        }

        if (p == "/stage/warp")
        {
            std::string stageStr, charStr;
            if (!GetQueryParam(req.query, "stage", stageStr))
            {
                resp.statusCode = 400;
                resp.body = "{\"ok\":false,\"error\":\"missing stage param\"}";
                return resp;
            }
            STAGEID::VALUE stageId = ParseStageId(stageStr);
            if (stageId == STAGEID::ID_NONE)
            {
                resp.statusCode = 400;
                resp.body = "{\"ok\":false,\"error\":\"unknown stage\"}";
                return resp;
            }
            PLAYERID::VALUE charId = PLAYERID::ID_LEO;
            if (GetQueryParam(req.query, "char", charStr))
                charId = ParsePlayerId(charStr);
            else if (CGameStage::GetCurrent() && CGameProperty::GetPlayerNum() > 0 && CGameProperty::Player(0))
                charId = CGameProperty::Player(0)->GetCurrentCharacterID();

            s_bPendingWarp = true;
            s_bWarpToCombatLab = false;
            s_warpStageId = stageId;
            s_warpCharId = charId;

            if (CCombatLab::IsPlaying())
                CCombatLab::RequestExit();
            else if (CGameStage::GetCurrent())
                CGameStage::GetCurrent()->NotifyGameOver();

            char buf[160];
            std::snprintf(buf, sizeof(buf), "{\"ok\":true,\"stageId\":%d,\"stageName\":\"%s\"}",
                          static_cast<int>(stageId), StageIdToName(stageId));
            resp.body = buf;
            return resp;
        }

        if (p == "/stage/reload")
        {
            if (CCombatLab::IsPlaying())
            {
                CCombatLab::RequestRestart();
                resp.body = "{\"ok\":true,\"mode\":\"combatlab\"}";
                return resp;
            }
            CGameStage* pStage = CGameStage::GetCurrent();
            if (!pStage)
            {
                resp.statusCode = 400;
                resp.body = "{\"ok\":false,\"error\":\"no active stage\"}";
                return resp;
            }
            HostRequestStageReload();
            resp.body = "{\"ok\":true,\"mode\":\"stage\"}";
            return resp;
        }

        if (p == "/combatlab/action")
        {
            std::string cmd;
            if (!GetQueryParam(req.query, "cmd", cmd))
            {
                resp.statusCode = 400;
                resp.body = "{\"ok\":false,\"error\":\"missing cmd\"}";
                return resp;
            }
            if (cmd == "reset") CCombatLab::ResetScenario();
            else if (cmd == "spawn") CCombatLab::SpawnEnemies();
            else if (cmd == "clear") CCombatLab::ClearEnemies();
            else if (cmd == "god_on") CCombatLab::SetInfinitePlayerHP(true);
            else if (cmd == "god_off") CCombatLab::SetInfinitePlayerHP(false);
            else if (cmd == "ai_original") CCombatLab::SetAIModeValue(CCombatLab::AIMODE_ORIGINAL);
            else if (cmd == "ai_passive") CCombatLab::SetAIModeValue(CCombatLab::AIMODE_PASSIVE);
            else if (cmd == "ai_aggressive") CCombatLab::SetAIModeValue(CCombatLab::AIMODE_AGGRESSIVE);
            else
            {
                resp.statusCode = 400;
                resp.body = "{\"ok\":false,\"error\":\"unknown combatlab cmd\"}";
                return resp;
            }
            resp.body = "{\"ok\":true}";
            return resp;
        }

        if (p == "/override/set")
        {
            std::string dir;
            if (!GetQueryParam(req.query, "dir", dir))
            {
                resp.statusCode = 400;
                resp.body = "{\"ok\":false,\"error\":\"missing dir\"}";
                return resp;
            }
            EnterCriticalSection(&s_overrideCs);
            s_overrideDir = dir;
            s_bOverrideEnabled = !dir.empty();
            LeaveCriticalSection(&s_overrideCs);
            resp.body = std::string("{\"ok\":true,\"enabled\":") + (s_bOverrideEnabled ? "true" : "false") +
                        ",\"dir\":\"" + EscapeJson(dir) + "\"}";
            return resp;
        }

        if (p == "/override/list")
        {
            std::string json;
            EnterCriticalSection(&s_overrideCs);
            json = "{\"ok\":true,\"enabled\":";
            json += (s_bOverrideEnabled ? "true" : "false");
            json += ",\"dir\":\"" + EscapeJson(s_overrideDir) + "\",\"hitCount\":";
            char cnt[32];
            std::snprintf(cnt, sizeof(cnt), "%u", s_overrideHitCount);
            json += cnt;
            json += ",\"hits\":[";
            for (size_t i = 0; i < s_overrideHits.size(); ++i)
            {
                if (i > 0) json += ",";
                json += "\"" + EscapeJson(s_overrideHits[i]) + "\"";
            }
            json += "]}";
            LeaveCriticalSection(&s_overrideCs);
            resp.body = json;
            return resp;
        }

        if (p == "/dll/reload")
        {
            std::string dllPath;
            if (!GetQueryParam(req.query, "path", dllPath) || dllPath.empty())
                dllPath = s_liveMod.sourcePath;
            std::string err;
            if (LoadLiveMod(dllPath, err))
            {
                char buf[384];
                std::snprintf(buf, sizeof(buf), "{\"ok\":true,\"gen\":%u,\"path\":\"%s\"}",
                              s_liveMod.generation, EscapeJson(s_liveMod.sourcePath).c_str());
                resp.body = buf;
            }
            else
            {
                resp.statusCode = 400;
                resp.body = "{\"ok\":false,\"error\":\"" + EscapeJson(err) + "\"}";
            }
            return resp;
        }

        if (p == "/dll/unload")
        {
            UnloadLiveMod();
            resp.body = "{\"ok\":true,\"loaded\":false}";
            return resp;
        }

        resp.statusCode = 404;
        resp.body = "{\"ok\":false,\"error\":\"unknown endpoint\"}";
        return resp;
    }

    DEVBRIDGE_HTTP_RESPONSE HandleHttpRequest(const DEVBRIDGE_HTTP_REQUEST& req)
    {
        if (req.path == "/screenshot")
        {
            std::string outPath;
            if (!GetQueryParam(req.query, "out", outPath) || outPath.empty())
                outPath = GetExeDir() + "\\TMNT2_dev_shot.bmp";

            HANDLE evt = CreateEventA(nullptr, TRUE, FALSE, nullptr);
            if (!evt)
                return { 500, "{\"ok\":false,\"error\":\"CreateEvent failed\"}" };

            EnterCriticalSection(&s_jobCs);
            s_screenshot.outPath = outPath;
            s_screenshot.doneEvent = evt;
            s_screenshot.ok = false;
            s_screenshot.width = 0;
            s_screenshot.height = 0;
            s_screenshot.error.clear();
            s_screenshot.pending = true;
            LeaveCriticalSection(&s_jobCs);

            DWORD wait = WaitForSingleObject(evt, 5000);
            CloseHandle(evt);

            if (wait != WAIT_OBJECT_0)
                return { 504, "{\"ok\":false,\"error\":\"screenshot timed out\"}" };

            if (!s_screenshot.ok)
                return { 500, "{\"ok\":false,\"error\":\"" + EscapeJson(s_screenshot.error) + "\"}" };

            char buf[384];
            std::snprintf(buf, sizeof(buf),
                          "{\"ok\":true,\"path\":\"%s\",\"width\":%d,\"height\":%d}",
                          EscapeJson(outPath).c_str(), s_screenshot.width, s_screenshot.height);
            return { 200, buf };
        }

        DEVBRIDGE_JOB job;
        job.request = req;
        job.response = { 504, "{\"ok\":false,\"error\":\"main thread timeout\"}" };
        job.doneEvent = CreateEventA(nullptr, TRUE, FALSE, nullptr);
        if (!job.doneEvent)
            return { 500, "{\"ok\":false,\"error\":\"CreateEvent failed\"}" };

        EnterCriticalSection(&s_jobCs);
        s_jobQueue.push_back(&job);
        LeaveCriticalSection(&s_jobCs);

        DWORD wait = WaitForSingleObject(job.doneEvent, 5000);
        if (wait != WAIT_OBJECT_0)
        {
            EnterCriticalSection(&s_jobCs);
            for (size_t i = 0; i < s_jobQueue.size(); ++i)
            {
                if (s_jobQueue[i] == &job)
                {
                    s_jobQueue.erase(s_jobQueue.begin() + i);
                    break;
                }
            }
            LeaveCriticalSection(&s_jobCs);
        }
        CloseHandle(job.doneEvent);
        return job.response;
    }
}

/*static*/ void CPCDevBridge::Initialize(void)
{
    if (s_bInitialized)
        return;

    InitializeCriticalSection(&s_jobCs);
    InitializeCriticalSection(&s_overrideCs);
    s_bCsInit = true;
    s_bInitialized = true;

    const char* pszPort = nullptr;
    bool bBridge = CConfigure::CheckArg("devbridge") || CConfigure::CheckArgValue("devbridge", &pszPort);
    if (pszPort && pszPort[0])
    {
        int p = std::atoi(pszPort);
        if (p > 0 && p < 65536)
            s_port = static_cast<unsigned short>(p);
    }

    const char* pszOverride = nullptr;
    bool bOverrideArg = CConfigure::CheckArg("devoverride") || CConfigure::CheckArgValue("devoverride", &pszOverride);
    if (bOverrideArg || bBridge)
    {
        std::string dir = (pszOverride && pszOverride[0]) ? std::string(pszOverride) : (GetExeDir() + "\\dev_override");
        if (dir.size() < 2 || (dir[1] != ':' && dir[0] != '\\'))
            dir = GetExeDir() + "\\" + dir;
        EnterCriticalSection(&s_overrideCs);
        s_overrideDir = dir;
        s_bOverrideEnabled = true;
        LeaveCriticalSection(&s_overrideCs);
        CPCCrashReporter::Breadcrumb("DEVBRIDGE override_enabled dir=%s", dir.c_str());
    }

    const char* pszStage = nullptr;
    if (CConfigure::CheckArgValue("devstage", &pszStage) && pszStage && pszStage[0])
    {
        STAGEID::VALUE id = ParseStageId(pszStage);
        if (id != STAGEID::ID_NONE)
        {
            s_bootStageId = id;
            s_bPendingBootStage = true;
            const char* pszChar = nullptr;
            if (CConfigure::CheckArgValue("devchar", &pszChar) && pszChar && pszChar[0])
                s_bootCharId = ParsePlayerId(pszChar);
            CPCCrashReporter::Breadcrumb("DEVBRIDGE boot_stage=%s char=%d", StageIdToName(id), static_cast<int>(s_bootCharId));
        }
    }

    const char* pszDll = nullptr;
    if (CConfigure::CheckArgValue("devdll", &pszDll) && pszDll && pszDll[0])
    {
        std::string err;
        if (!LoadLiveMod(pszDll, err))
            CPCCrashReporter::Breadcrumb("DEVBRIDGE initial_dll_failed err=%s", err.c_str());
    }

    if (bBridge)
    {
        if (CPCDevBridgeServer::Start(s_port, HandleHttpRequest))
            CPCCrashReporter::Breadcrumb("DEVBRIDGE listening 127.0.0.1:%u", static_cast<unsigned int>(s_port));
        else
            CPCCrashReporter::Breadcrumb("DEVBRIDGE bind_failed port=%u", static_cast<unsigned int>(s_port));
    }
}

/*static*/ void CPCDevBridge::Terminate(void)
{
    if (!s_bInitialized)
        return;

    CPCDevBridgeServer::Stop();
    UnloadLiveMod();

    if (s_bCsInit)
    {
        EnterCriticalSection(&s_jobCs);
        while (!s_jobQueue.empty())
        {
            DEVBRIDGE_JOB* job = s_jobQueue.front();
            s_jobQueue.pop_front();
            job->response = { 503, "{\"ok\":false,\"error\":\"shutting down\"}" };
            SetEvent(job->doneEvent);
        }
        if (s_screenshot.pending && s_screenshot.doneEvent)
        {
            s_screenshot.pending = false;
            s_screenshot.ok = false;
            s_screenshot.error = "shutting down";
            SetEvent(s_screenshot.doneEvent);
        }
        LeaveCriticalSection(&s_jobCs);

        DeleteCriticalSection(&s_overrideCs);
        DeleteCriticalSection(&s_jobCs);
        s_bCsInit = false;
    }

    s_bOverrideEnabled = false;
    s_bInitialized = false;
}

/*static*/ void CPCDevBridge::FrameTick(void)
{
    if (!s_bInitialized || !s_bCsInit)
        return;

    for (;;)
    {
        DEVBRIDGE_JOB* job = nullptr;
        EnterCriticalSection(&s_jobCs);
        if (!s_jobQueue.empty())
        {
            job = s_jobQueue.front();
            s_jobQueue.pop_front();
        }
        LeaveCriticalSection(&s_jobCs);
        if (!job)
            break;

        job->response = ExecuteJobOnMainThread(job->request);
        SetEvent(job->doneEvent);
    }

    if (s_liveMod.hModule && s_liveMod.pfnOnFrame)
        s_liveMod.pfnOnFrame(CScreen::TimerStride(), s_liveMod.pUserState);
}

/*static*/ void CPCDevBridge::PostRenderTick(void)
{
    if (!s_bInitialized || !s_bCsInit)
        return;

    if (s_liveMod.hModule && s_liveMod.pfnOnRender)
        s_liveMod.pfnOnRender(s_liveMod.pUserState);

    bool doShot = false;
    std::string outPath;
    HANDLE evt = nullptr;

    EnterCriticalSection(&s_jobCs);
    if (s_screenshot.pending)
    {
        doShot = true;
        outPath = s_screenshot.outPath;
        evt = s_screenshot.doneEvent;
        s_screenshot.pending = false;
    }
    LeaveCriticalSection(&s_jobCs);

    if (doShot && evt)
    {
        int w = 0, h = 0;
        std::string err;
        bool ok = SaveWindowToBmp(outPath, &w, &h, err);
        s_screenshot.ok = ok;
        s_screenshot.width = w;
        s_screenshot.height = h;
        s_screenshot.error = err;
        SetEvent(evt);
    }
}

/*static*/ bool CPCDevBridge::TryReadOverrideFile(const char* pszLogicalPath, uint8** ppOutBuff, uint32* pOutSize)
{
    if (!s_bOverrideEnabled || !ppOutBuff || !pOutSize)
        return false;

    std::string rel;
    if (!NormalizeRelativePath(pszLogicalPath, rel))
        return false;

    std::string fullPath;
    EnterCriticalSection(&s_overrideCs);
    fullPath = s_overrideDir + "\\" + rel;
    LeaveCriticalSection(&s_overrideCs);

    FILE* fp = std::fopen(fullPath.c_str(), "rb");
    if (!fp)
        return false;

    std::fseek(fp, 0, SEEK_END);
    long fileSize = std::ftell(fp);
    std::fseek(fp, 0, SEEK_SET);
    if (fileSize < 0)
    {
        std::fclose(fp);
        return false;
    }

    uint32 uSize = static_cast<uint32>(fileSize);
    uint32 aligned = (uSize == 0) ? ADX_SECTOR_SIZE : (((uSize + ADX_SECTOR_SIZE - 1) / ADX_SECTOR_SIZE) * ADX_SECTOR_SIZE);
    uint8* pBuf = new uint8[aligned];
    if (aligned > uSize)
        std::memset(pBuf + uSize, 0, aligned - uSize);

    size_t readBytes = (uSize > 0) ? std::fread(pBuf, 1, uSize, fp) : 0;
    std::fclose(fp);

    if (readBytes != uSize)
    {
        delete[] pBuf;
        return false;
    }

    *ppOutBuff = pBuf;
    *pOutSize = uSize;

    EnterCriticalSection(&s_overrideCs);
    ++s_overrideHitCount;
    if (s_overrideHits.size() >= MAX_OVERRIDE_HISTORY)
        s_overrideHits.erase(s_overrideHits.begin());
    s_overrideHits.push_back(rel);
    LeaveCriticalSection(&s_overrideCs);

    CPCCrashReporter::Breadcrumb("DEVBRIDGE override_hit %s (%u bytes)", rel.c_str(), uSize);
    return true;
}

/*static*/ bool CPCDevBridge::ConsumeStageLaunchRequest(void)
{
    if (!s_bPendingBootStage)
        return false;
    s_bPendingBootStage = false;
    ApplyStagePlayParam(s_bootStageId, s_bootCharId);
    return true;
}

/*static*/ bool CPCDevBridge::ConsumeWarpRequest(bool* pbToCombatLab)
{
    if (!s_bPendingWarp)
        return false;
    s_bPendingWarp = false;
    if (pbToCombatLab)
        *pbToCombatLab = s_bWarpToCombatLab;
    if (!s_bWarpToCombatLab)
        ApplyStagePlayParam(s_warpStageId, s_warpCharId);
    return true;
}

#endif /* defined(TMNT2_DEBUG_TOOLS) */
