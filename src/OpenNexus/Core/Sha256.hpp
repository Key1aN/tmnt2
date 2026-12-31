#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

namespace opennexus {

class Sha256 {
public:
    Sha256();

    void Update(const void* data, std::size_t size);
    void Update(const uint8_t* data, std::size_t size);
    std::array<uint8_t, 32> Finalize();
    std::string FinalizeHex();

    static std::string HashBuffer(const void* data, std::size_t size);
    static std::string HashString(const std::string& text);
    static bool HashFile(const std::filesystem::path& path, std::string& outHex, std::string& outError);

private:
    void Transform(const uint8_t block[64]);

    uint32_t m_state[8];
    uint64_t m_bitCount;
    uint8_t m_buffer[64];
    std::size_t m_bufferLen;
};

} // namespace opennexus
