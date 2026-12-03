// Tavrynexo Archive - LZMA / LZMA2 codec (clean-room implementation of the public LZMA specification)
#pragma once
#include <cstdint>
#include <vector>

namespace tvx {
// props5 = lc/lp/pb byte + 32-bit dictionary size (the 7z coder property blob)
bool lzmaDecode(const uint8_t* props5, const uint8_t* in, size_t inLen, uint64_t outSize, std::vector<uint8_t>& out);
bool lzma2Decode(const uint8_t* in, size_t inLen, uint64_t outSize, std::vector<uint8_t>& out);
// level 1..5. Fills props5 for the 7z coder header.
void lzmaEncode(const uint8_t* data, size_t n, int level, std::vector<uint8_t>& out, uint8_t props5[5]);
// 7z pre-processing filters (decode direction)
void bcjX86Decode(uint8_t* buf, size_t n);
void deltaDecode(uint8_t* buf, size_t n, unsigned dist);
}
