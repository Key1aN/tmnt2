#include "Memory.hpp"
#include <cstdlib>


/*static*/ CMemory* CMemory::m_pThis = nullptr;


/*static*/ CMemory& CMemory::Instance(void)
{
    return *m_pThis;
};


/*static*/ void* CMemory::malloc(size_t size, const char* fname, int fline)
{
    if (!m_pThis)
        return std::malloc(size ? size : 1);
    void* mem = Instance().RepAlloc(size, fname, fline);
#ifdef _DEBUG
    if (mem == nullptr)
    {
        FATAL("Memory alloc request failed!\n\n"
              "bytes: %" PRIuPTR "\n"
              "file: %s\n"
              "line: %" PRIi32 "\n",
              size,
              fname,
              fline);
    };
#endif /* _DEBUG */
    return mem;
};


/*static*/ void CMemory::free(void* mem)
{
    if (!m_pThis)
    {
        std::free(mem);
        return;
    }
    Instance().RepFree(mem);
};


/*static*/ void* CMemory::rwmalloc(size_t size, uint32 hint)
{
    if (!m_pThis)
        return std::malloc(size ? size : 1);
    void* mem = Instance().RepRwAlloc(size, hint);
#ifdef _DEBUG
    if (mem == nullptr)
    {
        FATAL("Memory RW alloc request failed!\n\n"
              "bytes: %" PRIuPTR "\n"
              "hint: 0x%" PRIx32 "\n",
              size,
              hint);
    };
#endif /* _DEBUG */
    return mem;
};


/*static*/ void CMemory::rwfree(void* mem)
{
    if (!m_pThis)
    {
        std::free(mem);
        return;
    }
    Instance().RepRwFree(mem);
};


/*static*/ void* CMemory::rwrealloc(void* mem, size_t size, uint32 hint)
{
    if (!m_pThis)
        return std::realloc(mem, size ? size : 1);
    mem = Instance().RepRwRealloc(mem, size, hint);
#ifdef _DEBUG
    if (mem == nullptr)
    {
        FATAL("Memory RW realloc request failed!\n\n"
              "bytes: %" PRIuPTR "\n"
              "hint: 0x%" PRIx32 "\n",
              size,
              hint);
    };
#endif /* _DEBUG */
    return mem;
};


/*static*/ void* CMemory::rwcalloc(size_t objSize, size_t size, uint32 hint)
{
    if (!m_pThis)
        return std::calloc(objSize ? objSize : 1, size ? size : 1);
    void* mem = Instance().RepRwCalloc(objSize, size, hint);
#ifdef _DEBUG
    if (mem == nullptr)
    {
        FATAL("Memory RW calloc request failed!\n\n"
              "bytes: %" PRIuPTR "\n"
              "hint: 0x%" PRIx32 "\n",
              size,
              hint);
    };
#endif /* _DEBUG */
    return mem;
};


/*static*/ size_t CMemory::allocatedSize(void)
{
    if (!m_pThis)
        return 0;
    return Instance().AllocatedSize();
};