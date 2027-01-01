#include "AdxFileData.hpp"
#include "Filename.hpp"

#if defined(TARGET_OPENNEXUS)
#include "System/OpenNexus/OnxFileManager.hpp"
#include <fstream>
#include <filesystem>
#endif


#define InRange(v, begin, end) \
    (((v) >= (begin)) && ((v) < (end)))


#define ToRange(v, begin) \
    ((v) - (begin))


static inline int32 GetPtFileID(int32 id)
{
    if (InRange(id, FILEID::COMMON_BEGIN, FILEID::COMMON_END))
        return ToRange(id, FILEID::COMMON_BEGIN);        

    if (InRange(id, FILEID::LANGUAGE_BEGIN, FILEID::LANGUAGE_END))
        return ToRange(id, FILEID::LANGUAGE_BEGIN);

    return -1;
};


static inline int32 GetPtID(int32 id)
{
    if (InRange(id, FILEID::COMMON_BEGIN, FILEID::COMMON_END))
        return 0;

    if (InRange(id, FILEID::LANGUAGE_BEGIN, FILEID::LANGUAGE_END))
        return 1;

    return -1;
};


/*static*/ char CAdxFileAccess::m_szLastFilename[ADXF_FNAME_MAX];
/*static*/ ADXF CAdxFileAccess::m_adxf = NULL;


/*static*/ bool CAdxFileAccess::IsExist(const char* pszFilename)
{
    ASSERT(std::strlen(pszFilename) < ADXF_FNAME_MAX);

#if defined(TARGET_OPENNEXUS)
    const auto resolved = COnxFileManager::ResolvePath(pszFilename);
    return !resolved.empty() && std::filesystem::exists(resolved);
#else
    char szFilename[ADXF_FNAME_MAX];
    std::strcpy(szFilename, pszFilename);
    CFilename::ConvPathPlatform(szFilename);

    ADXF adxf = ADXF_Open(szFilename, NULL);
    if (adxf != NULL)
    {
        ADXF_Stop(adxf);
        ADXF_Close(adxf);
        return true;
    };

    return false;
#endif
};


/*static*/ const char* CAdxFileAccess::GetLastFilename(void)
{
    return m_szLastFilename;
};


CAdxFileAccess::CAdxFileAccess(void)
: m_pBuff(nullptr)
, m_uSize(0)
{
    ;
};


CAdxFileAccess::~CAdxFileAccess(void)
{
    ASSERT(m_pBuff == nullptr);
};


bool CAdxFileAccess::Open(int32 id)
{
#if defined(TARGET_OPENNEXUS)
    const auto byId = COnxFileManager::ResolveById(id);
    if (!byId.empty())
    {
        const std::string s = byId.string();
        std::strncpy(m_szLastFilename, s.c_str(), ADXF_FNAME_MAX - 1);
        m_szLastFilename[ADXF_FNAME_MAX - 1] = '\0';
        std::ifstream ifs(byId, std::ios::binary | std::ios::ate);
        if (ifs.is_open())
        {
            const auto sz = ifs.tellg();
            if (sz > 0)
            {
                ifs.seekg(0, std::ios::beg);
                m_uSize = static_cast<uint32>(sz);
                m_pBuff = new uint8[m_uSize];
                ifs.read(reinterpret_cast<char*>(m_pBuff), static_cast<std::streamsize>(m_uSize));
                if (ifs.gcount() == static_cast<std::streamsize>(m_uSize))
                    return true;
                ReleaseBuff();
            }
        }
    }
    const char* name = CFilename::FullName(id);
    return name ? Open(name) : false;
#else
    int32 ptid = GetPtID(id);
    int32 fid = GetPtFileID(id);

    std::strcpy(m_szLastFilename, CFilename::FullName(id));

    m_adxf = ADXF_OpenAfs(ptid, fid);
    if (m_adxf != NULL)
    {
        Read();
        return true;
    };

    return false;
#endif
};


bool CAdxFileAccess::Open(const char* pszFilename)
{
#if defined(TARGET_OPENNEXUS)
    if (!pszFilename) return false;
    std::strncpy(m_szLastFilename, pszFilename, ADXF_FNAME_MAX - 1);
    m_szLastFilename[ADXF_FNAME_MAX - 1] = '\0';

    const auto resolved = COnxFileManager::ResolvePath(pszFilename);
    std::ifstream ifs(resolved, std::ios::binary | std::ios::ate);
    if (!ifs.is_open())
        return false;

    const auto sz = ifs.tellg();
    if (sz <= 0)
        return false;
    ifs.seekg(0, std::ios::beg);
    m_uSize = static_cast<uint32>(sz);
    m_pBuff = new uint8[m_uSize];
    ifs.read(reinterpret_cast<char*>(m_pBuff), static_cast<std::streamsize>(m_uSize));
    return ifs.gcount() == static_cast<std::streamsize>(m_uSize);
#else
    std::strcpy(m_szLastFilename, pszFilename);

    m_adxf = ADXF_Open(m_szLastFilename, NULL);
    if (m_adxf != NULL)
    {
        Read();
        return true;
    };

    return false;
#endif
};


void CAdxFileAccess::Read(void)
{
#if !defined(TARGET_OPENNEXUS)
    ASSERT(m_adxf != NULL);

    int32 fsizeSectors = ADXF_GetFsizeSct(m_adxf);
    int32 fsizeBytes = ADXF_GetFsizeByte(m_adxf);

    m_pBuff = new uint8[fsizeSectors * ADXF_DEF_SCT_SIZE];
    m_uSize = static_cast<uint32>(fsizeBytes);

    ADXF_ReadNw(m_adxf, fsizeSectors, m_pBuff);
#endif
};


void CAdxFileAccess::Close(void)
{
#if !defined(TARGET_OPENNEXUS)
    ASSERT(m_adxf != NULL);

    if (m_adxf != NULL)
    {
        ADXF_Close(m_adxf);
        m_adxf = NULL;
    };
#endif
};


void CAdxFileAccess::ReleaseBuff(void)
{
    if (m_pBuff != nullptr)
    {
        delete[] m_pBuff;
        m_pBuff = nullptr;
        
        m_uSize = 0;
    };
};


int32 CAdxFileAccess::GetStat(void) const
{
#if defined(TARGET_OPENNEXUS)
    return (m_pBuff != nullptr) ? ADXF_STAT_READEND : ADXF_STAT_ERROR;
#else
    if (m_adxf != NULL)
        return ADXF_GetStat(m_adxf);

    return ADXF_STAT_ERROR;
#endif
};


uint8* CAdxFileAccess::GetData(void)
{
    return m_pBuff;
};


const uint8* CAdxFileAccess::GetData(void) const
{
    return m_pBuff;
};


uint32 CAdxFileAccess::GetSize(void) const
{
    return m_uSize;
};