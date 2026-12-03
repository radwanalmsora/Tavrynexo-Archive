#include "crypto.hpp"
#include <cstring>
#include <algorithm>
#include <random>

namespace tvx::crypto {

// ------------------------------------------------------------ SHA-1
static inline uint32_t rol(uint32_t v, int s) { return (v << s) | (v >> (32 - s)); }
Sha1::Sha1() { h[0] = 0x67452301u; h[1] = 0xEFCDAB89u; h[2] = 0x98BADCFEu; h[3] = 0x10325476u; h[4] = 0xC3D2E1F0u; }
static void sha1Block(uint32_t* h, const uint8_t* p) {
    uint32_t w[80];
    for (int i = 0; i < 16; ++i) w[i] = ((uint32_t)p[4 * i] << 24) | (p[4 * i + 1] << 16) | (p[4 * i + 2] << 8) | p[4 * i + 3];
    for (int i = 16; i < 80; ++i) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 80; ++i) {
        uint32_t f, k;
        if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999u; }
        else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1u; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCu; }
        else { f = b ^ c ^ d; k = 0xCA62C1D6u; }
        uint32_t t = rol(a, 5) + f + e + k + w[i]; e = d; d = c; c = rol(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}
void Sha1::update(const uint8_t* d, size_t n) {
    len += n;
    while (n) {
        size_t t = std::min(n, 64 - fill); std::memcpy(buf + fill, d, t); fill += t; d += t; n -= t;
        if (fill == 64) { sha1Block(h, buf); fill = 0; }
    }
}
void Sha1::final(uint8_t out[20]) {
    uint64_t bits = len * 8; uint8_t pad = 0x80; update(&pad, 1); pad = 0;
    while (fill != 56) update(&pad, 1);
    uint8_t lb[8]; for (int i = 0; i < 8; ++i) lb[i] = (uint8_t)(bits >> (56 - 8 * i));
    update(lb, 8);
    for (int i = 0; i < 5; ++i) { out[4 * i] = h[i] >> 24; out[4 * i + 1] = h[i] >> 16; out[4 * i + 2] = h[i] >> 8; out[4 * i + 3] = (uint8_t)h[i]; }
}
void hmacSha1(const uint8_t* key, size_t kl, const uint8_t* data, size_t n, uint8_t out[20]) {
    uint8_t k[64] = {0};
    if (kl > 64) { Sha1 s; s.update(key, kl); s.final(k); } else std::memcpy(k, key, kl);
    uint8_t ip[64], op[64]; for (int i = 0; i < 64; ++i) { ip[i] = k[i] ^ 0x36; op[i] = k[i] ^ 0x5C; }
    uint8_t inner[20]; Sha1 a; a.update(ip, 64); a.update(data, n); a.final(inner);
    Sha1 b; b.update(op, 64); b.update(inner, 20); b.final(out);
}
std::vector<uint8_t> pbkdf2HmacSha1(const std::string& pw, const uint8_t* salt, size_t sl, int iters, size_t outLen) {
    std::vector<uint8_t> out; out.reserve(outLen + 20);
    for (uint32_t block = 1; out.size() < outLen; ++block) {
        std::vector<uint8_t> s(salt, salt + sl); for (int i = 3; i >= 0; --i) s.push_back((uint8_t)(block >> (8 * i)));
        uint8_t u[20], t[20];
        hmacSha1((const uint8_t*)pw.data(), pw.size(), s.data(), s.size(), u); std::memcpy(t, u, 20);
        for (int i = 1; i < iters; ++i) { hmacSha1((const uint8_t*)pw.data(), pw.size(), u, 20, u); for (int j = 0; j < 20; ++j) t[j] ^= u[j]; }
        out.insert(out.end(), t, t + 20);
    }
    out.resize(outLen); return out;
}

// ------------------------------------------------------------ AES-256 (encrypt only)
static uint8_t sbox[256]; static bool sboxInit = false;
static uint8_t xtime(uint8_t x) { return (uint8_t)((x << 1) ^ ((x & 0x80) ? 0x1B : 0)); }
static void initSbox() {
    if (sboxInit) return;
    uint8_t p = 1, q = 1;
    do {
        p = (uint8_t)(p ^ (p << 1) ^ ((p & 0x80) ? 0x1B : 0));
        q ^= q << 1; q ^= q << 2; q ^= q << 4; if (q & 0x80) q ^= 0x09;
        uint8_t x = (uint8_t)(q ^ ((q << 1) | (q >> 7)) ^ ((q << 2) | (q >> 6)) ^ ((q << 3) | (q >> 5)) ^ ((q << 4) | (q >> 4)));
        sbox[p] = x ^ 0x63;
    } while (p != 1);
    sbox[0] = 0x63; sboxInit = true;
}
Aes256::Aes256(const uint8_t key[32]) {
    initSbox(); uint8_t w[240]; std::memcpy(w, key, 32); uint8_t rcon = 1;
    for (int i = 32; i < 240; i += 4) {
        uint8_t t[4]; std::memcpy(t, w + i - 4, 4);
        if (i % 32 == 0) { uint8_t x = t[0]; t[0] = sbox[t[1]] ^ rcon; t[1] = sbox[t[2]]; t[2] = sbox[t[3]]; t[3] = sbox[x]; rcon = xtime(rcon); }
        else if (i % 32 == 16) for (int j = 0; j < 4; ++j) t[j] = sbox[t[j]];
        for (int j = 0; j < 4; ++j) w[i + j] = w[i + j - 32] ^ t[j];
    }
    std::memcpy(rk, w, 240);
}
void Aes256::encryptBlock(const uint8_t in[16], uint8_t out[16]) const {
    uint8_t s[16]; for (int i = 0; i < 16; ++i) s[i] = in[i] ^ rk[0][i];
    for (int r = 1; r <= 14; ++r) {
        uint8_t t[16];
        for (int i = 0; i < 16; ++i) t[i] = sbox[s[i]];
        // ShiftRows (column-major state)
        uint8_t u[16] = {t[0], t[5], t[10], t[15], t[4], t[9], t[14], t[3], t[8], t[13], t[2], t[7], t[12], t[1], t[6], t[11]};
        if (r < 14) for (int c = 0; c < 4; ++c) {
            uint8_t* a = u + 4 * c; uint8_t a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3], x = a0 ^ a1 ^ a2 ^ a3;
            a[0] ^= x ^ xtime(a0 ^ a1); a[1] ^= x ^ xtime(a1 ^ a2); a[2] ^= x ^ xtime(a2 ^ a3); a[3] ^= x ^ xtime(a3 ^ a0);
        }
        for (int i = 0; i < 16; ++i) s[i] = u[i] ^ rk[r][i];
    }
    std::memcpy(out, s, 16);
}
void winzipCtr(const uint8_t key[32], uint8_t* data, size_t n) {
    Aes256 aes(key); uint8_t ctr[16] = {0}, ks[16];
    for (size_t off = 0; off < n; off += 16) {
        for (int i = 0; i < 16; ++i) if (++ctr[i]) break;
        aes.encryptBlock(ctr, ks);
        size_t m = std::min<size_t>(16, n - off); for (size_t i = 0; i < m; ++i) data[off + i] ^= ks[i];
    }
}
void randomBytes(uint8_t* out, size_t n) {
    std::random_device rd; for (size_t i = 0; i < n; ++i) out[i] = (uint8_t)rd();
}
}
