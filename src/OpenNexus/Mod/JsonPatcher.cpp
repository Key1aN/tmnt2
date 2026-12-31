#include "Mod/JsonPatcher.hpp"

#include "Core/SemVer.hpp"

namespace opennexus {

namespace {

bool IsIdObjectArray(const nlohmann::ordered_json& arr) {
    if (!arr.is_array() || arr.empty()) return false;
    for (const auto& el : arr) {
        if (!el.is_object() || !el.contains("id") || !el["id"].is_string()) return false;
    }
    return true;
}

bool IsIdObjectArray(const nlohmann::json& arr) {
    if (!arr.is_array() || arr.empty()) return false;
    for (const auto& el : arr) {
        if (!el.is_object() || !el.contains("id") || !el["id"].is_string()) return false;
    }
    return true;
}

} // namespace

void JsonPatcher::DeepMergeById(
    nlohmann::ordered_json& base,
    const nlohmann::json& patch,
    const std::string& layerName,
    const std::string& virtualPath,
    std::unordered_map<std::string, std::string>& fieldOwners,
    std::vector<JsonFieldConflict>& outConflicts,
    const std::string& pointer) {
    if (base.is_object() && patch.is_object()) {
        for (auto it = patch.begin(); it != patch.end(); ++it) {
            const std::string& k = it.key();
            if (k == "$delete") continue;
            const std::string childPtr = pointer + "/" + k;
            if (!base.contains(k)) {
                base[k] = it.value();
                fieldOwners[childPtr] = layerName;
            } else if ((base[k].is_object() && it.value().is_object()) ||
                       (IsIdObjectArray(base[k]) && IsIdObjectArray(it.value()))) {
                DeepMergeById(base[k], it.value(), layerName, virtualPath, fieldOwners, outConflicts, childPtr);
            } else {
                const bool changed = (base[k] != nlohmann::ordered_json(it.value()));
                auto ownerIt = fieldOwners.find(childPtr);
                if (changed && ownerIt != fieldOwners.end() && ownerIt->second != layerName && ownerIt->second != "base") {
                    outConflicts.push_back({virtualPath, childPtr, ownerIt->second, layerName});
                }
                base[k] = it.value();
                fieldOwners[childPtr] = layerName;
            }
        }
        return;
    }

    if (IsIdObjectArray(base) && IsIdObjectArray(patch)) {
        for (const auto& item : patch) {
            const std::string id = item["id"].get<std::string>();
            const bool shouldDelete = item.value("$delete", false);
            int foundIdx = -1;
            for (std::size_t i = 0; i < base.size(); ++i) {
                if (base[i].contains("id") && base[i]["id"].is_string() &&
                    base[i]["id"].get<std::string>() == id) {
                    foundIdx = static_cast<int>(i);
                    break;
                }
            }
            const std::string itemPtr = pointer + "[id=" + id + "]";
            if (shouldDelete) {
                if (foundIdx >= 0) {
                    base.erase(base.begin() + foundIdx);
                }
                continue;
            }
            if (foundIdx >= 0) {
                DeepMergeById(base[static_cast<std::size_t>(foundIdx)], item, layerName, virtualPath,
                              fieldOwners, outConflicts, itemPtr);
            } else {
                base.push_back(nlohmann::ordered_json(item));
                fieldOwners[itemPtr] = layerName;
            }
        }
        return;
    }

    auto ownerIt = fieldOwners.find(pointer);
    if (base != nlohmann::ordered_json(patch) && ownerIt != fieldOwners.end() &&
        ownerIt->second != layerName && ownerIt->second != "base") {
        outConflicts.push_back({virtualPath, pointer, ownerIt->second, layerName});
    }
    base = patch;
    fieldOwners[pointer] = layerName;
}

void JsonPatcher::MigratePatchJson(
    nlohmann::json& json,
    const std::string& fromApi,
    const std::string& toApi) {
    if (!json.is_object()) return;
    // SemVer auto-migrator hook for legacy 0.x -> 1.x patch schemas.
    if (fromApi.rfind("0.", 0) == 0 && toApi.rfind("1.", 0) == 0) {
        if (json.contains("character_id") && !json.contains("id")) {
            json["id"] = json["character_id"];
            json.erase("character_id");
        }
        json["migrated_from_api"] = fromApi;
    }
}

} // namespace opennexus
