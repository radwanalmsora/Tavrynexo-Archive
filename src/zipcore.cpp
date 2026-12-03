#include "zipcore.hpp"
#include "crypto.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <ctime>
#include <fstream>
#include <functional>
#include <iterator>
#include <queue>
#include <random>

namespace tvx {

// ---------------------------------------------------------------- CRC32
static const std::array<uint32_t, 256>& crcTable() {
    static const auto t = [] {
        std::array<uint32_t, 256> a{};
        for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1; a[i] = c; }
        return a; }();
    return t;
}
uint32_t crc32(uint32_t crc, const uint8_t* d, size_t n) {
    const auto& t = crcTable(); crc = ~crc;
    for (size_t i = 0; i < n; ++i) crc = t[(crc ^ d[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

// ---------------------------------------------------------------- tables
static const uint16_t kLenBase[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const uint8_t  kLenExtra[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const uint16_t kDistBase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const uint8_t  kDistExtra[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

// ---------------------------------------------------------------- INFLATE
namespace {
struct BitIn {
    const uint8_t* p; size_t n, pos = 0; uint32_t buf = 0; int cnt = 0; bool err = false;
    int bits(int need) {
        while (cnt < need) { if (pos >= n) { err = true; return 0; } buf |= (uint32_t)p[pos++] << cnt; cnt += 8; }
        int v = (int)(buf & ((1u << need) - 1)); buf >>= need; cnt -= need; return v;
    }
};
struct Huff { uint16_t count[16]; uint16_t symbol[320]; };
int construct(Huff& h, const uint8_t* len, int n) {
    std::memset(h.count, 0, sizeof h.count);
    for (int s = 0; s < n; ++s) h.count[len[s]]++;
    if (h.count[0] == n) return 0;
    int left = 1;
    for (int l = 1; l <= 15; ++l) { left <<= 1; left -= h.count[l]; if (left < 0) return left; }
    uint16_t offs[16]; offs[1] = 0;
    for (int l = 1; l < 15; ++l) offs[l + 1] = offs[l] + h.count[l];
    for (int s = 0; s < n; ++s) if (len[s]) h.symbol[offs[len[s]]++] = (uint16_t)s;
    return left;
}
int decodeSym(BitIn& s, const Huff& h) {
    int code = 0, first = 0, index = 0;
    for (int l = 1; l <= 15; ++l) {
        code |= s.bits(1); if (s.err) return -1;
        int c = h.count[l];
        if (code - c < first) return h.symbol[index + (code - first)];
        index += c; first += c; first <<= 1; code <<= 1;
    }
    return -1;
}
bool codes(BitIn& s, std::vector<uint8_t>& out, const Huff& lc, const Huff& dc) {
    for (;;) {
        int sym = decodeSym(s, lc); if (sym < 0) return false;
        if (sym < 256) out.push_back((uint8_t)sym);
        else if (sym == 256) return true;
        else {
            sym -= 257; if (sym >= 29) return false;
            int len = kLenBase[sym] + s.bits(kLenExtra[sym]);
            int ds = decodeSym(s, dc); if (ds < 0 || ds >= 30) return false;
            size_t dist = kDistBase[ds] + s.bits(kDistExtra[ds]);
            if (s.err || dist > out.size()) return false;
            size_t from = out.size() - dist;
            for (int i = 0; i < len; ++i) out.push_back(out[from + i]);
        }
    }
}
}

bool inflateBuffer(const uint8_t* in, size_t n, std::vector<uint8_t>& out, size_t* consumed) {
    BitIn s{in, n};
    static Huff fixedL, fixedD; static bool init = false;
    if (!init) {
        uint8_t l[288]; int i = 0;
        for (; i < 144; ++i) l[i] = 8;
        for (; i < 256; ++i) l[i] = 9;
        for (; i < 280; ++i) l[i] = 7;
        for (; i < 288; ++i) l[i] = 8;
        construct(fixedL, l, 288); uint8_t d[30]; std::memset(d, 5, 30); construct(fixedD, d, 30); init = true;
    }
    int last;
    do {
        last = s.bits(1); int type = s.bits(2); if (s.err) return false;
        if (type == 0) {
            s.buf = 0; s.cnt = 0;
            if (s.pos + 4 > n) return false;
            unsigned len = in[s.pos] | (in[s.pos + 1] << 8), nlen = in[s.pos + 2] | (in[s.pos + 3] << 8); s.pos += 4;
            if (len != (~nlen & 0xFFFF) || s.pos + len > n) return false;
            out.insert(out.end(), in + s.pos, in + s.pos + len); s.pos += len;
        } else if (type == 1) { if (!codes(s, out, fixedL, fixedD)) return false; }
        else if (type == 2) {
            int nlen = s.bits(5) + 257, ndist = s.bits(5) + 1, ncode = s.bits(4) + 4;
            if (s.err || nlen > 286 || ndist > 30) return false;
            static const uint8_t order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
            uint8_t lengths[320] = {0};
            for (int i = 0; i < ncode; ++i) lengths[order[i]] = (uint8_t)s.bits(3);
            Huff lencode; if (construct(lencode, lengths, 19) != 0) return false;
            int idx = 0; std::memset(lengths, 0, sizeof lengths);
            while (idx < nlen + ndist) {
                int sym = decodeSym(s, lencode); if (sym < 0) return false;
                if (sym < 16) lengths[idx++] = (uint8_t)sym;
                else {
                    int len = 0, rep;
                    if (sym == 16) { if (idx == 0) return false; len = lengths[idx - 1]; rep = 3 + s.bits(2); }
                    else if (sym == 17) rep = 3 + s.bits(3); else rep = 11 + s.bits(7);
                    if (idx + rep > nlen + ndist) return false;
                    while (rep--) lengths[idx++] = (uint8_t)len;
                }
            }
            if (lengths[256] == 0) return false;
            Huff lc, dc;
            int e1 = construct(lc, lengths, nlen); if (e1 < 0 || (e1 > 0 && nlen - lc.count[0] != 1)) return false;
            int e2 = construct(dc, lengths + nlen, ndist); if (e2 < 0 || (e2 > 0 && ndist - dc.count[0] != 1)) return false;
            if (!codes(s, out, lc, dc)) return false;
        } else return false;
    } while (!last);
    if (consumed) *consumed = s.pos;
    return true;
}

// ---------------------------------------------------------------- DEFLATE
namespace {
struct BitOut {
    std::vector<uint8_t>& o; uint64_t buf = 0; int cnt = 0;
    void put(uint32_t v, int n) { buf |= (uint64_t)v << cnt; cnt += n; while (cnt >= 8) { o.push_back((uint8_t)buf); buf >>= 8; cnt -= 8; } }
    void flush() { if (cnt > 0) { o.push_back((uint8_t)buf); buf = 0; cnt = 0; } }
};
struct Tok { uint16_t v; uint16_t dist; };   // dist==0 => literal v, else match length v

void buildLengths(const uint32_t* freq, int n, int maxBits, uint8_t* len) {
    std::vector<uint32_t> f(freq, freq + n);
    std::memset(len, 0, n);
    for (;;) {
        struct Node { uint64_t w; int l, r, sym; };
        std::vector<Node> nodes;
        using PQ = std::pair<uint64_t, int>;
        std::priority_queue<PQ, std::vector<PQ>, std::greater<PQ>> pq;
        for (int i = 0; i < n; ++i) if (f[i]) { nodes.push_back({f[i], -1, -1, i}); pq.push({f[i], (int)nodes.size() - 1}); }
        if (nodes.empty()) return;
        if (nodes.size() == 1) { len[nodes[0].sym] = 1; return; }
        while (pq.size() > 1) {
            auto a = pq.top(); pq.pop(); auto b = pq.top(); pq.pop();
            nodes.push_back({a.first + b.first, a.second, b.second, -1}); pq.push({a.first + b.first, (int)nodes.size() - 1});
        }
        int maxd = 0; std::vector<std::pair<int, int>> st{{(int)nodes.size() - 1, 0}};
        std::memset(len, 0, n);
        while (!st.empty()) {
            auto [i, d] = st.back(); st.pop_back();
            if (nodes[i].sym >= 0) { len[nodes[i].sym] = (uint8_t)std::min(d, 255); maxd = std::max(maxd, d); }
            else { st.push_back({nodes[i].l, d + 1}); st.push_back({nodes[i].r, d + 1}); }
        }
        if (maxd <= maxBits) return;
        for (int i = 0; i < n; ++i) if (f[i]) f[i] = (f[i] + 1) / 2;
    }
}
void canonical(const uint8_t* len, int n, uint16_t* code) {
    int cnt[16] = {0}, next[16] = {0};
    for (int i = 0; i < n; ++i) cnt[len[i]]++;
    cnt[0] = 0; int c = 0;
    for (int b = 1; b < 16; ++b) { c = (c + cnt[b - 1]) << 1; next[b] = c; }
    for (int i = 0; i < n; ++i) if (len[i]) {
        int cd = next[len[i]]++, r = 0;
        for (int k = 0; k < len[i]; ++k) { r = (r << 1) | (cd & 1); cd >>= 1; }
        code[i] = (uint16_t)r;
    }
}
int distCode(unsigned d) {
    if (d <= 4) return (int)d - 1;
    unsigned d1 = d - 1; int nb = 0; while (d1 >> (nb + 1)) ++nb;
    return 2 * nb + (int)((d1 >> (nb - 1)) & 1);
}
int lenCode(unsigned l) { int c = 28; while (kLenBase[c] > l) --c; return c; }

void writeBlock(BitOut& bo, const std::vector<Tok>& toks, bool last) {
    uint32_t lf[286] = {0}, df[30] = {0};
    for (auto& t : toks) { if (!t.dist) lf[t.v]++; else { lf[257 + lenCode(t.v)]++; df[distCode(t.dist)]++; } }
    lf[256] = 1;
    uint8_t ll[286], dl[30];
    buildLengths(lf, 286, 15, ll); buildLengths(df, 30, 15, dl);
    bool anyD = false; for (int i = 0; i < 30; ++i) if (dl[i]) anyD = true;
    if (!anyD) dl[0] = 1;
    int hlit = 286; while (hlit > 257 && !ll[hlit - 1]) --hlit;
    int hdist = 30; while (hdist > 1 && !dl[hdist - 1]) --hdist;
    std::vector<uint8_t> all(ll, ll + hlit); all.insert(all.end(), dl, dl + hdist);
    std::vector<std::pair<int, int>> rle;      // (symbol, extra)
    for (size_t i = 0; i < all.size();) {
        size_t j = i; while (j < all.size() && all[j] == all[i]) ++j;
        size_t run = j - i; uint8_t v = all[i];
        if (v == 0) {
            while (run >= 11) { size_t r = std::min<size_t>(run, 138); rle.push_back({18, (int)r - 11}); run -= r; }
            if (run >= 3) { rle.push_back({17, (int)run - 3}); run = 0; }
            while (run--) rle.push_back({0, 0});
        } else {
            rle.push_back({v, 0}); --run;
            while (run >= 3) { size_t r = std::min<size_t>(run, 6); rle.push_back({16, (int)r - 3}); run -= r; }
            while (run--) rle.push_back({v, 0});
        }
        i = j;
    }
    uint32_t cf[19] = {0}; for (auto& r : rle) cf[r.first]++;
    uint8_t cl[19]; buildLengths(cf, 19, 7, cl);
    static const uint8_t order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    int hclen = 19; while (hclen > 4 && !cl[order[hclen - 1]]) --hclen;
    uint16_t cc[19], lc[286], dc[30]; canonical(cl, 19, cc); canonical(ll, 286, lc); canonical(dl, 30, dc);
    bo.put(last ? 1 : 0, 1); bo.put(2, 2); bo.put(hlit - 257, 5); bo.put(hdist - 1, 5); bo.put(hclen - 4, 4);
    for (int i = 0; i < hclen; ++i) bo.put(cl[order[i]], 3);
    for (auto& r : rle) { bo.put(cc[r.first], cl[r.first]); if (r.first == 16) bo.put(r.second, 2); else if (r.first == 17) bo.put(r.second, 3); else if (r.first == 18) bo.put(r.second, 7); }
    for (auto& t : toks) {
        if (!t.dist) bo.put(lc[t.v], ll[t.v]);
        else {
            int lcode = lenCode(t.v); bo.put(lc[257 + lcode], ll[257 + lcode]); bo.put(t.v - kLenBase[lcode], kLenExtra[lcode]);
            int dcode = distCode(t.dist); bo.put(dc[dcode], dl[dcode]); bo.put(t.dist - kDistBase[dcode], kDistExtra[dcode]);
        }
    }
    bo.put(lc[256], ll[256]);
}
}

void deflateBuffer(const uint8_t* d, size_t n, int level, std::vector<uint8_t>& out) {
    static const int chains[6] = {0, 4, 16, 64, 256, 1024};
    level = std::clamp(level, 1, 5);
    const int maxChain = chains[level]; const bool lazy = level >= 3;
    std::vector<int32_t> head(1 << 15, -1), prev(1 << 15, -1);
    BitOut bo{out}; std::vector<Tok> toks; toks.reserve(32768);
    size_t inserted = 0;
    auto hash = [&](size_t i) { return ((d[i] << 10) ^ (d[i + 1] << 5) ^ d[i + 2]) & 0x7FFF; };
    auto ins = [&](size_t upto) {
        for (; inserted < upto; ++inserted) if (inserted + 2 < n) { int h = hash(inserted); prev[inserted & 0x7FFF] = head[h]; head[h] = (int32_t)inserted; }
    };
    auto find = [&](size_t i, unsigned& bd) -> unsigned {
        if (i + 3 > n) return 0;
        int32_t cand = head[hash(i)]; unsigned best = 0; size_t maxLen = std::min<size_t>(258, n - i); int chain = maxChain;
        while (cand >= 0 && i - (size_t)cand <= 32768 && chain-- > 0) {
            if (d[cand + best] == d[i + best]) {
                size_t l = 0; while (l < maxLen && d[cand + l] == d[i + l]) ++l;
                if (l > best) { best = (unsigned)l; bd = (unsigned)(i - cand); if (l == maxLen) break; }
            }
            int32_t nx = prev[cand & 0x7FFF]; if (nx >= cand) break; cand = nx;
        }
        return best;
    };
    auto flush = [&](bool last) { writeBlock(bo, toks, last); toks.clear(); };
    size_t i = 0;
    while (i < n) {
        unsigned dist = 0, d2 = 0; ins(i); unsigned len = find(i, dist);
        if (len == 3 && dist > 4096) len = 0;
        if (len >= 3 && lazy && len < 32 && i + 1 < n) { ins(i + 1); if (find(i + 1, d2) > len) len = 0; }
        if (len >= 3) { toks.push_back({(uint16_t)len, (uint16_t)dist}); i += len; }
        else { toks.push_back({d[i], 0}); ++i; }
        if (toks.size() >= 32000) flush(false);
    }
    flush(true); bo.flush();
}

// ---------------------------------------------------------------- ZipCrypto
namespace {
struct ZipKeys {
    uint32_t k[3] = {0x12345678u, 0x23456789u, 0x34567890u};
    static uint32_t c32(uint32_t c, uint8_t b) { return crcTable()[(c ^ b) & 0xFF] ^ (c >> 8); }
    void update(uint8_t c) { k[0] = c32(k[0], c); k[1] = (k[1] + (k[0] & 0xFF)) * 134775813u + 1; k[2] = c32(k[2], (uint8_t)(k[1] >> 24)); }
    explicit ZipKeys(const std::string& pw) { for (unsigned char c : pw) update(c); }
    uint8_t stream() const { uint32_t t = (k[2] & 0xFFFF) | 2; return (uint8_t)((t * (t ^ 1)) >> 8); }
    uint8_t decrypt(uint8_t c) { c ^= stream(); update(c); return c; }
    uint8_t encrypt(uint8_t p) { uint8_t c = p ^ stream(); update(p); return c; }
};
inline uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
inline uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
inline void wr16(std::vector<uint8_t>& v, uint16_t x) { v.push_back(x & 0xFF); v.push_back(x >> 8); }
inline void wr32(std::vector<uint8_t>& v, uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back((x >> (8 * i)) & 0xFF); }
}

void toDos(int64_t t, uint16_t& dt, uint16_t& dd) {
    std::time_t tt = (std::time_t)t; std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &tt);
#else
    localtime_r(&tt, &tm);
#endif
    int y = std::max(tm.tm_year + 1900, 1980);
    dt = (uint16_t)((tm.tm_hour << 11) | (tm.tm_min << 5) | (tm.tm_sec / 2));
    dd = (uint16_t)(((y - 1980) << 9) | ((tm.tm_mon + 1) << 5) | tm.tm_mday);
}

// ---------------------------------------------------------------- helpers
int64_t dosToUnix(uint16_t dt, uint16_t dd) {
    std::tm t{}; t.tm_year = ((dd >> 9) & 0x7F) + 80; t.tm_mon = std::max(0, ((dd >> 5) & 0xF) - 1); t.tm_mday = std::max(1, dd & 0x1F);
    t.tm_hour = dt >> 11; t.tm_min = (dt >> 5) & 0x3F; t.tm_sec = (dt & 0x1F) * 2; t.tm_isdst = -1;
    return (int64_t)std::mktime(&t);
}
static void parseExtra(Entry& en, const uint8_t* x, size_t n) {
    while (n >= 4) {
        uint16_t id = rd16(x), sz = rd16(x + 2); if (4u + sz > n) break;
        if (id == 0x9901 && sz >= 7) { en.aesVersion = rd16(x + 4); en.aes = x[8]; en.realMethod = rd16(x + 9); }
        x += 4 + sz; n -= 4 + sz;
    }
    if (en.method == 99 && en.aesVersion == 2) en.hasCrc = false;       // AE-2: integrity is guaranteed by the HMAC
}
static std::vector<uint8_t> aesExtra(const Entry& e) {
    if (!e.aes) return {};
    return {0x01, 0x99, 0x07, 0x00, (uint8_t)(e.aesVersion & 0xFF), (uint8_t)(e.aesVersion >> 8), 'A', 'E', e.aes, (uint8_t)(e.realMethod & 0xFF), (uint8_t)(e.realMethod >> 8)};
}

const wchar_t* Archive::formatName(Format f) {
    switch (f) { case Format::Zip: return L"ZIP"; case Format::SevenZip: return L"7z"; case Format::Tar: return L"TAR"; default: return L"TAR.GZ"; }
}

// ---------------------------------------------------------------- Archive (reader)
Status Archive::open(const std::filesystem::path& p) {
    path = p; entries.clear(); comment.clear(); base = 0; priv.reset(); mem.reset(); cache.reset(); cacheFolder = -1; format = Format::Zip;
    uint8_t head[6] = {0};
    { std::ifstream f(p, std::ios::binary); if (!f) return Status::IoError; f.read((char*)head, 6); f.seekg(0, std::ios::end); fileSize = (uint64_t)f.tellg(); }
    static const uint8_t sig7z[6] = {'7', 'z', 0xBC, 0xAF, 0x27, 0x1C};
    if (std::memcmp(head, sig7z, 6) == 0) { format = Format::SevenZip; return open7z(*this); }
    if (head[0] == 0x1F && head[1] == 0x8B) { format = Format::TarGz; return openTar(*this, true); }
    Status s = openZip(p);
    if (s == Status::Corrupt) { entries.clear(); format = Format::Tar; if (openTar(*this, false) == Status::Ok) return Status::Ok; entries.clear(); format = Format::Zip; }
    return s;
}

Status Archive::openZip(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary); if (!f) return Status::IoError;
    if (fileSize < 22) return Status::Corrupt;
    size_t tail = (size_t)std::min<uint64_t>(fileSize, 65557 + 22);
    std::vector<uint8_t> t(tail); f.seekg(fileSize - tail); f.read((char*)t.data(), tail);
    long pos = -1;
    for (long i = (long)tail - 22; i >= 0; --i)
        if (rd32(&t[i]) == 0x06054B50u && i + 22 + rd16(&t[i + 20]) <= (long)tail) { pos = i; break; }
    if (pos < 0) return Status::Corrupt;
    const uint8_t* e = &t[pos];
    uint32_t count = rd16(e + 10), cdSize = rd32(e + 12), cdOff = rd32(e + 16);
    if (rd16(e + 8) == 0xFFFF || cdOff == 0xFFFFFFFFu || count == 0xFFFF) return Status::Unsupported;   // ZIP64
    comment.assign((const char*)e + 22, rd16(e + 20));
    uint64_t eocdAbs = fileSize - tail + pos;
    if (eocdAbs < (uint64_t)cdSize + cdOff) return Status::Corrupt;
    base = eocdAbs - cdSize - cdOff;
    std::vector<uint8_t> cd(cdSize); f.seekg(base + cdOff); f.read((char*)cd.data(), cdSize);
    if (!f) return Status::Corrupt;
    size_t o = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (o + 46 > cd.size() || rd32(&cd[o]) != 0x02014B50u) return Status::Corrupt;
        const uint8_t* c = &cd[o]; Entry en;
        en.flags = rd16(c + 8); en.method = rd16(c + 10); en.dosTime = rd16(c + 12); en.dosDate = rd16(c + 14);
        en.crc = rd32(c + 16); en.csize = rd32(c + 20); en.usize = rd32(c + 24);
        uint16_t nl = rd16(c + 28), xl = rd16(c + 30), cl = rd16(c + 32);
        en.attr = rd32(c + 38); en.localOffset = rd32(c + 42);
        if (o + 46 + nl + xl + cl > cd.size()) return Status::Corrupt;
        en.name.assign((const char*)c + 46, nl);
        parseExtra(en, c + 46 + nl, xl);
        entries.push_back(std::move(en)); o += 46 + nl + xl + cl;
    }
    return Status::Ok;
}

Status Archive::readRaw(const Entry& e, std::vector<uint8_t>& raw) const {
    if (format != Format::Zip) return Status::Unsupported;
    std::ifstream f(path, std::ios::binary); if (!f) return Status::IoError;
    uint8_t h[30]; f.seekg(base + e.localOffset); f.read((char*)h, 30);
    if (!f || rd32(h) != 0x04034B50u) return Status::Corrupt;
    uint64_t start = base + e.localOffset + 30 + rd16(h + 26) + rd16(h + 28);
    if (start + e.csize > fileSize) return Status::Corrupt;
    raw.resize((size_t)e.csize); f.seekg(start); f.read((char*)raw.data(), (std::streamsize)e.csize);
    return f ? Status::Ok : Status::IoError;
}

Status Archive::read(const Entry& e, const std::string& pw, std::vector<uint8_t>& out) const {
    out.clear(); if (e.isDir()) return Status::Ok;
    if (format == Format::SevenZip) return read7z(*this, e, out);
    if (format == Format::Tar || format == Format::TarGz) return readTar(*this, e, out);
    std::vector<uint8_t> raw; if (auto s = readRaw(e, raw); s != Status::Ok) return s;
    size_t off = 0, end = raw.size(); uint16_t method = e.method;
    if (e.method == 99) {
        if (e.aes != 3) return Status::Unsupported;                  // only AES-256 (what WinZip/7-Zip/WinRAR use by default)
        if (pw.empty()) return Status::NeedPassword;
        if (raw.size() < 16 + 2 + 10) return Status::Corrupt;
        auto keys = crypto::pbkdf2HmacSha1(pw, raw.data(), 16, 1000, 66);
        if (raw[16] != keys[64] || raw[17] != keys[65]) return Status::WrongPassword;
        size_t dl = raw.size() - 18 - 10; uint8_t mac[20];
        crypto::hmacSha1(keys.data() + 32, 32, raw.data() + 18, dl, mac);
        if (std::memcmp(mac, raw.data() + 18 + dl, 10) != 0) return Status::Corrupt;
        crypto::winzipCtr(keys.data(), raw.data() + 18, dl);
        off = 18; end = 18 + dl; method = e.realMethod;
    } else if (e.encrypted()) {
        if (pw.empty()) return Status::NeedPassword;
        if (raw.size() < 12) return Status::Corrupt;
        ZipKeys k(pw); uint8_t last = 0;
        for (int i = 0; i < 12; ++i) last = k.decrypt(raw[i]);
        uint8_t expect = (e.flags & 8) ? (uint8_t)(e.dosTime >> 8) : (uint8_t)(e.crc >> 24);
        if (last != expect) return Status::WrongPassword;
        for (size_t i = 12; i < raw.size(); ++i) raw[i] = k.decrypt(raw[i]);
        off = 12;
    }
    if (method == 0) out.assign(raw.begin() + off, raw.begin() + end);
    else if (method == 8) { out.reserve((size_t)e.usize); if (!inflateBuffer(raw.data() + off, end - off, out)) return e.encrypted() ? Status::WrongPassword : Status::Corrupt; }
    else return Status::Unsupported;
    if (out.size() != e.usize || (e.hasCrc && crc32(0, out.data(), out.size()) != e.crc)) return (e.encrypted() && e.method != 99) ? Status::WrongPassword : Status::Corrupt;
    return Status::Ok;
}
Status Archive::test(const Entry& e, const std::string& pw) const { std::vector<uint8_t> tmp; return read(e, pw, tmp); }
bool Archive::hasEncrypted() const { for (auto& e : entries) if (e.encrypted()) return true; return false; }
uint64_t Archive::totalUnpacked() const { uint64_t s = 0; for (auto& e : entries) s += e.usize; return s; }
uint64_t Archive::totalPacked() const { uint64_t s = 0; for (auto& e : entries) s += e.csize; return s; }

// ---------------------------------------------------------------- Writer
struct Writer::Impl {
    std::ofstream f; std::filesystem::path path; std::vector<Entry> ents; uint64_t pos = 0;
    Format fmt = Format::Zip; int crypto = 0, level = 3; std::vector<PendingEntry> pending;
};
Writer::~Writer() { if (d) { d->f.close(); delete d; } }
bool Writer::begin(const std::filesystem::path& p, Format fmt) {
    d = new Impl; d->path = p; d->fmt = fmt;
    d->f.open(p, std::ios::binary | std::ios::trunc); return (bool)d->f;
}
void Writer::setCrypto(int mode) { if (d) d->crypto = mode; }
void Writer::abort() { if (d) { d->f.close(); std::error_code ec; std::filesystem::remove(d->path, ec); } }

static bool writeLocal(Writer::Impl& d, Entry& e, const uint8_t* data, size_t n) {
    if (d.pos + n + e.name.size() + 64 > 0xFFFFFFFFull) return false;
    e.localOffset = (uint32_t)d.pos; auto ex = aesExtra(e);
    std::vector<uint8_t> h; wr32(h, 0x04034B50u); wr16(h, e.aes ? 51 : 20); wr16(h, e.flags); wr16(h, e.method); wr16(h, e.dosTime); wr16(h, e.dosDate);
    wr32(h, e.hasCrc ? e.crc : 0); wr32(h, (uint32_t)e.csize); wr32(h, (uint32_t)e.usize); wr16(h, (uint16_t)e.name.size()); wr16(h, (uint16_t)ex.size());
    h.insert(h.end(), e.name.begin(), e.name.end()); h.insert(h.end(), ex.begin(), ex.end());
    d.f.write((const char*)h.data(), (std::streamsize)h.size()); if (n) d.f.write((const char*)data, (std::streamsize)n);
    d.pos += h.size() + n; d.ents.push_back(e); return (bool)d.f;
}

Status Writer::addData(const std::string& name, const uint8_t* data, size_t n, int level, const std::string& pw,
                       uint16_t dt, uint16_t dd, uint32_t attr) {
    if (d->fmt != Format::Zip) { PendingEntry pe; pe.name = name; pe.data.assign(data, data + n); pe.dosTime = dt; pe.dosDate = dd; pe.attr = attr; d->pending.push_back(std::move(pe)); d->level = level; return Status::Ok; }
    if (n > 0xFFFFFFF0ull) return Status::Unsupported;
    Entry e; e.name = name; e.flags = 0x800; e.dosTime = dt; e.dosDate = dd; e.attr = attr; e.usize = n; e.crc = crc32(0, data, n);
    std::vector<uint8_t> comp; const uint8_t* src = data; size_t sn = n; e.method = 0;
    if (level > 0 && n > 0) {
        deflateBuffer(data, n, level, comp);
        if (comp.size() < n) { e.method = 8; src = comp.data(); sn = comp.size(); }
    }
    std::vector<uint8_t> enc;
    if (!pw.empty() && d->crypto == 1) {                                       // WinZip AES-256, AE-2
        uint8_t salt[16]; crypto::randomBytes(salt, 16);
        auto keys = crypto::pbkdf2HmacSha1(pw, salt, 16, 1000, 66);
        std::vector<uint8_t> ct(src, src + sn); crypto::winzipCtr(keys.data(), ct.data(), ct.size());
        uint8_t mac[20]; crypto::hmacSha1(keys.data() + 32, 32, ct.data(), ct.size(), mac);
        enc.insert(enc.end(), salt, salt + 16); enc.push_back(keys[64]); enc.push_back(keys[65]);
        enc.insert(enc.end(), ct.begin(), ct.end()); enc.insert(enc.end(), mac, mac + 10);
        e.flags |= 1; e.realMethod = e.method; e.method = 99; e.aes = 3; e.aesVersion = 2; e.hasCrc = false;
        src = enc.data(); sn = enc.size();
    } else if (!pw.empty()) {                                                   // legacy ZipCrypto
        static std::mt19937 rng{std::random_device{}()};
        ZipKeys k(pw); e.flags |= 1; enc.reserve(sn + 12);
        for (int i = 0; i < 11; ++i) enc.push_back(k.encrypt((uint8_t)rng()));
        enc.push_back(k.encrypt((uint8_t)(e.crc >> 24)));
        for (size_t i = 0; i < sn; ++i) enc.push_back(k.encrypt(src[i]));
        src = enc.data(); sn = enc.size();
    }
    e.csize = sn;
    return writeLocal(*d, e, src, sn) ? Status::Ok : Status::IoError;
}
Status Writer::addDir(const std::string& name, uint16_t dt, uint16_t dd) {
    std::string n = name; if (n.empty() || n.back() != '/') n += '/';
    if (d->fmt != Format::Zip) { PendingEntry pe; pe.name = n; pe.dir = true; pe.dosTime = dt; pe.dosDate = dd; pe.attr = 0x10; d->pending.push_back(std::move(pe)); return Status::Ok; }
    Entry e; e.name = n; e.flags = 0x800; e.dosTime = dt; e.dosDate = dd; e.attr = 0x10;
    return writeLocal(*d, e, nullptr, 0) ? Status::Ok : Status::IoError;
}
Status Writer::addRaw(const Entry& src, const std::vector<uint8_t>& raw) {
    if (d->fmt != Format::Zip) return Status::Unsupported;
    Entry e = src; e.flags &= ~8; e.csize = raw.size();
    return writeLocal(*d, e, raw.data(), raw.size()) ? Status::Ok : Status::IoError;
}
bool Writer::finish(const std::string& comment) {
    if (d->fmt != Format::Zip) {
        d->f.close(); bool ok = d->fmt == Format::SevenZip ? write7zFile(d->path, d->pending, d->level)
                                                          : writeTarFile(d->path, d->pending, d->fmt == Format::TarGz, d->level);
        return ok;
    }
    std::vector<uint8_t> cd;
    for (auto& e : d->ents) {
        auto ex = aesExtra(e);
        wr32(cd, 0x02014B50u); wr16(cd, 20); wr16(cd, e.aes ? 51 : 20); wr16(cd, e.flags); wr16(cd, e.method); wr16(cd, e.dosTime); wr16(cd, e.dosDate);
        wr32(cd, e.hasCrc ? e.crc : 0); wr32(cd, (uint32_t)e.csize); wr32(cd, (uint32_t)e.usize); wr16(cd, (uint16_t)e.name.size()); wr16(cd, (uint16_t)ex.size()); wr16(cd, 0);
        wr16(cd, 0); wr16(cd, 0); wr32(cd, e.attr); wr32(cd, (uint32_t)e.localOffset);
        cd.insert(cd.end(), e.name.begin(), e.name.end()); cd.insert(cd.end(), ex.begin(), ex.end());
    }
    uint32_t cdOff = (uint32_t)d->pos; d->f.write((const char*)cd.data(), (std::streamsize)cd.size());
    std::vector<uint8_t> eo; wr32(eo, 0x06054B50u); wr16(eo, 0); wr16(eo, 0);
    wr16(eo, (uint16_t)d->ents.size()); wr16(eo, (uint16_t)d->ents.size()); wr32(eo, (uint32_t)cd.size()); wr32(eo, cdOff);
    size_t cl = std::min<size_t>(comment.size(), 65535); wr16(eo, (uint16_t)cl); eo.insert(eo.end(), comment.begin(), comment.begin() + (std::ptrdiff_t)cl);
    d->f.write((const char*)eo.data(), (std::streamsize)eo.size()); d->f.flush(); bool ok = (bool)d->f; d->f.close(); return ok;
}

// ---------------------------------------------------------------- Repair
int repair(const std::filesystem::path& src, const std::filesystem::path& dst) {
    std::ifstream f(src, std::ios::binary); if (!f) return -1;
    std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)), {}); f.close();
    Writer w; if (!w.begin(dst)) return -1;
    int recovered = 0;
    for (size_t p = 0; p + 30 <= b.size();) {
        if (rd32(&b[p]) != 0x04034B50u) { ++p; continue; }
        const uint8_t* h = &b[p]; Entry e;
        e.flags = rd16(h + 6); e.method = rd16(h + 8); e.dosTime = rd16(h + 10); e.dosDate = rd16(h + 12);
        e.crc = rd32(h + 14); e.csize = rd32(h + 18); e.usize = rd32(h + 22);
        size_t nl = rd16(h + 26), xl = rd16(h + 28), ds = p + 30 + nl + xl;
        if (ds > b.size() || nl == 0) { ++p; continue; }
        e.name.assign((const char*)h + 30, nl); parseExtra(e, h + 30 + nl, xl);
        size_t len = (size_t)e.csize; bool ok = true;
        if ((e.flags & 8) || (len == 0 && e.method == 8 && !e.isDir())) {
            if (e.flags & 1) { ++p; continue; }                       // size unknowable for encrypted+descriptor
            std::vector<uint8_t> tmp; size_t used = 0;
            if (e.method == 8 && inflateBuffer(&b[ds], b.size() - ds, tmp, &used)) {
                len = used; e.usize = tmp.size(); e.crc = crc32(0, tmp.data(), tmp.size());
            } else ok = false;
        }
        if (!ok || ds + len > b.size()) { ++p; continue; }
        e.csize = len; e.attr = e.isDir() ? 0x10 : 0;
        std::vector<uint8_t> raw(b.begin() + (std::ptrdiff_t)ds, b.begin() + (std::ptrdiff_t)(ds + len));
        if (w.addRaw(e, raw) == Status::Ok) ++recovered;
        p = ds + len;
    }
    w.finish("Repaired by Tavrynexo Archive"); return recovered;
}

} // namespace tvx
