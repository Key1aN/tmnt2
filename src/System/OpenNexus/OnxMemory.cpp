#include "OnxMemory.hpp"

#include <cstdlib>

COnxMemory::COnxMemory(void) {
    CMemory::m_pThis = this;
}

COnxMemory::~COnxMemory(void) {
    if (CMemory::m_pThis == this) {
        CMemory::m_pThis = nullptr;
    }
}

void* COnxMemory::RepAlloc(size_t size, const char*, int) {
    return std::malloc(size ? size : 1);
}

void COnxMemory::RepFree(void* mem) {
    std::free(mem);
}

void* COnxMemory::RepRwAlloc(size_t size, uint32) {
    return std::malloc(size ? size : 1);
}

void COnxMemory::RepRwFree(void* mem) {
    std::free(mem);
}

void* COnxMemory::RepRwRealloc(void* mem, size_t size, uint32) {
    return std::realloc(mem, size ? size : 1);
}

void* COnxMemory::RepRwCalloc(size_t objSize, size_t size, uint32) {
    return std::calloc(objSize ? objSize : 1, size ? size : 1);
}

size_t COnxMemory::AllocatedSize(void) {
    return 0;
}
