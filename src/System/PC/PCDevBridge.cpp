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
#include "Game/Component/Enemy/Enemy.hpp"
#include "Game/Component/Enemy/EnemyID.hpp"
#include "Game/Component/GameData/GameData.hpp"
#include "Game/Component/GameMain/DebugDifficulty.hpp"
#include "Game/Component/GameMain/GamePlayer.hpp"
#include "Game/Component/GameMain/GameProperty.hpp"
#include "Game/Component/GameMain/GameStage.hpp"
#include "Game/Component/GameMain/ItemID.hpp"
#include "Game/Component/GameMain/StageID.hpp"
#include "Game/Component/Gauge/HudLayout.hpp"
#include "Game/Component/Gimmick/GimmickManager.hpp"
#include "Game/Component/Gimmick/GimmickParam.hpp"
#include "Game/Component/Gimmick/ConcreteGimmick/ThrowingGimmick.hpp"
#include "Game/Component/Player/PlayerID.hpp"
#include "Game/System/Lighting/CoolLighting.hpp"
#include "Game/System/Map/WorldMap.hpp"
#include "Game/System/Model/ModelManager.hpp"

#include <Windows.h>
#ifdef GetObject
#undef GetObject
#endif

#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
    const unsigned short DEFAULT_PORT = 20042;
    const size_t MAX_JOB_QUEUE = 32;
    const size_t MAX_OVERRIDE_HISTORY = 64;
    const size_t PATH_CAP = 520;
    const uint32 ADX_SECTOR_SIZE = 2048;

    struct DEVBRIDGE_JOB
    {
        const DEVBRIDGE_HTTP_REQUEST* pRequest;
        DEVBRIDGE_HTTP_RESPONSE*      pResponse;
        HANDLE                        doneEvent;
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
        char                       sourcePath[PATH_CAP];
        char                       liveCopyPath[PATH_CAP];
        unsigned int               generation;
    };

    struct SCREENSHOT_REQ
    {
        bool   pending;
        char   outPath[PATH_CAP];
        HANDLE doneEvent;
        bool   ok;
        int    width;
        int    height;
        char   error[128];
    };

    // Pure POD static state only: ZERO non-trivial static constructors, ZERO global operator new!
    CRITICAL_SECTION  s_jobCs;
    bool              s_bCsInit = false;
    DEVBRIDGE_JOB*    s_jobQueue[MAX_JOB_QUEUE];
    int               s_jobHead = 0;
    int               s_jobTail = 0;
    int               s_jobCount = 0;

    CRITICAL_SECTION  s_overrideCs;
    bool              s_bOverrideEnabled = false;
    char              s_overrideDir[PATH_CAP];
    char              s_overrideHits[MAX_OVERRIDE_HISTORY][260];
    size_t            s_overrideHitHead = 0;
    size_t            s_overrideHitStored = 0;
    unsigned int      s_overrideHitCount = 0;

    bool              s_bInitialized = false;
    bool              s_bDirtyPaint = false;
    unsigned short    s_port = DEFAULT_PORT;

    bool              s_bPendingBootStage = false;
    STAGEID::VALUE    s_bootStageId = STAGEID::ID_NONE;
    PLAYERID::VALUE   s_bootCharId = PLAYERID::ID_LEO;
    GAMETYPES::COSTUME s_bootCostume = GAMETYPES::COSTUME_NONE;

    bool              s_bPendingWarp = false;
    bool              s_bWarpToCombatLab = false;
    STAGEID::VALUE    s_warpStageId = STAGEID::ID_NONE;
    PLAYERID::VALUE   s_warpCharId = PLAYERID::ID_LEO;
    GAMETYPES::COSTUME s_warpCostume = GAMETYPES::COSTUME_NONE;

    LIVEMOD_INSTANCE  s_liveMod;
    SCREENSHOT_REQ    s_screenshot;
    bool              s_bDevGodMode = false;
    CGameStage*       s_pDevGodStage = nullptr;
    unsigned int      s_spawnSeq = 1000u;

    struct JsonWriter
    {
        char*  buf;
        size_t cap;
        size_t len;

        void Init(char* b, size_t c)
        {
            buf = b;
            cap = c;
            len = 0;
            if (cap > 0)
                buf[0] = '\0';
        }

        void Append(const char* s)
        {
            if (!s || !buf || len + 1 >= cap)
                return;
            while (*s && len + 1 < cap)
                buf[len++] = *s++;
            buf[len] = '\0';
        }

        void AppendEscaped(const char* s)
        {
            if (!s || !buf)
                return;
            while (*s && len + 2 < cap)
            {
                unsigned char c = static_cast<unsigned char>(*s++);
                switch (c)
                {
                case '\"': Append("\\\""); break;
                case '\\': Append("\\\\"); break;
                case '\b': Append("\\b"); break;
                case '\f': Append("\\f"); break;
                case '\n': Append("\\n"); break;
                case '\r': Append("\\r"); break;
                case '\t': Append("\\t"); break;
                default:
                    if (c < 0x20)
                    {
                        char tmp[8];
                        std::snprintf(tmp, sizeof(tmp), "\\u%04x", static_cast<unsigned int>(c));
                        Append(tmp);
                    }
                    else
                    {
                        buf[len++] = static_cast<char>(c);
                        buf[len] = '\0';
                    }
                    break;
                }
            }
        }

        void AppendFmt(const char* fmt, ...)
        {
            if (!buf || len + 1 >= cap)
                return;
            va_list ap;
            va_start(ap, fmt);
            int n = std::vsnprintf(buf + len, cap - len, fmt, ap);
            va_end(ap);
            if (n > 0)
            {
                size_t un = static_cast<size_t>(n);
                len = (len + un < cap - 1) ? (len + un) : (cap - 1);
                buf[len] = '\0';
            }
        }
    };

    void SetResp(DEVBRIDGE_HTTP_RESPONSE* pResp, int status, const char* json)
    {
        pResp->statusCode = status;
        std::snprintf(pResp->body, sizeof(pResp->body), "%s", json ? json : "");
    }

    int HexVal(char c)
    {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }

    void UrlDecode(const char* src, size_t srcLen, char* dst, size_t dstCap)
    {
        if (!dst || dstCap == 0)
            return;
        size_t o = 0;
        for (size_t i = 0; i < srcLen && o + 1 < dstCap; ++i)
        {
            if (src[i] == '+')
            {
                dst[o++] = ' ';
            }
            else if (src[i] == '%' && i + 2 < srcLen)
            {
                int hi = HexVal(src[i + 1]);
                int lo = HexVal(src[i + 2]);
                if (hi >= 0 && lo >= 0)
                {
                    dst[o++] = static_cast<char>((hi << 4) | lo);
                    i += 2;
                }
                else
                {
                    dst[o++] = src[i];
                }
            }
            else
            {
                dst[o++] = src[i];
            }
        }
        dst[o] = '\0';
    }

    bool GetQueryParam(const char* query, const char* key, char* outVal, size_t outCap)
    {
        if (!query || !key || !outVal || outCap == 0)
            return false;
        outVal[0] = '\0';
        size_t keyLen = std::strlen(key);
        const char* p = query;
        while (*p)
        {
            const char* amp = std::strchr(p, '&');
            size_t pairLen = amp ? static_cast<size_t>(amp - p) : std::strlen(p);
            const char* eq = static_cast<const char*>(std::memchr(p, '=', pairLen));
            size_t kLen = eq ? static_cast<size_t>(eq - p) : pairLen;
            if (kLen == keyLen && std::strncmp(p, key, keyLen) == 0)
            {
                if (eq)
                    UrlDecode(eq + 1, static_cast<size_t>((p + pairLen) - (eq + 1)), outVal, outCap);
                return true;
            }
            if (!amp)
                break;
            p = amp + 1;
        }
        return false;
    }

    void ToLowerCopy(const char* src, char* dst, size_t dstCap)
    {
        if (!dst || dstCap == 0)
            return;
        size_t i = 0;
        if (src)
        {
            while (src[i] && i + 1 < dstCap)
            {
                dst[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(src[i])));
                ++i;
            }
        }
        dst[i] = '\0';
    }

    void GetExeDir(char* outDir, size_t outCap)
    {
        if (!outDir || outCap == 0)
            return;
        DWORD len = GetModuleFileNameA(nullptr, outDir, static_cast<DWORD>(outCap));
        if (len == 0 || len >= outCap)
        {
            std::snprintf(outDir, outCap, ".");
            return;
        }
        char* slash = std::strrchr(outDir, '\\');
        if (!slash)
        {
            std::snprintf(outDir, outCap, ".");
            return;
        }
        *slash = '\0';
    }

    bool NormalizeRelativePath(const char* pszLogicalPath, char* outRel, size_t outCap)
    {
        if (!pszLogicalPath || !pszLogicalPath[0] || !outRel || outCap == 0)
            return false;
        if (pszLogicalPath[0] == '/' || pszLogicalPath[0] == '\\')
            return false;

        size_t n = 0;
        for (const char* p = pszLogicalPath; *p; ++p)
        {
            if (n + 1 >= outCap)
                return false;
            char c = (*p == '/') ? '\\' : *p;
            if (c == ':')
                return false;
            outRel[n++] = c;
        }
        outRel[n] = '\0';

        // Reject any ".." path segment traversal.
        const char* seg = outRel;
        while (*seg)
        {
            const char* slash = std::strchr(seg, '\\');
            size_t segLen = slash ? static_cast<size_t>(slash - seg) : std::strlen(seg);
            if (segLen == 2 && seg[0] == '.' && seg[1] == '.')
                return false;
            if (!slash)
                break;
            seg = slash + 1;
        }
        return (n > 0);
    }

    STAGEID::VALUE ParseStageId(const char* raw)
    {
        if (!raw || !raw[0])
            return STAGEID::ID_NONE;

        char low[64];
        ToLowerCopy(raw, low, sizeof(low));

        // Friendly boss aliases.
        if (std::strcmp(low, "drako") == 0 || std::strcmp(low, "dorako") == 0) return STAGEID::ID_ST60X_D10;
        if (std::strcmp(low, "karai") == 0) return STAGEID::ID_ST57NB;
        if (std::strcmp(low, "leatherhead") == 0) return STAGEID::ID_ST42NB;
        if (std::strcmp(low, "shredder") == 0 || std::strcmp(low, "ultimateshredder") == 0) return STAGEID::ID_ST58OB2;
        if (std::strcmp(low, "shredder1") == 0) return STAGEID::ID_ST58OB1;
        if (std::strcmp(low, "hun") == 0) return STAGEID::ID_ST56NB;
        if (std::strcmp(low, "slashuur") == 0) return STAGEID::ID_ST50NB;
        if (std::strcmp(low, "usagi") == 0) return STAGEID::ID_ST60X_D09;
        if (std::strcmp(low, "splinter") == 0) return STAGEID::ID_ST60X_D07;
        if (std::strcmp(low, "traximus") == 0) return STAGEID::ID_ST30NB;
        if (std::strcmp(low, "spasmosaur") == 0) return STAGEID::ID_ST31NB;
        if (std::strcmp(low, "ultimateninja") == 0) return STAGEID::ID_ST44NB;

        char normalized[64];
        if (low[0] == 'm' && std::isdigit(static_cast<unsigned char>(low[1])))
            std::snprintf(normalized, sizeof(normalized), "st%s", low + 1);
        else
            std::snprintf(normalized, sizeof(normalized), "%s", low);

        for (size_t i = 0; i < COUNT_OF(s_aStageNames); ++i)
        {
            if (std::strcmp(normalized, s_aStageNames[i].name) == 0)
                return s_aStageNames[i].id;
        }

        char* endPtr = nullptr;
        long val = std::strtol(raw, &endPtr, 10);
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

    PLAYERID::VALUE ParsePlayerId(const char* raw, GAMETYPES::COSTUME* pOutCostume)
    {
        if (pOutCostume)
            *pOutCostume = GAMETYPES::COSTUME_NONE;

        char low[32];
        ToLowerCopy(raw, low, sizeof(low));
        if (std::strcmp(low, "shredder") == 0 ||
            std::strcmp(low, "ultimateshredder") == 0 ||
            std::strcmp(low, "megashredder") == 0)
        {
            if (pOutCostume)
                *pOutCostume = GAMETYPES::COSTUME_SHREDDER;
            return PLAYERID::ID_LEO;
        }
        if (std::strcmp(low, "leo") == 0 || std::strcmp(low, "leonardo") == 0) return PLAYERID::ID_LEO;
        if (std::strcmp(low, "rap") == 0 || std::strcmp(low, "raph") == 0 || std::strcmp(low, "raphael") == 0) return PLAYERID::ID_RAP;
        if (std::strcmp(low, "mic") == 0 || std::strcmp(low, "mikey") == 0 || std::strcmp(low, "michelangelo") == 0) return PLAYERID::ID_MIC;
        if (std::strcmp(low, "don") == 0 || std::strcmp(low, "donny") == 0 || std::strcmp(low, "donatello") == 0) return PLAYERID::ID_DON;
        if (std::strcmp(low, "sla") == 0 || std::strcmp(low, "slashuur") == 0) return PLAYERID::ID_SLA;
        if (std::strcmp(low, "cas") == 0 || std::strcmp(low, "casey") == 0) return PLAYERID::ID_CAS;
        if (std::strcmp(low, "kar") == 0 || std::strcmp(low, "karai") == 0) return PLAYERID::ID_KAR;
        if (std::strcmp(low, "spl") == 0 || std::strcmp(low, "splinter") == 0) return PLAYERID::ID_SPL;
        return PLAYERID::ID_LEO;
    }

    GAMETYPES::COSTUME ParseCostume(const char* raw, GAMETYPES::COSTUME fallback)
    {
        if (!raw || !raw[0])
            return fallback;
        char low[32];
        ToLowerCopy(raw, low, sizeof(low));
        if (std::strcmp(low, "none") == 0) return GAMETYPES::COSTUME_NONE;
        if (std::strcmp(low, "samurai") == 0) return GAMETYPES::COSTUME_SAMURAI;
        if (std::strcmp(low, "nexus") == 0) return GAMETYPES::COSTUME_NEXUS;
        if (std::strcmp(low, "shredder") == 0) return GAMETYPES::COSTUME_SHREDDER;
        return fallback;
    }

    ITEMID::VALUE ParseItemId(const char* raw)
    {
        if (!raw || !raw[0])
            return ITEMID::ID_CRY_RED;
        char low[32];
        ToLowerCopy(raw, low, sizeof(low));
        if (std::strcmp(low, "none") == 0 || std::strcmp(low, "empty") == 0) return ITEMID::ID_NONE;
        if (std::strcmp(low, "soda") == 0 || std::strcmp(low, "heal") == 0 || std::strcmp(low, "small") == 0) return ITEMID::ID_HEAL_SMALL;
        if (std::strcmp(low, "pizza") == 0 || std::strcmp(low, "full") == 0) return ITEMID::ID_HEAL_FULL;
        if (std::strcmp(low, "shuriken") == 0 || std::strcmp(low, "missile") == 0) return ITEMID::ID_MISSILE;
        if (std::strcmp(low, "red") == 0 || std::strcmp(low, "cry_red") == 0 || std::strcmp(low, "redcrystal") == 0) return ITEMID::ID_CRY_RED;
        if (std::strcmp(low, "green") == 0 || std::strcmp(low, "cry_green") == 0 || std::strcmp(low, "greencrystal") == 0) return ITEMID::ID_CRY_GREEN;
        if (std::strcmp(low, "white") == 0 || std::strcmp(low, "cry_white") == 0 || std::strcmp(low, "whitecrystal") == 0) return ITEMID::ID_CRY_WHITE;
        if (std::strcmp(low, "orange") == 0 || std::strcmp(low, "cry_orange") == 0 || std::strcmp(low, "orangecrystal") == 0) return ITEMID::ID_CRY_ORANGE;
        if (std::strcmp(low, "antique") == 0) return ITEMID::ID_ANTIQUE;
        if (std::strcmp(low, "invincible") == 0) return ITEMID::ID_INVINCIBLE;
        if (std::strcmp(low, "comeback") == 0) return ITEMID::ID_COMEBACK;
        char* endPtr = nullptr;
        long val = std::strtol(raw, &endPtr, 10);
        if (endPtr && *endPtr == '\0' && val >= ITEMID::ID_NONE && val < ITEMID::ID_MAX)
            return static_cast<ITEMID::VALUE>(val);
        return ITEMID::ID_CRY_RED;
    }

    ENEMYID::VALUE ParseEnemyId(const char* raw)
    {
        if (!raw || !raw[0])
            return ENEMYID::ID_DUMMY;
        char low[48];
        ToLowerCopy(raw, low, sizeof(low));
        if (std::strcmp(low, "foot_sword") == 0 || std::strcmp(low, "foot") == 0) return ENEMYID::ID_FOOT_NINJA_SWORD;
        if (std::strcmp(low, "foot_staff") == 0) return ENEMYID::ID_FOOT_NINJA_STAFF;
        if (std::strcmp(low, "foot_archer") == 0) return ENEMYID::ID_FOOT_NINJA_ARCHER;
        if (std::strcmp(low, "foot_tech") == 0) return ENEMYID::ID_FOOT_TECH_NINJA;
        if (std::strcmp(low, "foot_sumo") == 0) return ENEMYID::ID_FOOT_SUMO_NINJA;
        if (std::strcmp(low, "foot_mech") == 0) return ENEMYID::ID_FOOT_GUNNER_FOOT_MECH;
        if (std::strcmp(low, "mouser") == 0) return ENEMYID::ID_MOUSER_ROBOT;
        if (std::strcmp(low, "karai") == 0) return ENEMYID::ID_KARAI;
        if (std::strcmp(low, "hun") == 0) return ENEMYID::ID_HUN_A;
        if (std::strcmp(low, "hun_b") == 0) return ENEMYID::ID_HUN_B;
        if (std::strcmp(low, "leatherhead") == 0) return ENEMYID::ID_LEATHER_HEAD;
        if (std::strcmp(low, "drako") == 0 || std::strcmp(low, "dorako") == 0) return ENEMYID::ID_DORAKO;
        if (std::strcmp(low, "slashuur") == 0) return ENEMYID::ID_SLASSHUR;
        if (std::strcmp(low, "shredder") == 0) return ENEMYID::ID_ULTIMATE_SHREDDER;
        char* endPtr = nullptr;
        long val = std::strtol(raw, &endPtr, 10);
        if (endPtr && *endPtr == '\0' && val > ENEMYID::ID_DUMMY && val < ENEMYID::ID_MAX)
            return static_cast<ENEMYID::VALUE>(val);
        return ENEMYID::ID_DUMMY;
    }

    void ApplyStagePlayParam(STAGEID::VALUE stageId, PLAYERID::VALUE charId, GAMETYPES::COSTUME costume)
    {
        CGamePlayParam& pp = CGameData::PlayParam();
        pp.Clear();
        pp.SetAreaPlaymode(CGamePlayParam::AREAPLAYMODE_ONE_STAGE);
        pp.SetStage(stageId);
        pp.ClearPlayer();
        pp.AddPlayerCharacter(0, charId, costume);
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
            if (s_liveMod.liveCopyPath[0])
                DeleteFileA(s_liveMod.liveCopyPath);
            s_liveMod.liveCopyPath[0] = '\0';
        }
    }

    bool LoadLiveMod(const char* dllPath, char* outErr, size_t errCap)
    {
        if (!dllPath || !dllPath[0])
        {
            std::snprintf(outErr, errCap, "empty dll path");
            return false;
        }

        DWORD attrs = GetFileAttributesA(dllPath);
        if (attrs == INVALID_FILE_ATTRIBUTES)
        {
            std::snprintf(outErr, errCap, "dll file not found");
            return false;
        }

        UnloadLiveMod();

        unsigned int nextGen = s_liveMod.generation + 1;
        char copyBuf[PATH_CAP];
        std::snprintf(copyBuf, sizeof(copyBuf), "%s.live_%u.dll", dllPath, nextGen);
        if (!CopyFileA(dllPath, copyBuf, FALSE))
        {
            std::snprintf(outErr, errCap, "failed to shadow-copy dll");
            return false;
        }

        HMODULE hMod = LoadLibraryA(copyBuf);
        if (!hMod)
        {
            DeleteFileA(copyBuf);
            std::snprintf(outErr, errCap, "LoadLibrary failed");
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
            std::snprintf(outErr, errCap, "TMNT2DevMod_OnLoad returned false");
            return false;
        }

        s_liveMod.hModule = hMod;
        s_liveMod.pUserState = pUserState;
        s_liveMod.pfnOnLoad = pfnOnLoad;
        s_liveMod.pfnOnFrame = pfnOnFrame;
        s_liveMod.pfnOnRender = pfnOnRender;
        s_liveMod.pfnOnUnload = pfnOnUnload;
        std::snprintf(s_liveMod.sourcePath, sizeof(s_liveMod.sourcePath), "%s", dllPath);
        std::snprintf(s_liveMod.liveCopyPath, sizeof(s_liveMod.liveCopyPath), "%s", copyBuf);
        s_liveMod.generation = nextGen;
        CPCCrashReporter::Breadcrumb("DEVBRIDGE dll_reloaded gen=%u path=%s", nextGen, dllPath);
        return true;
    }

    bool SaveWindowToBmp(const char* outPath, int* pOutW, int* pOutH, char* outErr, size_t errCap)
    {
        HWND hWnd = CPCSpecific::m_hWnd;
        if (!hWnd)
        {
            std::snprintf(outErr, errCap, "window handle is null");
            return false;
        }

        RECT rc = {};
        if (!GetClientRect(hWnd, &rc))
        {
            std::snprintf(outErr, errCap, "GetClientRect failed");
            return false;
        }

        int width = rc.right - rc.left;
        int height = rc.bottom - rc.top;
        if (width <= 0 || height <= 0)
        {
            std::snprintf(outErr, errCap, "invalid client rect");
            return false;
        }

        HDC hDcScr = GetDC(nullptr);
        if (!hDcScr)
        {
            std::snprintf(outErr, errCap, "GetDC failed");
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

            unsigned char* pixels = static_cast<unsigned char*>(std::malloc(imgSize));
            if (pixels)
            {
                if (GetDIBits(hMemDc, hBmp, 0, static_cast<UINT>(height), pixels,
                              reinterpret_cast<BITMAPINFO*>(&bih), DIB_RGB_COLORS) > 0)
                {
                    BITMAPFILEHEADER bfh = {};
                    bfh.bfType = 0x4D42;
                    bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
                    bfh.bfSize = bfh.bfOffBits + imgSize;

                    FILE* fp = std::fopen(outPath, "wb");
                    if (fp)
                    {
                        std::fwrite(&bfh, sizeof(bfh), 1, fp);
                        std::fwrite(&bih, sizeof(bih), 1, fp);
                        std::fwrite(pixels, 1, imgSize, fp);
                        std::fclose(fp);
                        ok = true;
                    }
                    else
                    {
                        std::snprintf(outErr, errCap, "failed to open output bmp");
                    }
                }
                else
                {
                    std::snprintf(outErr, errCap, "GetDIBits failed");
                }
                std::free(pixels);
            }
            else
            {
                std::snprintf(outErr, errCap, "malloc failed");
            }

            SelectObject(hMemDc, hOld);
        }
        else
        {
            std::snprintf(outErr, errCap, "CreateCompatibleBitmap failed");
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

    void ExecuteJobOnMainThread(const DEVBRIDGE_HTTP_REQUEST* pReq, DEVBRIDGE_HTTP_RESPONSE* pResp)
    {
        pResp->statusCode = 200;
        JsonWriter jw;
        jw.Init(pResp->body, sizeof(pResp->body));
        const char* p = pReq->path;

        if (std::strcmp(p, "/ping") == 0)
        {
            jw.AppendFmt("{\"ok\":true,\"apiVersion\":%u,\"pid\":%lu,\"port\":%u,\"overrideEnabled\":%s,\"overrideDir\":\"",
                         TMNT2_DEVMOD_API_VERSION,
                         static_cast<unsigned long>(GetCurrentProcessId()),
                         static_cast<unsigned int>(s_port),
                         s_bOverrideEnabled ? "true" : "false");
            jw.AppendEscaped(s_overrideDir);
            jw.AppendFmt("\",\"dllLoaded\":%s,\"dllGen\":%u}",
                         s_liveMod.hModule ? "true" : "false",
                         s_liveMod.generation);
            return;
        }

        if (std::strcmp(p, "/state") == 0)
        {
            CGameStage* pStage = CGameStage::GetCurrent();
            STAGEID::VALUE stageId = pStage ? CGameData::PlayParam().GetStage() : STAGEID::ID_NONE;
            int32 waterMat = 0, waterTri = 0;
            bool waterBroken = false;
            CEnhancedGraphics::GetWaterStats(&waterMat, &waterTri, &waterBroken);
            float fps = 0.0f, postMs = 0.0f, waterMs = 0.0f;
            CEnhancedGraphics::GetLastPerf(&fps, &postMs, &waterMs);

            jw.AppendFmt("{\"ok\":true,\"stageId\":%d,\"stageName\":\"%s\",\"fps\":%.2f,\"players\":[",
                         static_cast<int>(stageId), StageIdToName(stageId), fps);

            if (pStage)
            {
                int32 numPlayers = CGameProperty::GetPlayerNum();
                bool first = true;
                for (int32 i = 0; i < numPlayers; ++i)
                {
                    IGamePlayer* pl = CGameProperty::Player(i);
                    if (!pl) continue;
                    RwV3d pos = {};
                    pl->GetPosition(&pos);
                    jw.AppendFmt("%s{\"index\":%d,\"id\":%d,\"hp\":%d,\"hpMax\":%d,\"pos\":[%.3f,%.3f,%.3f]}",
                                 first ? "" : ",", i, static_cast<int>(pl->GetCurrentCharacterID()),
                                 pl->GetHP(), pl->GetHPMax(), pos.x, pos.y, pos.z);
                    first = false;
                }
            }

            jw.AppendFmt("],\"enemyCount\":%d,"
                         "\"enhancedGraphics\":{\"available\":%s,\"enabled\":%s,\"preset\":\"%s\",\"waterMaterials\":%d,\"waterTriangles\":%d,\"waterBroken\":%s},"
                         "\"coolLighting\":{\"available\":%s,\"enabled\":%s,\"mood\":\"%s\",\"activeLights\":%d},"
                         "\"combatLab\":{\"active\":%s,\"playing\":%s,\"alive\":%d},"
                         "\"override\":{\"enabled\":%s,\"dir\":\"",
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
                         s_bOverrideEnabled ? "true" : "false");
            jw.AppendEscaped(s_overrideDir);
            jw.AppendFmt("\",\"hitCount\":%u},\"dll\":{\"loaded\":%s,\"path\":\"",
                         s_overrideHitCount, s_liveMod.hModule ? "true" : "false");
            jw.AppendEscaped(s_liveMod.sourcePath);
            jw.AppendFmt("\",\"gen\":%u}}", s_liveMod.generation);
            return;
        }

        if (std::strcmp(p, "/reload/graphics") == 0)
        {
            CEnhancedGraphics::ReloadIni();
            s_bDirtyPaint = true;
            SetResp(pResp, 200, "{\"ok\":true,\"reloaded\":\"graphics\"}");
            return;
        }

        if (std::strcmp(p, "/reload/lighting") == 0)
        {
            CCoolLighting::ReloadIni();
            s_bDirtyPaint = true;
            SetResp(pResp, 200, "{\"ok\":true,\"reloaded\":\"lighting\"}");
            return;
        }

        if (std::strcmp(p, "/reload/shaders") == 0)
        {
            char dir[PATH_CAP];
            if (!GetQueryParam(pReq->query, "dir", dir, sizeof(dir)) || !dir[0])
            {
                char exeDir[PATH_CAP];
                GetExeDir(exeDir, sizeof(exeDir));
                std::snprintf(dir, sizeof(dir), "%s\\eg_shaders", exeDir);
            }
            char report[256] = {};
            bool ok = CEnhancedGraphics::ReloadShadersFromDirectory(dir, report, sizeof(report));
            if (ok)
                s_bDirtyPaint = true;
            pResp->statusCode = ok ? 200 : 400;
            jw.AppendFmt("{\"ok\":%s,\"dir\":\"", ok ? "true" : "false");
            jw.AppendEscaped(dir);
            jw.Append("\",\"report\":\"");
            jw.AppendEscaped(report);
            jw.Append("\"}");
            return;
        }

        if (std::strcmp(p, "/graphics/set") == 0)
        {
            char val[64], key[128];
            if (GetQueryParam(pReq->query, "enabled", val, sizeof(val)))
            {
                CEnhancedGraphics::SetEnhanced(std::atoi(val) != 0);
                s_bDirtyPaint = true;
                SetResp(pResp, 200, "{\"ok\":true}");
                return;
            }
            if (GetQueryParam(pReq->query, "preset", val, sizeof(val)))
            {
                int pr = std::atoi(val);
                if (pr >= 0 && pr < CEnhancedGraphics::PRESET_NUM)
                {
                    CEnhancedGraphics::SetPreset(static_cast<CEnhancedGraphics::PRESET>(pr));
                    s_bDirtyPaint = true;
                    SetResp(pResp, 200, "{\"ok\":true}");
                    return;
                }
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"invalid preset\"}");
                return;
            }
            if (GetQueryParam(pReq->query, "key", key, sizeof(key)) && GetQueryParam(pReq->query, "value", val, sizeof(val)))
            {
                int32 k = CEnhancedGraphics::FindKey(key);
                if (k >= 0)
                {
                    CEnhancedGraphics::SetKeyValue(k, static_cast<float>(std::atof(val)));
                    s_bDirtyPaint = true;
                    SetResp(pResp, 200, "{\"ok\":true}");
                    return;
                }
                SetResp(pResp, 404, "{\"ok\":false,\"error\":\"unknown graphics key\"}");
                return;
            }
            SetResp(pResp, 400, "{\"ok\":false,\"error\":\"expected key+value, enabled, or preset\"}");
            return;
        }

        if (std::strcmp(p, "/lighting/set") == 0)
        {
            char val[64], key[128];
            if (GetQueryParam(pReq->query, "enabled", val, sizeof(val)))
            {
                CCoolLighting::SetOn(std::atoi(val) != 0);
                s_bDirtyPaint = true;
                SetResp(pResp, 200, "{\"ok\":true}");
                return;
            }
            if (GetQueryParam(pReq->query, "key", key, sizeof(key)) && GetQueryParam(pReq->query, "value", val, sizeof(val)))
            {
                int idx = -1;
                char* endPtr = nullptr;
                long parsed = std::strtol(key, &endPtr, 10);
                if (endPtr && *endPtr == '\0' && parsed >= 0 && parsed < CCoolLighting::KEY_NUM)
                {
                    idx = static_cast<int>(parsed);
                }
                else
                {
                    for (int i = 0; i < CCoolLighting::KEY_NUM; ++i)
                    {
                        if (_stricmp(CCoolLighting::GetKeyName(i), key) == 0)
                        {
                            idx = i;
                            break;
                        }
                    }
                }
                if (idx >= 0)
                {
                    CCoolLighting::SetKeyValue(idx, static_cast<float>(std::atof(val)));
                    s_bDirtyPaint = true;
                    SetResp(pResp, 200, "{\"ok\":true}");
                    return;
                }
                SetResp(pResp, 404, "{\"ok\":false,\"error\":\"unknown lighting key\"}");
                return;
            }
            SetResp(pResp, 400, "{\"ok\":false,\"error\":\"expected key+value or enabled\"}");
            return;
        }

        if (std::strcmp(p, "/difficulty/set") == 0)
        {
            char val[64], settingStr[64];
            GAMETYPES::DIFFICULTY diff = CGameData::Option().Play().GetDifficulty();
            if (GetQueryParam(pReq->query, "preset", val, sizeof(val)))
            {
                int pr = std::atoi(val);
                if (pr >= 0 && pr < CDebugDifficulty::PRESET_NUM)
                {
                    CDebugDifficulty::SetPreset(static_cast<CDebugDifficulty::PRESET>(pr), diff);
                    CDebugDifficulty::RefreshLiveEnemies();
                    SetResp(pResp, 200, "{\"ok\":true}");
                    return;
                }
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"invalid difficulty preset\"}");
                return;
            }
            if (GetQueryParam(pReq->query, "setting", settingStr, sizeof(settingStr)) &&
                GetQueryParam(pReq->query, "value", val, sizeof(val)))
            {
                int s = std::atoi(settingStr);
                if (s >= 0 && s < CDebugDifficulty::SETTING_NUM)
                {
                    CDebugDifficulty::SetCustomValue(static_cast<CDebugDifficulty::SETTING>(s),
                                                     static_cast<float>(std::atof(val)), diff);
                    CDebugDifficulty::RefreshLiveEnemies();
                    SetResp(pResp, 200, "{\"ok\":true}");
                    return;
                }
            }
            SetResp(pResp, 400, "{\"ok\":false,\"error\":\"expected setting+value or preset\"}");
            return;
        }

        if (std::strcmp(p, "/stage/warp") == 0)
        {
            char stageStr[64], charStr[64], costumeStr[64];
            if (!GetQueryParam(pReq->query, "stage", stageStr, sizeof(stageStr)))
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"missing stage param\"}");
                return;
            }
            STAGEID::VALUE stageId = ParseStageId(stageStr);
            if (stageId == STAGEID::ID_NONE)
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"unknown stage\"}");
                return;
            }
            PLAYERID::VALUE charId = PLAYERID::ID_LEO;
            GAMETYPES::COSTUME costume = GAMETYPES::COSTUME_NONE;
            if (GetQueryParam(pReq->query, "char", charStr, sizeof(charStr)) && charStr[0])
                charId = ParsePlayerId(charStr, &costume);
            else if (CGameStage::GetCurrent() && CGameProperty::GetPlayerNum() > 0 && CGameProperty::Player(0))
                charId = CGameProperty::Player(0)->GetCurrentCharacterID();
            if (GetQueryParam(pReq->query, "costume", costumeStr, sizeof(costumeStr)) && costumeStr[0])
                costume = ParseCostume(costumeStr, costume);

            s_bPendingWarp = true;
            s_bWarpToCombatLab = false;
            s_warpStageId = stageId;
            s_warpCharId = charId;
            s_warpCostume = costume;

            if (CCombatLab::IsPlaying())
                CCombatLab::RequestExit();

            jw.AppendFmt("{\"ok\":true,\"stageId\":%d,\"stageName\":\"%s\",\"charId\":%d,\"costume\":%d}",
                         static_cast<int>(stageId), StageIdToName(stageId),
                         static_cast<int>(charId), static_cast<int>(costume));
            return;
        }

        if (std::strcmp(p, "/stage/reload") == 0)
        {
            if (CCombatLab::IsPlaying())
            {
                CCombatLab::RequestRestart();
                SetResp(pResp, 200, "{\"ok\":true,\"mode\":\"combatlab\"}");
                return;
            }
            if (!CGameStage::GetCurrent())
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"no active stage\"}");
                return;
            }
            HostRequestStageReload();
            SetResp(pResp, 200, "{\"ok\":true,\"mode\":\"stage\"}");
            return;
        }

        if (std::strcmp(p, "/combatlab/action") == 0)
        {
            char cmd[64];
            if (!GetQueryParam(pReq->query, "cmd", cmd, sizeof(cmd)))
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"missing cmd\"}");
                return;
            }
            if (std::strcmp(cmd, "reset") == 0) CCombatLab::ResetScenario();
            else if (std::strcmp(cmd, "spawn") == 0) CCombatLab::SpawnEnemies();
            else if (std::strcmp(cmd, "clear") == 0) CCombatLab::ClearEnemies();
            else if (std::strcmp(cmd, "god_on") == 0) CCombatLab::SetInfinitePlayerHP(true);
            else if (std::strcmp(cmd, "god_off") == 0) CCombatLab::SetInfinitePlayerHP(false);
            else if (std::strcmp(cmd, "ai_original") == 0) CCombatLab::SetAIModeValue(CCombatLab::AIMODE_ORIGINAL);
            else if (std::strcmp(cmd, "ai_passive") == 0) CCombatLab::SetAIModeValue(CCombatLab::AIMODE_PASSIVE);
            else if (std::strcmp(cmd, "ai_aggressive") == 0) CCombatLab::SetAIModeValue(CCombatLab::AIMODE_AGGRESSIVE);
            else
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"unknown combatlab cmd\"}");
                return;
            }
            SetResp(pResp, 200, "{\"ok\":true}");
            return;
        }

        if (std::strcmp(p, "/override/set") == 0)
        {
            char dir[PATH_CAP];
            if (!GetQueryParam(pReq->query, "dir", dir, sizeof(dir)))
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"missing dir\"}");
                return;
            }
            EnterCriticalSection(&s_overrideCs);
            std::snprintf(s_overrideDir, sizeof(s_overrideDir), "%s", dir);
            s_bOverrideEnabled = (dir[0] != '\0');
            LeaveCriticalSection(&s_overrideCs);
            jw.AppendFmt("{\"ok\":true,\"enabled\":%s,\"dir\":\"", s_bOverrideEnabled ? "true" : "false");
            jw.AppendEscaped(dir);
            jw.Append("\"}");
            return;
        }

        if (std::strcmp(p, "/override/list") == 0)
        {
            EnterCriticalSection(&s_overrideCs);
            jw.AppendFmt("{\"ok\":true,\"enabled\":%s,\"dir\":\"", s_bOverrideEnabled ? "true" : "false");
            jw.AppendEscaped(s_overrideDir);
            jw.AppendFmt("\",\"hitCount\":%u,\"hits\":[", s_overrideHitCount);
            size_t start = (s_overrideHitHead + MAX_OVERRIDE_HISTORY - s_overrideHitStored) % MAX_OVERRIDE_HISTORY;
            for (size_t i = 0; i < s_overrideHitStored; ++i)
            {
                if (i > 0) jw.Append(",");
                size_t idx = (start + i) % MAX_OVERRIDE_HISTORY;
                jw.Append("\"");
                jw.AppendEscaped(s_overrideHits[idx]);
                jw.Append("\"");
            }
            jw.Append("]}");
            LeaveCriticalSection(&s_overrideCs);
            return;
        }

        if (std::strcmp(p, "/dll/reload") == 0)
        {
            char dllPath[PATH_CAP];
            if (!GetQueryParam(pReq->query, "path", dllPath, sizeof(dllPath)) || !dllPath[0])
                std::snprintf(dllPath, sizeof(dllPath), "%s", s_liveMod.sourcePath);
            char err[128] = {};
            if (LoadLiveMod(dllPath, err, sizeof(err)))
            {
                jw.AppendFmt("{\"ok\":true,\"gen\":%u,\"path\":\"", s_liveMod.generation);
                jw.AppendEscaped(s_liveMod.sourcePath);
                jw.Append("\"}");
            }
            else
            {
                pResp->statusCode = 400;
                jw.Append("{\"ok\":false,\"error\":\"");
                jw.AppendEscaped(err);
                jw.Append("\"}");
            }
            return;
        }

        if (std::strcmp(p, "/dll/unload") == 0)
        {
            UnloadLiveMod();
            SetResp(pResp, 200, "{\"ok\":true,\"loaded\":false}");
            return;
        }

        if (std::strcmp(p, "/graphics/keys") == 0)
        {
            int32 cnt = CEnhancedGraphics::GetKeyCount();
            jw.Append("{\"ok\":true,\"keys\":[");
            for (int32 i = 0; i < cnt; ++i)
            {
                if (i > 0) jw.Append(",");
                jw.Append("{\"name\":\"");
                jw.AppendEscaped(CEnhancedGraphics::GetKeyName(i));
                jw.AppendFmt("\",\"value\":%.4f,\"min\":%.4f,\"max\":%.4f,\"bool\":%s}",
                             CEnhancedGraphics::GetKeyValue(i),
                             CEnhancedGraphics::GetKeyMin(i),
                             CEnhancedGraphics::GetKeyMax(i),
                             CEnhancedGraphics::IsKeyBool(i) ? "true" : "false");
            }
            jw.Append("]}");
            return;
        }

        if (std::strcmp(p, "/lighting/keys") == 0)
        {
            jw.Append("{\"ok\":true,\"keys\":[");
            for (int i = 0; i < CCoolLighting::KEY_NUM; ++i)
            {
                if (i > 0) jw.Append(",");
                jw.AppendFmt("{\"index\":%d,\"name\":\"", i);
                jw.AppendEscaped(CCoolLighting::GetKeyName(i));
                jw.AppendFmt("\",\"value\":%.4f,\"min\":%.4f,\"max\":%.4f,\"bool\":%s}",
                             CCoolLighting::GetKeyValue(i),
                             CCoolLighting::GetKeyMin(i),
                             CCoolLighting::GetKeyMax(i),
                             CCoolLighting::IsKeyBool(i) ? "true" : "false");
            }
            jw.Append("]}");
            return;
        }

        if (std::strcmp(p, "/spawn/box") == 0)
        {
            CGameStage* pStage = CGameStage::GetCurrent();
            if (!pStage || CGameProperty::GetPlayerNum() <= 0 || !CGameProperty::Player(0))
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"no active player\"}");
                return;
            }

            char itemStr[64], val[64];
            ITEMID::VALUE itemId = ITEMID::ID_CRY_RED;
            if (GetQueryParam(pReq->query, "item", itemStr, sizeof(itemStr)) && itemStr[0])
                itemId = ParseItemId(itemStr);

            float dx = 2.0f, dy = 0.5f, dz = 0.0f;
            if (GetQueryParam(pReq->query, "dx", val, sizeof(val))) dx = static_cast<float>(std::atof(val));
            if (GetQueryParam(pReq->query, "dy", val, sizeof(val))) dy = static_cast<float>(std::atof(val));
            if (GetQueryParam(pReq->query, "dz", val, sizeof(val))) dz = static_cast<float>(std::atof(val));

            RwV3d pos = {};
            CGameProperty::Player(0)->GetPosition(&pos);
            pos.x += dx;
            pos.y += dy;
            pos.z += dz;

            GIMMICKID::VALUE gid = GIMMICKID::ID_N_ITEM;
            int32 subId = 0;
            const char* kind = "item_direct";
            bool bUseBox = false;

            CModel* pProbe = CModelManager::CreateModel("box");
            if (pProbe)
            {
                CModelManager::DestroyModel(pProbe);
                gid = GIMMICKID::ID_N_ITEMBX;
                subId = 0;
                kind = "box";
                bUseBox = true;
            }
            else
            {
                pProbe = CModelManager::CreateModel("vase");
                if (pProbe)
                {
                    CModelManager::DestroyModel(pProbe);
                    gid = GIMMICKID::ID_N_ITEMBX;
                    subId = 1;
                    kind = "vase";
                    bUseBox = true;
                }
            }

            if (!bUseBox && itemId == ITEMID::ID_NONE)
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"no box or vase model in stage\"}");
                return;
            }

            GIMMICKPARAM::GIMMICK_ITEMBOX param = {};
            param.m_id = gid;
            param.m_subid = subId;
            unsigned int seq = s_spawnSeq++;
            std::snprintf(param.m_szName, sizeof(param.m_szName), "GMNITEMBX_%04u", 1000u + (seq % 8999u));
            param.m_size = static_cast<int32>(sizeof(param));
            param.m_vPosition = pos;
            param.m_quat = { 0.0f, 0.0f, 0.0f, 1.0f };
            // Pass ID_MISSILE initially so changeItemBySituation() never clears crystals,
            // then force the requested itemId directly on the live CThrowingGimmick.
            param.m_nItem = bUseBox ? ITEMID::ID_MISSILE : itemId;

            CGimmick* pGimmick = CGimmickManager::Create(gid, subId, &param);
            if (!pGimmick)
            {
                SetResp(pResp, 500, "{\"ok\":false,\"error\":\"CGimmickManager::Create failed\"}");
                return;
            }
            if (bUseBox)
                static_cast<CThrowingGimmick*>(pGimmick)->ForceItem(itemId);

            jw.AppendFmt("{\"ok\":true,\"kind\":\"%s\",\"itemId\":%d,\"pos\":[%.2f,%.2f,%.2f],\"name\":\"%s\"}",
                         kind, static_cast<int>(itemId), pos.x, pos.y, pos.z, param.m_szName);
            return;
        }

        if (std::strcmp(p, "/spawn/item") == 0)
        {
            CGameStage* pStage = CGameStage::GetCurrent();
            if (!pStage || CGameProperty::GetPlayerNum() <= 0 || !CGameProperty::Player(0))
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"no active player\"}");
                return;
            }
            char itemStr[64], val[64];
            ITEMID::VALUE itemId = ITEMID::ID_CRY_RED;
            if (GetQueryParam(pReq->query, "item", itemStr, sizeof(itemStr)) && itemStr[0])
                itemId = ParseItemId(itemStr);
            if (itemId == ITEMID::ID_NONE)
                itemId = ITEMID::ID_CRY_RED;

            float dx = 2.0f, dy = 0.5f, dz = 0.0f;
            if (GetQueryParam(pReq->query, "dx", val, sizeof(val))) dx = static_cast<float>(std::atof(val));
            if (GetQueryParam(pReq->query, "dy", val, sizeof(val))) dy = static_cast<float>(std::atof(val));
            if (GetQueryParam(pReq->query, "dz", val, sizeof(val))) dz = static_cast<float>(std::atof(val));

            RwV3d pos = {};
            CGameProperty::Player(0)->GetPosition(&pos);
            pos.x += dx;
            pos.y += dy;
            pos.z += dz;

            GIMMICKPARAM::GIMMICK_ITEMBOX param = {};
            param.m_id = GIMMICKID::ID_N_ITEM;
            param.m_subid = 0;
            unsigned int seq = s_spawnSeq++;
            std::snprintf(param.m_szName, sizeof(param.m_szName), "DEVITEM_%04u", 1000u + (seq % 8999u));
            param.m_size = static_cast<int32>(sizeof(param));
            param.m_vPosition = pos;
            param.m_quat = { 0.0f, 0.0f, 0.0f, 1.0f };
            param.m_nItem = itemId;

            CGimmick* pGimmick = CGimmickManager::Create(GIMMICKID::ID_N_ITEM, 0, &param);
            if (!pGimmick)
            {
                SetResp(pResp, 500, "{\"ok\":false,\"error\":\"CGimmickManager::Create failed\"}");
                return;
            }
            jw.AppendFmt("{\"ok\":true,\"itemId\":%d,\"pos\":[%.2f,%.2f,%.2f]}",
                         static_cast<int>(itemId), pos.x, pos.y, pos.z);
            return;
        }

        if (std::strcmp(p, "/spawn/enemy") == 0)
        {
            CGameStage* pStage = CGameStage::GetCurrent();
            if (!pStage || CGameProperty::GetPlayerNum() <= 0 || !CGameProperty::Player(0))
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"no active player\"}");
                return;
            }
            char idStr[64], val[64];
            if (!GetQueryParam(pReq->query, "id", idStr, sizeof(idStr)) || !idStr[0])
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"missing enemy id\"}");
                return;
            }
            ENEMYID::VALUE idEnemy = ParseEnemyId(idStr);
            if (idEnemy == ENEMYID::ID_DUMMY)
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"unknown enemy id\"}");
                return;
            }
            int32 count = 1;
            if (GetQueryParam(pReq->query, "count", val, sizeof(val)))
                count = std::atoi(val);
            if (count < 1) count = 1;
            if (count > 6) count = 6;
            float dist = 4.0f;
            if (GetQueryParam(pReq->query, "dist", val, sizeof(val)))
                dist = static_cast<float>(std::atof(val));

            RwV3d origin = {};
            CGameProperty::Player(0)->GetPosition(&origin);
            float baseDir = CGameProperty::Player(0)->GetRotY();
            int32 spawned = 0;

            for (int32 i = 0; i < count; ++i)
            {
                float offset = (count > 1) ? ((static_cast<float>(i) - 0.5f * static_cast<float>(count - 1)) * 0.55f) : 0.0f;
                float dir = baseDir + offset;
                RwV3d pos = origin;
                pos.x += Math::Sin(dir) * dist;
                pos.z += Math::Cos(dir) * dist;
                pos.y = CWorldMap::GetMapHeight(&pos);

                ENEMYTYPES::CREATEINFO createInfo;
                std::memset(&createInfo, 0, sizeof(createInfo));
                createInfo.m_idEnemy = idEnemy;
                createInfo.m_vPosition = pos;
                createInfo.m_fDirection = Math::ATan2(origin.x - pos.x, origin.z - pos.z);
                createInfo.m_status = ENEMYTYPES::STATUS_IDLE;
                createInfo.m_iPattern = 0;
                createInfo.m_fRadius = 100.0f;

                CEnemy* pEnemy = CEnemy::New(&createInfo);
                if (!pEnemy)
                    break;
                pEnemy->Start();
                ++spawned;
            }

            jw.AppendFmt("{\"ok\":%s,\"spawned\":%d,\"enemyId\":%d}",
                         spawned > 0 ? "true" : "false", spawned, static_cast<int>(idEnemy));
            if (spawned == 0)
                pResp->statusCode = 400;
            return;
        }

        if (std::strcmp(p, "/player/set") == 0)
        {
            CGameStage* pStage = CGameStage::GetCurrent();
            if (!pStage || CGameProperty::GetPlayerNum() <= 0 || !CGameProperty::Player(0))
            {
                SetResp(pResp, 400, "{\"ok\":false,\"error\":\"no active player\"}");
                return;
            }
            IGamePlayer* pl = CGameProperty::Player(0);
            char val[64];
            if (GetQueryParam(pReq->query, "hp", val, sizeof(val)))
            {
                int32 targetHp = std::atoi(val);
                pl->AddHP(targetHp - pl->GetHP());
            }
            if (GetQueryParam(pReq->query, "god", val, sizeof(val)))
            {
                if (s_pDevGodStage != pStage)
                {
                    s_bDevGodMode = false;
                    s_pDevGodStage = pStage;
                }
                bool wantGod = (std::atoi(val) != 0);
                if (wantGod != s_bDevGodMode)
                {
                    if (wantGod) pStage->BeginPlayerNegateDamage();
                    else pStage->EndPlayerNegateDamager();
                    s_bDevGodMode = wantGod;
                }
            }
            RwV3d pos = {};
            pl->GetPosition(&pos);
            bool teleport = false;
            if (GetQueryParam(pReq->query, "x", val, sizeof(val))) { pos.x = static_cast<float>(std::atof(val)); teleport = true; }
            if (GetQueryParam(pReq->query, "y", val, sizeof(val))) { pos.y = static_cast<float>(std::atof(val)); teleport = true; }
            if (GetQueryParam(pReq->query, "z", val, sizeof(val))) { pos.z = static_cast<float>(std::atof(val)); teleport = true; }
            if (GetQueryParam(pReq->query, "dx", val, sizeof(val))) { pos.x += static_cast<float>(std::atof(val)); teleport = true; }
            if (GetQueryParam(pReq->query, "dy", val, sizeof(val))) { pos.y += static_cast<float>(std::atof(val)); teleport = true; }
            if (GetQueryParam(pReq->query, "dz", val, sizeof(val))) { pos.z += static_cast<float>(std::atof(val)); teleport = true; }
            if (teleport)
                pl->Relocation(&pos, pl->GetRotY(), false);

            pl->GetPosition(&pos);
            jw.AppendFmt("{\"ok\":true,\"hp\":%d,\"hpMax\":%d,\"god\":%s,\"pos\":[%.3f,%.3f,%.3f]}",
                         pl->GetHP(), pl->GetHPMax(),
                         (s_bDevGodMode && s_pDevGodStage == pStage) ? "true" : "false",
                         pos.x, pos.y, pos.z);
            return;
        }

        if (std::strcmp(p, "/hud/state") == 0)
        {
            jw.AppendFmt("{\"ok\":true,\"enabled\":%s,\"editorOpen\":%s,\"widescreenOptionsPanel\":%s,\"elements\":[",
                         CHudLayout::IsEnabled() ? "true" : "false",
                         CHudLayout::IsEditorOpen() ? "true" : "false",
                         CHudLayout::IsWidescreenOptionsPanelEnabled() ? "true" : "false");
            for (int32 i = 0; i < CHudLayout::ELEM_NUM; ++i)
            {
                CHudLayout::ELEMENT elem = static_cast<CHudLayout::ELEMENT>(i);
                const CHudLayout::CONFIG& c = CHudLayout::Config(elem);
                float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
                bool measured = CHudLayout::GetMeasuredBounds(elem, &x0, &y0, &x1, &y1);
                if (!measured)
                    CHudLayout::GetFallbackPreviewRect(elem, &x0, &y0, &x1, &y1);
                if (i > 0) jw.Append(",");
                jw.AppendFmt("{\"index\":%d,\"slug\":\"%s\",\"name\":\"%s\",\"anchor\":\"%s\",\"unstretch\":%s,\"visible\":%s,\"offsetX\":%.2f,\"offsetY\":%.2f,\"scale\":%.3f,\"measured\":%s,\"bounds\":[%.1f,%.1f,%.1f,%.1f]}",
                             static_cast<int>(i),
                             CHudLayout::GetElementSlug(elem),
                             CHudLayout::GetElementName(elem),
                             CHudLayout::GetAnchorName(c.m_anchor),
                             c.m_bUnstretch ? "true" : "false",
                             c.m_bVisible ? "true" : "false",
                             c.m_fOffsetX, c.m_fOffsetY, c.m_fScale,
                             measured ? "true" : "false", x0, y0, x1, y1);
            }
            jw.Append("]}");
            return;
        }

        if (std::strcmp(p, "/hud/set") == 0)
        {
            char val[64], elemStr[64];
            if (GetQueryParam(pReq->query, "enabled", val, sizeof(val)))
                CHudLayout::SetEnabled(std::atoi(val) != 0);
            if (GetQueryParam(pReq->query, "widescreen_options", val, sizeof(val)))
                CHudLayout::SetWidescreenOptionsPanelEnabled(std::atoi(val) != 0);
            if (GetQueryParam(pReq->query, "elem", elemStr, sizeof(elemStr)) && elemStr[0])
            {
                CHudLayout::ELEMENT elem = CHudLayout::ParseElement(elemStr);
                if (elem == CHudLayout::ELEM_NONE)
                {
                    SetResp(pResp, 400, "{\"ok\":false,\"error\":\"unknown hud element\"}");
                    return;
                }
                CHudLayout::CONFIG& c = CHudLayout::Config(elem);
                if (GetQueryParam(pReq->query, "anchor", val, sizeof(val))) c.m_anchor = CHudLayout::ParseAnchor(val, c.m_anchor);
                if (GetQueryParam(pReq->query, "unstretch", val, sizeof(val))) c.m_bUnstretch = (std::atoi(val) != 0);
                if (GetQueryParam(pReq->query, "visible", val, sizeof(val))) c.m_bVisible = (std::atoi(val) != 0);
                if (GetQueryParam(pReq->query, "x", val, sizeof(val))) c.m_fOffsetX = static_cast<float>(std::atof(val));
                if (GetQueryParam(pReq->query, "y", val, sizeof(val))) c.m_fOffsetY = static_cast<float>(std::atof(val));
                if (GetQueryParam(pReq->query, "scale", val, sizeof(val)))
                {
                    float s = static_cast<float>(std::atof(val));
                    if (s < 0.4f) s = 0.4f;
                    if (s > 2.5f) s = 2.5f;
                    c.m_fScale = s;
                }
            }
            s_bDirtyPaint = true;
            SetResp(pResp, 200, "{\"ok\":true}");
            return;
        }

        if (std::strcmp(p, "/hud/editor") == 0)
        {
            char val[32];
            bool open = !CHudLayout::IsEditorOpen();
            if (GetQueryParam(pReq->query, "open", val, sizeof(val)))
                open = (std::atoi(val) != 0);
            CHudLayout::SetEditorOpen(open);
            s_bDirtyPaint = true;
            jw.AppendFmt("{\"ok\":true,\"editorOpen\":%s}", open ? "true" : "false");
            return;
        }

        if (std::strcmp(p, "/hud/save") == 0)
        {
            bool ok = CHudLayout::SaveIni();
            pResp->statusCode = ok ? 200 : 500;
            jw.AppendFmt("{\"ok\":%s}", ok ? "true" : "false");
            return;
        }

        if (std::strcmp(p, "/hud/reset") == 0)
        {
            CHudLayout::ResetAll();
            s_bDirtyPaint = true;
            SetResp(pResp, 200, "{\"ok\":true}");
            return;
        }

        SetResp(pResp, 404, "{\"ok\":false,\"error\":\"unknown endpoint\"}");
    }

    void HandleHttpRequest(const DEVBRIDGE_HTTP_REQUEST* pReq, DEVBRIDGE_HTTP_RESPONSE* pResp)
    {
        if (std::strcmp(pReq->path, "/screenshot") == 0)
        {
            char outPath[PATH_CAP];
            if (!GetQueryParam(pReq->query, "out", outPath, sizeof(outPath)) || !outPath[0])
            {
                char exeDir[PATH_CAP];
                GetExeDir(exeDir, sizeof(exeDir));
                std::snprintf(outPath, sizeof(outPath), "%s\\TMNT2_dev_shot.bmp", exeDir);
            }

            HANDLE evt = CreateEventA(nullptr, TRUE, FALSE, nullptr);
            if (!evt)
            {
                SetResp(pResp, 500, "{\"ok\":false,\"error\":\"CreateEvent failed\"}");
                return;
            }

            EnterCriticalSection(&s_jobCs);
            std::snprintf(s_screenshot.outPath, sizeof(s_screenshot.outPath), "%s", outPath);
            s_screenshot.doneEvent = evt;
            s_screenshot.ok = false;
            s_screenshot.width = 0;
            s_screenshot.height = 0;
            s_screenshot.error[0] = '\0';
            s_screenshot.pending = true;
            LeaveCriticalSection(&s_jobCs);

            DWORD wait = WaitForSingleObject(evt, 5000);
            CloseHandle(evt);

            if (wait != WAIT_OBJECT_0)
            {
                SetResp(pResp, 504, "{\"ok\":false,\"error\":\"screenshot timed out\"}");
                return;
            }

            JsonWriter jw;
            jw.Init(pResp->body, sizeof(pResp->body));
            if (!s_screenshot.ok)
            {
                pResp->statusCode = 500;
                jw.Append("{\"ok\":false,\"error\":\"");
                jw.AppendEscaped(s_screenshot.error);
                jw.Append("\"}");
                return;
            }

            pResp->statusCode = 200;
            jw.Append("{\"ok\":true,\"path\":\"");
            jw.AppendEscaped(outPath);
            jw.AppendFmt("\",\"width\":%d,\"height\":%d}", s_screenshot.width, s_screenshot.height);
            return;
        }

        DEVBRIDGE_JOB job = {};
        job.pRequest = pReq;
        job.pResponse = pResp;
        SetResp(pResp, 504, "{\"ok\":false,\"error\":\"main thread timeout\"}");
        job.doneEvent = CreateEventA(nullptr, TRUE, FALSE, nullptr);
        if (!job.doneEvent)
        {
            SetResp(pResp, 500, "{\"ok\":false,\"error\":\"CreateEvent failed\"}");
            return;
        }

        bool enqueued = false;
        EnterCriticalSection(&s_jobCs);
        if (s_jobCount < static_cast<int>(MAX_JOB_QUEUE))
        {
            s_jobQueue[s_jobTail] = &job;
            s_jobTail = (s_jobTail + 1) % static_cast<int>(MAX_JOB_QUEUE);
            ++s_jobCount;
            enqueued = true;
        }
        LeaveCriticalSection(&s_jobCs);

        if (!enqueued)
        {
            CloseHandle(job.doneEvent);
            SetResp(pResp, 503, "{\"ok\":false,\"error\":\"job queue full\"}");
            return;
        }

        DWORD wait = WaitForSingleObject(job.doneEvent, 5000);
        if (wait != WAIT_OBJECT_0)
        {
            EnterCriticalSection(&s_jobCs);
            for (int i = 0; i < s_jobCount; ++i)
            {
                int idx = (s_jobHead + i) % static_cast<int>(MAX_JOB_QUEUE);
                if (s_jobQueue[idx] == &job)
                {
                    s_jobQueue[idx] = nullptr;
                    break;
                }
            }
            LeaveCriticalSection(&s_jobCs);
        }
        CloseHandle(job.doneEvent);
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
    s_jobHead = 0;
    s_jobTail = 0;
    s_jobCount = 0;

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
        char dir[PATH_CAP];
        if (pszOverride && pszOverride[0])
        {
            if (std::strlen(pszOverride) >= 2 && (pszOverride[1] == ':' || pszOverride[0] == '\\'))
            {
                std::snprintf(dir, sizeof(dir), "%s", pszOverride);
            }
            else
            {
                char exeDir[PATH_CAP];
                GetExeDir(exeDir, sizeof(exeDir));
                std::snprintf(dir, sizeof(dir), "%s\\%s", exeDir, pszOverride);
            }
        }
        else
        {
            char exeDir[PATH_CAP];
            GetExeDir(exeDir, sizeof(exeDir));
            std::snprintf(dir, sizeof(dir), "%s\\dev_override", exeDir);
        }

        EnterCriticalSection(&s_overrideCs);
        std::snprintf(s_overrideDir, sizeof(s_overrideDir), "%s", dir);
        s_bOverrideEnabled = true;
        LeaveCriticalSection(&s_overrideCs);
        CPCCrashReporter::Breadcrumb("DEVBRIDGE override_enabled dir=%s", dir);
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
                s_bootCharId = ParsePlayerId(pszChar, &s_bootCostume);
            const char* pszCostume = nullptr;
            if (CConfigure::CheckArgValue("devcostume", &pszCostume) && pszCostume && pszCostume[0])
                s_bootCostume = ParseCostume(pszCostume, s_bootCostume);
            CPCCrashReporter::Breadcrumb("DEVBRIDGE boot_stage=%s char=%d costume=%d",
                                         StageIdToName(id),
                                         static_cast<int>(s_bootCharId),
                                         static_cast<int>(s_bootCostume));
        }
    }

    const char* pszDll = nullptr;
    if (CConfigure::CheckArgValue("devdll", &pszDll) && pszDll && pszDll[0])
    {
        char err[128] = {};
        if (!LoadLiveMod(pszDll, err, sizeof(err)))
            CPCCrashReporter::Breadcrumb("DEVBRIDGE initial_dll_failed err=%s", err);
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
        while (s_jobCount > 0)
        {
            DEVBRIDGE_JOB* job = s_jobQueue[s_jobHead];
            s_jobQueue[s_jobHead] = nullptr;
            s_jobHead = (s_jobHead + 1) % static_cast<int>(MAX_JOB_QUEUE);
            --s_jobCount;
            if (job)
            {
                SetResp(job->pResponse, 503, "{\"ok\":false,\"error\":\"shutting down\"}");
                SetEvent(job->doneEvent);
            }
        }
        if (s_screenshot.pending && s_screenshot.doneEvent)
        {
            s_screenshot.pending = false;
            s_screenshot.ok = false;
            std::snprintf(s_screenshot.error, sizeof(s_screenshot.error), "shutting down");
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
        if (s_jobCount > 0)
        {
            job = s_jobQueue[s_jobHead];
            s_jobQueue[s_jobHead] = nullptr;
            s_jobHead = (s_jobHead + 1) % static_cast<int>(MAX_JOB_QUEUE);
            --s_jobCount;
        }
        LeaveCriticalSection(&s_jobCs);
        if (!job)
            break;

        ExecuteJobOnMainThread(job->pRequest, job->pResponse);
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
    char outPath[PATH_CAP] = {};
    HANDLE evt = nullptr;

    EnterCriticalSection(&s_jobCs);
    if (s_screenshot.pending)
    {
        doShot = true;
        std::snprintf(outPath, sizeof(outPath), "%s", s_screenshot.outPath);
        evt = s_screenshot.doneEvent;
        s_screenshot.pending = false;
    }
    LeaveCriticalSection(&s_jobCs);

    if (doShot && evt)
    {
        int w = 0, h = 0;
        char err[128] = {};
        bool ok = SaveWindowToBmp(outPath, &w, &h, err, sizeof(err));
        s_screenshot.ok = ok;
        s_screenshot.width = w;
        s_screenshot.height = h;
        std::snprintf(s_screenshot.error, sizeof(s_screenshot.error), "%s", err);
        SetEvent(evt);
    }
}

/*static*/ bool CPCDevBridge::IsActive(void)
{
    return s_bInitialized && CPCDevBridgeServer::IsRunning();
}

/*static*/ bool CPCDevBridge::HasPendingWarp(void)
{
    return s_bPendingWarp;
}

/*static*/ void CPCDevBridge::ServiceUnfocused(void)
{
    if (!s_bInitialized || !s_bCsInit)
        return;

    s_bDirtyPaint = false;

    for (;;)
    {
        DEVBRIDGE_JOB* job = nullptr;
        EnterCriticalSection(&s_jobCs);
        if (s_jobCount > 0)
        {
            job = s_jobQueue[s_jobHead];
            s_jobQueue[s_jobHead] = nullptr;
            s_jobHead = (s_jobHead + 1) % static_cast<int>(MAX_JOB_QUEUE);
            --s_jobCount;
        }
        LeaveCriticalSection(&s_jobCs);
        if (!job)
            break;

        ExecuteJobOnMainThread(job->pRequest, job->pResponse);
        SetEvent(job->doneEvent);
    }

    if (s_bDirtyPaint && CPCSpecific::m_hWnd)
    {
        s_bDirtyPaint = false;
        InvalidateRect(CPCSpecific::m_hWnd, nullptr, FALSE);
    }

    bool doShot = false;
    char outPath[PATH_CAP] = {};
    HANDLE evt = nullptr;

    EnterCriticalSection(&s_jobCs);
    if (s_screenshot.pending)
    {
        doShot = true;
        std::snprintf(outPath, sizeof(outPath), "%s", s_screenshot.outPath);
        evt = s_screenshot.doneEvent;
        s_screenshot.pending = false;
    }
    LeaveCriticalSection(&s_jobCs);

    if (doShot && evt)
    {
        int w = 0, h = 0;
        char err[128] = {};
        bool ok = SaveWindowToBmp(outPath, &w, &h, err, sizeof(err));
        s_screenshot.ok = ok;
        s_screenshot.width = w;
        s_screenshot.height = h;
        std::snprintf(s_screenshot.error, sizeof(s_screenshot.error), "%s", err);
        SetEvent(evt);
    }
}

/*static*/ bool CPCDevBridge::TryReadOverrideFile(const char* pszLogicalPath, uint8** ppOutBuff, uint32* pOutSize)
{
    if (!s_bOverrideEnabled || !ppOutBuff || !pOutSize)
        return false;

    char rel[260];
    if (!NormalizeRelativePath(pszLogicalPath, rel, sizeof(rel)))
        return false;

    char fullPath[PATH_CAP];
    EnterCriticalSection(&s_overrideCs);
    std::snprintf(fullPath, sizeof(fullPath), "%s\\%s", s_overrideDir, rel);
    LeaveCriticalSection(&s_overrideCs);

    FILE* fp = std::fopen(fullPath, "rb");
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
    std::snprintf(s_overrideHits[s_overrideHitHead], sizeof(s_overrideHits[0]), "%s", rel);
    s_overrideHitHead = (s_overrideHitHead + 1) % MAX_OVERRIDE_HISTORY;
    if (s_overrideHitStored < MAX_OVERRIDE_HISTORY)
        ++s_overrideHitStored;
    LeaveCriticalSection(&s_overrideCs);

    CPCCrashReporter::Breadcrumb("DEVBRIDGE override_hit %s (%u bytes)", rel, uSize);
    return true;
}

/*static*/ bool CPCDevBridge::ConsumeStageLaunchRequest(void)
{
    if (!s_bPendingBootStage)
        return false;
    s_bPendingBootStage = false;
    ApplyStagePlayParam(s_bootStageId, s_bootCharId, s_bootCostume);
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
        ApplyStagePlayParam(s_warpStageId, s_warpCharId, s_warpCostume);
    return true;
}

#endif /* defined(TMNT2_DEBUG_TOOLS) */
