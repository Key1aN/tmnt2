#pragma once
#include <cstdio>
#include <cstdarg>
#include <string>
#include <vector>
// host test: the router log goes to memory (and stdout with CCA_VERBOSE)
struct CPCDebugLogFile
{
    static std::vector<std::string> s_lines;
    explicit CPCDebugLogFile(const char*) {}
    void Write(const char* f, ...) { char b[512]; va_list a; va_start(a, f); std::vsnprintf(b, sizeof(b), f, a); va_end(a); s_lines.push_back(b); }
    void FlushIfDue(void) {}
    void Flush(void) {}
};
