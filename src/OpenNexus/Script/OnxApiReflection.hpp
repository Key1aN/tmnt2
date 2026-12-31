#pragma once

#include <string>
#include <vector>

namespace opennexus {

struct OnxApiMethodDoc {
    std::string ns;          // e.g. "onx.player"
    std::string name;        // e.g. "get_hp"
    std::string params;      // Luau param list, e.g. "id: string"
    std::string returnType;  // Luau return type, e.g. "number"
    std::string description;
};

class OnxApiReflection {
public:
    static const std::vector<OnxApiMethodDoc>& GetApiDocs();
    static std::string GenerateLuauTypeDefs();
    static std::string GenerateSliceForTopic(const std::string& topic);
};

} // namespace opennexus
