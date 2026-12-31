#pragma once

#include <filesystem>
#include <string>

namespace opennexus {

enum class ContextPackTopic {
    Character,
    EnemyAi,
    Level,
    Shader,
    TextureModel,
    Custom
};

class AiContextPack {
public:
    static const char* TopicSlug(ContextPackTopic topic);
    static const char* TopicLabel(ContextPackTopic topic);

    static bool Export(
        ContextPackTopic topic,
        const std::filesystem::path& modkitDir,
        std::filesystem::path& outPath,
        std::string& outError);
};

} // namespace opennexus
