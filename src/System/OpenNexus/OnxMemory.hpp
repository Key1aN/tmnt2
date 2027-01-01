#pragma once

#include "System/Common/Typedefs.hpp"
#include "System/Common/Memory.hpp"

class COnxMemory : public CMemory {
public:
    COnxMemory(void);
    virtual ~COnxMemory(void) override;
    virtual void* RepAlloc(size_t size, const char* fname, int fline) override;
    virtual void RepFree(void* mem) override;
    virtual void* RepRwAlloc(size_t size, uint32 hint) override;
    virtual void RepRwFree(void* mem) override;
    virtual void* RepRwRealloc(void* mem, size_t size, uint32 hint) override;
    virtual void* RepRwCalloc(size_t objSize, size_t size, uint32 hint) override;
    virtual size_t AllocatedSize(void) override;
};
