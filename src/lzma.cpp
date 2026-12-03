#include "lzma.hpp"
#include <algorithm>
#include <cstring>
#include <vector>

namespace tvx {
namespace {

struct Len { uint16_t ch, ch2, low[16][8], mid[16][8], high[256]; };
struct Model {
    int lc = 3, lp = 0, pb = 2; std::vector<uint16_t> lit;
    uint16_t isMatch[12][16], isRep[12], g0[12], g1[12], g2[12], rep0l[12][16], slot[4][64], posd[115], align[16];
    Len len, replen; uint32_t rep[4]; int state;
    static void fill(uint16_t* p, size_t n) { for (size_t i = 0; i < n; ++i) p[i] = 1024; }
    void setProps(int c, int l, int p) { lc = c; lp = l; pb = p; lit.assign((size_t)0x300 << (lc + lp), 1024); }
    void reset() {
        fill(&isMatch[0][0], 12 * 16); fill(isRep, 12); fill(g0, 12); fill(g1, 12); fill(g2, 12); fill(&rep0l[0][0], 12 * 16);
        fill(&slot[0][0], 4 * 64); fill(posd, 115); fill(align, 16);
        for (Len* L : {&len, &replen}) { L->ch = L->ch2 = 1024; fill(&L->low[0][0], 128); fill(&L->mid[0][0], 128); fill(L->high, 256); }
        std::fill(lit.begin(), lit.end(), (uint16_t)1024); rep[0] = rep[1] = rep[2] = rep[3] = 0; state = 0;
    }
};

// ---------------------------------------------------------------- decoder
struct Rc {
    const uint8_t* p; const uint8_t* e; uint32_t range = 0xFFFFFFFFu, code = 0; bool bad = false;
    bool init() { if (e - p < 5 || p[0] != 0) return false; code = ((uint32_t)p[1] << 24) | (p[2] << 16) | (p[3] << 8) | p[4]; p += 5; range = 0xFFFFFFFFu; return true; }
    inline void norm() { if (range < (1u << 24)) { range <<= 8; code <<= 8; if (p < e) code |= *p++; else bad = true; } }
    inline int bit(uint16_t& pr) {
        uint32_t bound = (range >> 11) * pr; int b;
        if (code < bound) { range = bound; pr += (2048 - pr) >> 5; b = 0; } else { range -= bound; code -= bound; pr -= pr >> 5; b = 1; }
        norm(); return b;
    }
    uint32_t direct(int n) {
        uint32_t r = 0;
        while (n--) { range >>= 1; code -= range; uint32_t t = 0 - (code >> 31); code += range & t; r = (r << 1) + (t + 1); norm(); }
        return r;
    }
};
inline unsigned bitTree(Rc& rc, uint16_t* pr, int bits) { unsigned m = 1; for (int i = 0; i < bits; ++i) m = (m << 1) | rc.bit(pr[m]); return m - (1u << bits); }
inline unsigned bitTreeRev(Rc& rc, uint16_t* pr, int bits) { unsigned m = 1, s = 0; for (int i = 0; i < bits; ++i) { unsigned b = rc.bit(pr[m]); m = (m << 1) | b; s |= b << i; } return s; }
unsigned decodeLen(Rc& rc, Len& L, unsigned ps) {
    if (!rc.bit(L.ch)) return bitTree(rc, L.low[ps], 3);
    if (!rc.bit(L.ch2)) return 8 + bitTree(rc, L.mid[ps], 3);
    return 16 + bitTree(rc, L.high, 8);
}
// decodes until out.size()==limit; returns false on corruption. endMarker set when EOPM met.
bool lzmaRun(Model& M, Rc& rc, std::vector<uint8_t>& out, size_t dictStart, size_t limit) {
    const unsigned pbMask = (1u << M.pb) - 1, lpMask = (1u << M.lp) - 1;
    while (out.size() < limit) {
        size_t pos = out.size() - dictStart; unsigned ps = (unsigned)(pos & pbMask);
        if (rc.bad) return false;
        if (!rc.bit(M.isMatch[M.state][ps])) {
            unsigned prev = pos ? out.back() : 0;
            uint16_t* pr = &M.lit[(size_t)0x300 * ((((unsigned)pos & lpMask) << M.lc) + (prev >> (8 - M.lc)))];
            unsigned sym = 1;
            if (M.state >= 7) {
                if (M.rep[0] >= pos) return false;
                unsigned mb = out[out.size() - M.rep[0] - 1];
                do { unsigned mbit = (mb >> 7) & 1; mb <<= 1; unsigned b = rc.bit(pr[((1 + mbit) << 8) + sym]); sym = (sym << 1) | b; if (mbit != b) break; } while (sym < 0x100);
            }
            while (sym < 0x100) sym = (sym << 1) | rc.bit(pr[sym]);
            out.push_back((uint8_t)sym); M.state = M.state < 4 ? 0 : (M.state < 10 ? M.state - 3 : M.state - 6); continue;
        }
        unsigned len;
        if (rc.bit(M.isRep[M.state])) {
            if (pos == 0) return false;
            if (!rc.bit(M.g0[M.state])) {
                if (!rc.bit(M.rep0l[M.state][ps])) { if (M.rep[0] >= pos) return false; M.state = M.state < 7 ? 9 : 11; out.push_back(out[out.size() - M.rep[0] - 1]); continue; }
            } else {
                uint32_t d;
                if (!rc.bit(M.g1[M.state])) d = M.rep[1]; else { if (!rc.bit(M.g2[M.state])) d = M.rep[2]; else { d = M.rep[3]; M.rep[3] = M.rep[2]; } M.rep[2] = M.rep[1]; }
                M.rep[1] = M.rep[0]; M.rep[0] = d;
            }
            len = decodeLen(rc, M.replen, ps); M.state = M.state < 7 ? 8 : 11;
        } else {
            M.rep[3] = M.rep[2]; M.rep[2] = M.rep[1]; M.rep[1] = M.rep[0];
            len = decodeLen(rc, M.len, ps); M.state = M.state < 7 ? 7 : 10;
            unsigned sl = bitTree(rc, M.slot[len < 4 ? len : 3], 6);
            if (sl < 4) M.rep[0] = sl;
            else {
                int nb = (int)(sl >> 1) - 1; uint32_t d = (2u | (sl & 1)) << nb;
                if (sl < 14) d += bitTreeRev(rc, M.posd + d - sl, nb);
                else { d += rc.direct(nb - 4) << 4; d += bitTreeRev(rc, M.align, 4); }
                M.rep[0] = d; if (d == 0xFFFFFFFFu) return out.size() == limit;     // end marker
            }
        }
        len += 2;
        if (M.rep[0] >= pos || out.size() + len > limit) return false;
        size_t from = out.size() - M.rep[0] - 1; for (unsigned i = 0; i < len; ++i) out.push_back(out[from + i]);
    }
    return !rc.bad;
}
}

bool lzmaDecode(const uint8_t* props, const uint8_t* in, size_t inLen, uint64_t outSize, std::vector<uint8_t>& out) {
    unsigned d = props[0]; if (d >= 225) return false;
    Model M; M.setProps(d % 9, (d / 9) % 5, d / 45); M.reset();
    Rc rc{in, in + inLen}; out.clear(); out.reserve((size_t)outSize);
    if (outSize == 0) return true;
    if (!rc.init()) return false;
    return lzmaRun(M, rc, out, 0, (size_t)outSize);
}

bool lzma2Decode(const uint8_t* in, size_t inLen, uint64_t outSize, std::vector<uint8_t>& out) {
    Model M; M.setProps(3, 0, 2); M.reset(); out.clear(); out.reserve((size_t)outSize);
    bool needProps = true, needDict = true; size_t dictStart = 0; const uint8_t *p = in, *e = in + inLen;
    while (p < e) {
        uint8_t c = *p++; if (c == 0) break;
        if (c < 0x80) {
            if (c > 2 || (needDict && c != 1) || e - p < 2) return false;
            if (c == 1) dictStart = out.size(); needDict = false;
            size_t sz = (((size_t)p[0] << 8) | p[1]) + 1; p += 2; if ((size_t)(e - p) < sz) return false;
            out.insert(out.end(), p, p + sz); p += sz; continue;
        }
        if (e - p < 4) return false;
        size_t usz = ((((size_t)c & 0x1F) << 16) | ((size_t)p[0] << 8) | p[1]) + 1, psz = (((size_t)p[2] << 8) | p[3]) + 1; p += 4;
        int mode = (c >> 5) & 3;
        if (mode == 3) { dictStart = out.size(); needDict = false; } else if (needDict) return false;
        if (mode >= 2) {
            if (p >= e) return false; unsigned pr = *p++; if (pr >= 225) return false;
            int lc = pr % 9, lp = (pr / 9) % 5, pb = pr / 45; if (lc + lp > 4) return false;
            M.setProps(lc, lp, pb); M.reset(); needProps = false;
        } else if (needProps) return false;
        else if (mode == 1) M.reset();
        if ((size_t)(e - p) < psz) return false;
        Rc rc{p, p + psz}; if (!rc.init()) return false;
        if (!lzmaRun(M, rc, out, dictStart, out.size() + usz)) return false;
        p += psz;
    }
    return outSize == 0 || out.size() == outSize;
}

// ---------------------------------------------------------------- encoder
namespace {
struct Renc {
    std::vector<uint8_t>& o; uint64_t low = 0; uint32_t range = 0xFFFFFFFFu; uint8_t cache = 0; uint64_t cacheSize = 1;
    void shiftLow() {
        if ((uint32_t)low < 0xFF000000u || (low >> 32) != 0) {
            uint8_t t = cache; do { o.push_back((uint8_t)(t + (uint8_t)(low >> 32))); t = 0xFF; } while (--cacheSize != 0);
            cache = (uint8_t)(low >> 24);
        }
        ++cacheSize; low = (low & 0x00FFFFFFu) << 8;
    }
    void bit(uint16_t& pr, int b) {
        uint32_t bound = (range >> 11) * pr;
        if (!b) { range = bound; pr += (2048 - pr) >> 5; } else { low += bound; range -= bound; pr -= pr >> 5; }
        while (range < (1u << 24)) { range <<= 8; shiftLow(); }
    }
    void direct(uint32_t v, int n) { for (int i = n - 1; i >= 0; --i) { range >>= 1; if ((v >> i) & 1) low += range; while (range < (1u << 24)) { range <<= 8; shiftLow(); } } }
    void flush() { for (int i = 0; i < 5; ++i) shiftLow(); }
};
void treeEnc(Renc& rc, uint16_t* pr, int bits, unsigned v) { unsigned m = 1; for (int i = bits - 1; i >= 0; --i) { unsigned b = (v >> i) & 1; rc.bit(pr[m], (int)b); m = (m << 1) | b; } }
void treeRevEnc(Renc& rc, uint16_t* pr, int bits, unsigned v) { unsigned m = 1; for (int i = 0; i < bits; ++i) { unsigned b = v & 1; v >>= 1; rc.bit(pr[m], (int)b); m = (m << 1) | b; } }
void lenEnc(Renc& rc, Len& L, unsigned l, unsigned ps) {       // l = length - 2
    if (l < 8) { rc.bit(L.ch, 0); treeEnc(rc, L.low[ps], 3, l); }
    else if (l < 16) { rc.bit(L.ch, 1); rc.bit(L.ch2, 0); treeEnc(rc, L.mid[ps], 3, l - 8); }
    else { rc.bit(L.ch, 1); rc.bit(L.ch2, 1); treeEnc(rc, L.high, 8, l - 16); }
}
unsigned posSlot(uint32_t d) { if (d < 4) return d; int n = 31; while (!((d >> n) & 1)) --n; return 2 * n + ((d >> (n - 1)) & 1); }
}

void lzmaEncode(const uint8_t* d, size_t n, int level, std::vector<uint8_t>& out, uint8_t props5[5]) {
    level = std::clamp(level, 1, 5);
    static const uint32_t caps[6] = {0, 1u << 20, 1u << 22, 1u << 24, 1u << 25, 1u << 26};
    static const int chains[6] = {0, 4, 16, 32, 64, 128};
    uint32_t dict = 4096; while (dict < n && dict < caps[level]) dict <<= 1;
    props5[0] = 93; for (int i = 0; i < 4; ++i) props5[1 + i] = (uint8_t)(dict >> (8 * i));
    Model M; M.setProps(3, 0, 2); M.reset(); Renc rc{out};
    std::vector<int32_t> head(1 << 17, -1), prev(dict, -1); size_t inserted = 0; const int maxChain = chains[level];
    auto hash = [&](size_t i) { return (uint32_t)(((uint32_t)(d[i] | (d[i + 1] << 8) | (d[i + 2] << 16)) * 2654435761u) >> 15); };
    auto ins = [&](size_t upto) { for (; inserted < upto; ++inserted) if (inserted + 3 <= n) { uint32_t h = hash(inserted); prev[inserted & (dict - 1)] = head[h]; head[h] = (int32_t)inserted; } };
    auto mlen = [&](size_t a, size_t b, size_t maxLen) { size_t l = 0; while (l < maxLen && d[a + l] == d[b + l]) ++l; return (unsigned)l; };
    auto find = [&](size_t i, uint32_t& bd) -> unsigned {
        if (i + 3 > n) return 0;
        size_t maxLen = std::min<size_t>(273, n - i); unsigned best = 0; int32_t cand = head[hash(i)]; int chain = maxChain;
        while (cand >= 0 && i - (size_t)cand <= dict - 1 && chain-- > 0) {
            if (d[cand + best] == d[i + best]) { unsigned l = mlen(cand, i, maxLen); if (l > best) { best = l; bd = (uint32_t)(i - cand); if (l == maxLen) break; } }
            int32_t nx = prev[cand & (dict - 1)]; if (nx >= cand) break; cand = nx;
        }
        return best;
    };
    size_t i = 0;
    while (i < n) {
        unsigned ps = (unsigned)(i & 3); size_t maxLen = std::min<size_t>(273, n - i);
        ins(i);
        unsigned repLen = 0; int repIdx = 0;
        for (int r = 0; r < 4; ++r) if (M.rep[r] < i) { unsigned l = mlen(i - M.rep[r] - 1, i, maxLen); if (l > repLen) { repLen = l; repIdx = r; } }
        uint32_t mainDist = 0; unsigned mainLen = find(i, mainDist);
        bool useRep = repLen >= 2 && repLen + 1 >= mainLen, useMatch = !useRep && mainLen >= 3;
        if (useMatch && mainLen < 32 && i + 1 < n) { ins(i + 1); uint32_t d2; if (find(i + 1, d2) > mainLen + 1) useMatch = false; }
        if (useRep) {
            rc.bit(M.isMatch[M.state][ps], 1); rc.bit(M.isRep[M.state], 1);
            if (repIdx == 0) { rc.bit(M.g0[M.state], 0); rc.bit(M.rep0l[M.state][ps], 1); }
            else {
                rc.bit(M.g0[M.state], 1);
                if (repIdx == 1) rc.bit(M.g1[M.state], 0); else { rc.bit(M.g1[M.state], 1); rc.bit(M.g2[M.state], repIdx - 2); }
                uint32_t dd = M.rep[repIdx]; for (int k = repIdx; k > 0; --k) M.rep[k] = M.rep[k - 1]; M.rep[0] = dd;
            }
            lenEnc(rc, M.replen, repLen - 2, ps); M.state = M.state < 7 ? 8 : 11; i += repLen;
        } else if (useMatch) {
            rc.bit(M.isMatch[M.state][ps], 1); rc.bit(M.isRep[M.state], 0);
            lenEnc(rc, M.len, mainLen - 2, ps); M.state = M.state < 7 ? 7 : 10;
            uint32_t dist = mainDist - 1; unsigned sl = posSlot(dist), ls = mainLen - 2 < 4 ? mainLen - 2 : 3;
            treeEnc(rc, M.slot[ls], 6, sl);
            if (sl >= 4) {
                int nb = (int)(sl >> 1) - 1; uint32_t base = (2u | (sl & 1)) << nb, red = dist - base;
                if (sl < 14) treeRevEnc(rc, M.posd + base - sl, nb, red);
                else { rc.direct(red >> 4, nb - 4); treeRevEnc(rc, M.align, 4, red & 15); }
            }
            M.rep[3] = M.rep[2]; M.rep[2] = M.rep[1]; M.rep[1] = M.rep[0]; M.rep[0] = dist; i += mainLen;
        } else {
            rc.bit(M.isMatch[M.state][ps], 0);
            unsigned prevB = i ? d[i - 1] : 0; uint16_t* pr = &M.lit[(size_t)0x300 * (prevB >> 5)];     // lp=0, lc=3
            unsigned sym = 1, byte = d[i]; bool matched = M.state >= 7; unsigned mb = matched ? d[i - M.rep[0] - 1] : 0;
            for (int k = 7; k >= 0; --k) {
                unsigned b = (byte >> k) & 1;
                if (matched) { unsigned mbit = (mb >> k) & 1; rc.bit(pr[((1 + mbit) << 8) + sym], (int)b); matched = (mbit == b); }
                else rc.bit(pr[sym], (int)b);
                sym = (sym << 1) | b;
            }
            M.state = M.state < 4 ? 0 : (M.state < 10 ? M.state - 3 : M.state - 6); ++i;
        }
    }
    rc.flush();
}

// ---------------------------------------------------------------- filters
void deltaDecode(uint8_t* b, size_t n, unsigned dist) { for (size_t i = dist; i < n; ++i) b[i] = (uint8_t)(b[i] + b[i - dist]); }

void bcjX86Decode(uint8_t* buf, size_t size) {
    static const bool allowed[8] = {true, true, true, false, true, false, false, false};
    static const uint32_t bitNum[8] = {0, 1, 2, 2, 3, 3, 3, 3};
    auto test = [](uint8_t b) { return b == 0 || b == 0xFF; };
    if (size < 5) return;
    uint32_t prevMask = 0, prevPos = (uint32_t)(-5); size_t limit = size - 5, pos = 0;
    while (pos <= limit) {
        uint8_t b = buf[pos]; if (b != 0xE8 && b != 0xE9) { ++pos; continue; }
        uint32_t offset = (uint32_t)pos - prevPos; prevPos = (uint32_t)pos;
        if (offset > 5) prevMask = 0; else for (uint32_t i = 0; i < offset; ++i) { prevMask &= 0x77; prevMask <<= 1; }
        b = buf[pos + 4];
        if (test(b) && allowed[(prevMask >> 1) & 7] && (prevMask >> 1) < 0x10) {
            uint32_t src = ((uint32_t)b << 24) | ((uint32_t)buf[pos + 3] << 16) | ((uint32_t)buf[pos + 2] << 8) | buf[pos + 1], dest;
            for (;;) {
                dest = src - ((uint32_t)pos + 5);
                if (prevMask == 0) break;
                uint32_t i = bitNum[prevMask >> 1]; b = (uint8_t)(dest >> (24 - i * 8));
                if (!test(b)) break;
                src = dest ^ ((1u << (32 - i * 8)) - 1);
            }
            buf[pos + 4] = (uint8_t)(~(((dest >> 24) & 1) - 1)); buf[pos + 3] = (uint8_t)(dest >> 16); buf[pos + 2] = (uint8_t)(dest >> 8); buf[pos + 1] = (uint8_t)dest;
            pos += 5; prevMask = 0;
        } else { ++pos; prevMask |= 1; if (test(b)) prevMask |= 0x10; }
    }
}
}
