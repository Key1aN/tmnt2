#pragma once

#include "System/Common/Typedefs.hpp"
#include "System/Common/File/FileManager.hpp"
#include "Vfs/VirtualFileSystem.hpp"

#include <filesystem>

class COnxFileManager : public CFileManager {
public:
    explicit COnxFileManager(const std::filesystem::path& rootDir, bool safeMode);
    virtual ~COnxFileManager(void) override;
    virtual bool Start(void) override;
    virtual void Stop(void) override;
    virtual void Sync(void) override;
    virtual void ResetData(void) override;
    virtual void Error(const char* pszDescription) override;

    static opennexus::VirtualFileSystem* Vfs(void);
    static std::filesystem::path ResolvePath(const char* gamePath);
    static std::filesystem::path ResolveById(int32 id);
    static std::filesystem::path BaseDir(void);

private:
    std::filesystem::path m_rootDir;
    bool m_safeMode = false;
};
