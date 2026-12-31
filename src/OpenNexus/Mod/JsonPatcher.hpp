#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <unordered_map>
#include <vector>

namespace opennexus {

struct JsonFieldConflict {
    std::string file;
    std::string jsonPointer;
    std::string losingMod;
    std::string winningMod;
};

class JsonPatcher {
public:
    // Recursively merges `patch` onto `base`:
    //  - Objects merge field-by-field; overwriting a scalar/different value records a conflict if owned by another mod.
    //  - Arrays of objects with string "id" merge/override per "id"; {"$id": ..., "$delete": true} or {"id": ..., "$delete": true} deletes.
    //  - Plain arrays replace or append cleanly.
    static void DeepMergeById(
        nlohmann::ordered_json& base,
        const nlohmann::json& patch,
        const std::string& layerName,
        const std::string& virtualPath,
        std::unordered_map<std::string, std::string>& fieldOwners,
        std::vector<JsonFieldConflict>& outConflicts,
        const std::string& pointer = "");

    static void MigratePatchJson(
        nlohmann::json& json,
        const std::string& fromApi,
        const std::string& toApi);
};

} // namespace opennexus
