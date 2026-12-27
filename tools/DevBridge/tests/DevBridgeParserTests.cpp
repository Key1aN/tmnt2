#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    std::string EscapeJson(const std::string& s)
    {
        std::string out;
        for (size_t i = 0; i < s.size(); ++i)
        {
            unsigned char c = static_cast<unsigned char>(s[i]);
            switch (c)
            {
            case '\"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(static_cast<char>(c)); break;
            }
        }
        return out;
    }

    bool NormalizeRelativePath(const char* pszLogicalPath, std::string& outRel)
    {
        if (!pszLogicalPath || !pszLogicalPath[0])
            return false;
        if (pszLogicalPath[0] == '/' || pszLogicalPath[0] == '\\')
            return false;
        std::string norm;
        for (const char* p = pszLogicalPath; *p; ++p)
        {
            char c = (*p == '/') ? '\\' : *p;
            if (c == ':')
                return false;
            norm.push_back(c);
        }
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
        for (size_t i = 0; i < src.size(); ++i)
        {
            if (src[i] == '+')
                out.push_back(' ');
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
                    out.push_back(src[i]);
            }
            else
                out.push_back(src[i]);
        }
        return out;
    }
}

int main()
{
    std::string rel;
    assert(NormalizeRelativePath("common/stage/st42nb.lpac", rel));
    assert(rel == "common\\stage\\st42nb.lpac");
    assert(!NormalizeRelativePath("../TMNT2.exe", rel));
    assert(!NormalizeRelativePath("common/../../windows/system32/cmd.exe", rel));
    assert(!NormalizeRelativePath("C:/evil.lpac", rel));
    assert(!NormalizeRelativePath("/absolute/path.lpac", rel));
    assert(!NormalizeRelativePath("", rel));

    assert(EscapeJson("C:\\TMNT2\\a\"b\n") == "C:\\\\TMNT2\\\\a\\\"b\\n");
    assert(UrlDecode("C%3A%5Cfoo+bar%2Fbaz") == "C:\\foo bar/baz");

    std::puts("DevBridgeParserTests: ALL PASS");
    return 0;
}
