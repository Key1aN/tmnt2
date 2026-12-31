#include "Core/Sha256.hpp"

#include <cstring>
#include <fstream>
#include <vector>

namespace opennexus {

namespace {

constexpr uint32_t kK[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

inline uint32_t RotR(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32u - n));
}

inline std::string ToHex(const std::array<uint8_t, 32>& digest) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.resize(64);
    for (std::size_t i = 0; i < digest.size(); ++i) {
        out[i * 2] = kHex[(digest[i] >> 4) & 0xF];
        out[i * 2 + 1] = kHex[digest[i] & 0xF];
    }
    return out;
}

} // namespace

Sha256::Sha256()
    : m_bitCount(0)
    , m_bufferLen(0) {
    m_state[0] = 0x6a09e667u;
    m_state[1] = 0xbb67ae85u;
    m_state[2] = 0x3c6ef372u;
    m_state[3] = 0xa54ff53au;
    m_state[4] = 0x510e527fu;
    m_state[5] = 0x9b05688cu;
    m_state[6] = 0x1f83d9abu;
    m_state[7] = 0x5be0cd19u;
    std::memset(m_buffer, 0, sizeof(m_buffer));
}

void Sha256::Transform(const uint8_t block[64]) {
    uint32_t w[64];
    for (int i = 0; i < 16; ++i) {
        w[i] = (static_cast<uint32_t>(block[i * 4]) << 24) |
               (static_cast<uint32_t>(block[i * 4 + 1]) << 16) |
               (static_cast<uint32_t>(block[i * 4 + 2]) << 8) |
               (static_cast<uint32_t>(block[i * 4 + 3]));
    }
    for (int i = 16; i < 64; ++i) {
        uint32_t s0 = RotR(w[i - 15], 7) ^ RotR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = RotR(w[i - 2], 17) ^ RotR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint32_t a = m_state[0];
    uint32_t b = m_state[1];
    uint32_t c = m_state[2];
    uint32_t d = m_state[3];
    uint32_t e = m_state[4];
    uint32_t f = m_state[5];
    uint32_t g = m_state[6];
    uint32_t h = m_state[7];

    for (int i = 0; i < 64; ++i) {
        uint32_t s1 = RotR(e, 6) ^ RotR(e, 11) ^ RotR(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t temp1 = h + s1 + ch + kK[i] + w[i];
        uint32_t s0 = RotR(a, 2) ^ RotR(a, 13) ^ RotR(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = s0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }

    m_state[0] += a;
    m_state[1] += b;
    m_state[2] += c;
    m_state[3] += d;
    m_state[4] += e;
    m_state[5] += f;
    m_state[6] += g;
    m_state[7] += h;
}

void Sha256::Update(const void* data, std::size_t size) {
    Update(static_cast<const uint8_t*>(data), size);
}

void Sha256::Update(const uint8_t* data, std::size_t size) {
    m_bitCount += static_cast<uint64_t>(size) * 8u;
    std::size_t offset = 0;

    if (m_bufferLen > 0) {
        std::size_t need = 64 - m_bufferLen;
        std::size_t copy = (size < need) ? size : need;
        std::memcpy(m_buffer + m_bufferLen, data, copy);
        m_bufferLen += copy;
        offset += copy;
        if (m_bufferLen == 64) {
            Transform(m_buffer);
            m_bufferLen = 0;
        }
    }

    while (offset + 64 <= size) {
        Transform(data + offset);
        offset += 64;
    }

    if (offset < size) {
        m_bufferLen = size - offset;
        std::memcpy(m_buffer, data + offset, m_bufferLen);
    }
}

std::array<uint8_t, 32> Sha256::Finalize() {
    uint8_t pad[64];
    std::memset(pad, 0, sizeof(pad));
    pad[0] = 0x80;

    std::size_t padLen = (m_bufferLen < 56) ? (56 - m_bufferLen) : (120 - m_bufferLen);
    uint64_t totalBits = m_bitCount;

    // Append padding without mutating m_bitCount.
    std::size_t offset = 0;
    while (offset < padLen) {
        std::size_t take = std::min<std::size_t>(padLen - offset, 64 - m_bufferLen);
        std::memcpy(m_buffer + m_bufferLen, pad + offset, take);
        m_bufferLen += take;
        offset += take;
        if (m_bufferLen == 64) {
            Transform(m_buffer);
            m_bufferLen = 0;
        }
    }

    uint8_t lenBytes[8];
    for (int i = 0; i < 8; ++i) {
        lenBytes[7 - i] = static_cast<uint8_t>((totalBits >> (i * 8)) & 0xFFu);
    }
    std::memcpy(m_buffer + 56, lenBytes, 8);
    Transform(m_buffer);
    m_bufferLen = 0;

    std::array<uint8_t, 32> digest{};
    for (int i = 0; i < 8; ++i) {
        digest[i * 4] = static_cast<uint8_t>((m_state[i] >> 24) & 0xFFu);
        digest[i * 4 + 1] = static_cast<uint8_t>((m_state[i] >> 16) & 0xFFu);
        digest[i * 4 + 2] = static_cast<uint8_t>((m_state[i] >> 8) & 0xFFu);
        digest[i * 4 + 3] = static_cast<uint8_t>(m_state[i] & 0xFFu);
    }
    return digest;
}

std::string Sha256::FinalizeHex() {
    return ToHex(Finalize());
}

std::string Sha256::HashBuffer(const void* data, std::size_t size) {
    Sha256 sha;
    sha.Update(data, size);
    return sha.FinalizeHex();
}

std::string Sha256::HashString(const std::string& text) {
    return HashBuffer(text.data(), text.size());
}

bool Sha256::HashFile(const std::filesystem::path& path, std::string& outHex, std::string& outError) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) {
        outError = "Failed to open file for SHA-256: " + path.string();
        return false;
    }

    Sha256 sha;
    std::vector<uint8_t> buf(1024 * 1024);
    while (ifs.good()) {
        ifs.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
        std::streamsize got = ifs.gcount();
        if (got > 0) {
            sha.Update(buf.data(), static_cast<std::size_t>(got));
        }
    }
    if (ifs.bad()) {
        outError = "Read error while hashing file: " + path.string();
        return false;
    }

    outHex = sha.FinalizeHex();
    return true;
}

} // namespace opennexus
