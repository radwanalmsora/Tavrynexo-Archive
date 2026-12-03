// Tavrynexo Archive - minimal crypto for WinZip AES (AE-2): SHA-1, HMAC-SHA1, PBKDF2, AES-256
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace tvx::crypto {

struct Sha1 {
    uint32_t h[5]; uint64_t len = 0; uint8_t buf[64]; size_t fill = 0;
    Sha1();
    void update(const uint8_t* d, size_t n);
    void final(uint8_t out[20]);
};
void hmacSha1(const uint8_t* key, size_t keyLen, const uint8_t* data, size_t n, uint8_t out[20]);
std::vector<uint8_t> pbkdf2HmacSha1(const std::string& password, const uint8_t* salt, size_t saltLen, int iterations, size_t outLen);

struct Aes256 {
    uint8_t rk[15][16];
    explicit Aes256(const uint8_t key[32]);
    void encryptBlock(const uint8_t in[16], uint8_t out[16]) const;
};
// WinZip AES CTR: 16-byte little-endian counter starting at 1. Symmetric (encrypt == decrypt).
void winzipCtr(const uint8_t key[32], uint8_t* data, size_t n);
void randomBytes(uint8_t* out, size_t n);

}
