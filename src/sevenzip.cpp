// Tavrynexo Archive - 7z container back end (read: Copy / LZMA / LZMA2 / BCJ-x86 / Delta, write: Copy / LZMA)
#include "lzma.hpp"
#include "zipcore.hpp"
#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <cstring>
#include <fstream>
#include <functional>

namespace tvx {
namespace {

struct Bad {};
struct Rd {
    const uint8_t* p; size_t n, pos = 0;
    uint8_t u8() { if (pos >= n) throw Bad(); return p[pos++]; }
    uint32_t u32() { uint32_t v = 0; for (int i = 0; i < 4; ++i) v |= (uint32_t)u8() << (8 * i); return v; }
    uint64_t u64() { uint64_t v = 0; for (int i = 0; i < 8; ++i) v |= (uint64_t)u8() << (8 * i); return v; }
    uint64_t num() {
        uint8_t fb = u8(), mask = 0x80; uint64_t v = 0;
        for (int i = 0; i < 8; ++i) {
            if ((fb & mask) == 0) { v += (uint64_t)(fb & (mask - 1)) << (8 * i); return v; }
            v |= (uint64_t)u8() << (8 * i); mask >>= 1;
        }
        return v;
    }
    void skip(uint64_t k) { if (k > n - pos) throw Bad(); pos += (size_t)k; }
};
std::vector<bool> bitVec(Rd& r, size_t n) {
    std::vector<bool> v(n); uint8_t cur = 0, mask = 0;
    for (size_t i = 0; i < n; ++i) { if (!mask) { cur = r.u8(); mask = 0x80; } v[i] = cur & mask; mask >>= 1; }
    return v;
}
struct Dig { bool def = false; uint32_t crc = 0; };
std::vector<Dig> readDigests(Rd& r, size_t n) {
    uint8_t all = r.u8(); std::vector<bool> def = all ? std::vector<bool>(n, true) : bitVec(r, n);
    std::vector<Dig> d(n); for (size_t i = 0; i < n; ++i) if (def[i]) { d[i].def = true; d[i].crc = r.u32(); }
    return d;
}

struct Coder { uint32_t id = 0; std::vector<uint8_t> props; uint32_t numIn = 1, numOut = 1; };
struct Folder {
    std::vector<Coder> coders; std::vector<std::pair<uint32_t, uint32_t>> bind;     // (inIndex, outIndex)
    std::vector<uint32_t> packedIn; std::vector<uint64_t> unpack; uint32_t numOut = 0; size_t firstPack = 0; bool hasCrc = false; uint32_t crc = 0;
    uint32_t mainOut() const { for (uint32_t o = 0; o < numOut; ++o) { bool bound = false; for (auto& b : bind) if (b.second == o) bound = true; if (!bound) return o; } return 0; }
};
struct Sub { uint32_t folder; uint64_t offset, size; bool hasCrc; uint32_t crc; };
struct Data { uint64_t dataStart = 32; std::vector<uint64_t> packSize, packOff; std::vector<Folder> folders; std::vector<Sub> subs; };

Folder readFolder(Rd& r) {
    Folder f; uint64_t nc = r.num(); if (nc == 0 || nc > 32) throw Bad();
    uint32_t totalIn = 0, totalOut = 0;
    for (uint64_t i = 0; i < nc; ++i) {
        Coder c; uint8_t fl = r.u8(); if (fl & 0x80) throw Bad();
        size_t idSize = fl & 0xF; for (size_t k = 0; k < idSize; ++k) c.id = (c.id << 8) | r.u8();
        if (fl & 0x10) { c.numIn = (uint32_t)r.num(); c.numOut = (uint32_t)r.num(); }
        if (fl & 0x20) { size_t ps = (size_t)r.num(); for (size_t k = 0; k < ps; ++k) c.props.push_back(r.u8()); }
        totalIn += c.numIn; totalOut += c.numOut; f.coders.push_back(std::move(c));
    }
    f.numOut = totalOut; if (totalOut == 0) throw Bad();
    for (uint32_t i = 0; i + 1 < totalOut; ++i) { uint32_t in = (uint32_t)r.num(), out = (uint32_t)r.num(); f.bind.push_back({in, out}); }
    uint32_t numPacked = totalIn - (uint32_t)f.bind.size();
    if (numPacked == 1) { for (uint32_t i = 0; i < totalIn; ++i) { bool bound = false; for (auto& b : f.bind) if (b.first == i) bound = true; if (!bound) { f.packedIn.push_back(i); break; } } }
    else for (uint32_t i = 0; i < numPacked; ++i) f.packedIn.push_back((uint32_t)r.num());
    return f;
}

void readStreams(Rd& r, Data& d) {
    bool haveSubs = false; uint64_t packPos = 0;
    for (;;) {
        uint8_t id = r.u8(); if (id == 0) break;
        if (id == 0x06) {
            packPos = r.num(); uint64_t np = r.num();
            for (;;) { uint8_t t = r.u8(); if (t == 0) break; if (t == 0x09) for (uint64_t i = 0; i < np; ++i) d.packSize.push_back(r.num()); else if (t == 0x0A) readDigests(r, (size_t)np); else throw Bad(); }
            uint64_t o = packPos; for (auto s : d.packSize) { d.packOff.push_back(o); o += s; }
        } else if (id == 0x07) {
            if (r.u8() != 0x0B) throw Bad(); uint64_t nf = r.num(); if (r.u8() != 0) throw Bad();
            size_t pk = 0; for (uint64_t i = 0; i < nf; ++i) { Folder f = readFolder(r); f.firstPack = pk; pk += f.packedIn.size(); d.folders.push_back(std::move(f)); }
            for (;;) {
                uint8_t t = r.u8(); if (t == 0) break;
                if (t == 0x0C) { for (auto& f : d.folders) for (uint32_t k = 0; k < f.numOut; ++k) f.unpack.push_back(r.num()); }
                else if (t == 0x0A) { auto dg = readDigests(r, d.folders.size()); for (size_t i = 0; i < dg.size(); ++i) { d.folders[i].hasCrc = dg[i].def; d.folders[i].crc = dg[i].crc; } }
                else throw Bad();
            }
        } else if (id == 0x08) {
            haveSubs = true; size_t nf = d.folders.size(); std::vector<uint64_t> numSub(nf, 1); uint8_t t = r.u8();
            if (t == 0x0D) { for (auto& n : numSub) n = r.num(); t = r.u8(); }
            std::vector<uint64_t> sizes;
            for (size_t i = 0; i < nf; ++i) {
                uint64_t fs = d.folders[i].unpack.at(d.folders[i].mainOut());
                if (numSub[i] == 0) continue;
                uint64_t sum = 0;
                if (t == 0x09) { for (uint64_t j = 1; j < numSub[i]; ++j) { uint64_t s = r.num(); sizes.push_back(s); sum += s; } if (sum > fs) throw Bad(); sizes.push_back(fs - sum); }
                else { if (numSub[i] != 1) throw Bad(); sizes.push_back(fs); }
            }
            if (t == 0x09) t = r.u8();
            size_t unknown = 0; for (size_t i = 0; i < nf; ++i) unknown += (numSub[i] == 1 && d.folders[i].hasCrc) ? 0 : (size_t)numSub[i];
            std::vector<Dig> dg;
            while (t != 0) { if (t == 0x0A) dg = readDigests(r, unknown); else throw Bad(); t = r.u8(); }
            size_t si = 0, di = 0;
            for (size_t i = 0; i < nf; ++i) {
                uint64_t off = 0;
                for (uint64_t j = 0; j < numSub[i]; ++j) {
                    Sub s{(uint32_t)i, off, sizes.at(si++), false, 0};
                    if (numSub[i] == 1 && d.folders[i].hasCrc) { s.hasCrc = true; s.crc = d.folders[i].crc; }
                    else { if (di < dg.size() && dg[di].def) { s.hasCrc = true; s.crc = dg[di].crc; } ++di; }
                    off += s.size; d.subs.push_back(s);
                }
            }
        } else throw Bad();
    }
    if (!haveSubs) for (size_t i = 0; i < d.folders.size(); ++i) d.subs.push_back({(uint32_t)i, 0, d.folders[i].unpack.at(d.folders[i].mainOut()), d.folders[i].hasCrc, d.folders[i].crc});
}

Status decodeFolder(const std::filesystem::path& path, const Data& d, size_t fi, std::vector<uint8_t>& out) {
    const Folder& f = d.folders.at(fi);
    std::ifstream file(path, std::ios::binary); if (!file) return Status::IoError;
    std::function<Status(uint32_t, std::vector<uint8_t>&)> dec = [&](uint32_t outIdx, std::vector<uint8_t>& res) -> Status {
        uint32_t ci = 0, inStart = 0, outStart = 0;
        for (; ci < f.coders.size(); ++ci) { if (outIdx < outStart + f.coders[ci].numOut) break; inStart += f.coders[ci].numIn; outStart += f.coders[ci].numOut; }
        if (ci >= f.coders.size()) return Status::Corrupt;
        const Coder& c = f.coders[ci]; if (c.numIn != 1 || c.numOut != 1) return Status::Unsupported;
        std::vector<uint8_t> in; bool bound = false;
        for (auto& b : f.bind) if (b.first == inStart) { bound = true; if (auto s = dec(b.second, in); s != Status::Ok) return s; }
        if (!bound) {
            size_t k = 0; for (; k < f.packedIn.size(); ++k) if (f.packedIn[k] == inStart) break;
            if (k == f.packedIn.size()) return Status::Corrupt;
            size_t pi = f.firstPack + k; if (pi >= d.packSize.size()) return Status::Corrupt;
            in.resize((size_t)d.packSize[pi]); file.seekg((std::streamoff)(d.dataStart + d.packOff[pi])); file.read((char*)in.data(), (std::streamsize)in.size());
            if (!file) return Status::Corrupt;
        }
        uint64_t outSize = f.unpack.at(outIdx);
        switch (c.id) {
        case 0x00: res = std::move(in); break;
        case 0x030101: if (c.props.size() < 5 || !lzmaDecode(c.props.data(), in.data(), in.size(), outSize, res)) return Status::Corrupt; break;
        case 0x21: if (!lzma2Decode(in.data(), in.size(), outSize, res)) return Status::Corrupt; break;
        case 0x03030103: case 0x04: res = std::move(in); bcjX86Decode(res.data(), res.size()); break;
        case 0x03: res = std::move(in); deltaDecode(res.data(), res.size(), (c.props.empty() ? 0 : c.props[0]) + 1u); break;
        default: return Status::Unsupported;                 // AES-encrypted 7z, BCJ2, PPMd, ...
        }
        if (res.size() != outSize) return Status::Corrupt;
        return Status::Ok;
    };
    return dec(f.mainOut(), out);
}

std::string utf16to8(const std::vector<uint16_t>& w) {
    std::string s;
    for (size_t i = 0; i < w.size(); ++i) {
        uint32_t c = w[i];
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < w.size() && w[i + 1] >= 0xDC00 && w[i + 1] < 0xE000) { c = 0x10000 + ((c - 0xD800) << 10) + (w[i + 1] - 0xDC00); ++i; }
        if (c < 0x80) s += (char)c;
        else if (c < 0x800) { s += (char)(0xC0 | (c >> 6)); s += (char)(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { s += (char)(0xE0 | (c >> 12)); s += (char)(0x80 | ((c >> 6) & 0x3F)); s += (char)(0x80 | (c & 0x3F)); }
        else { s += (char)(0xF0 | (c >> 18)); s += (char)(0x80 | ((c >> 12) & 0x3F)); s += (char)(0x80 | ((c >> 6) & 0x3F)); s += (char)(0x80 | (c & 0x3F)); }
    }
    return s;
}
std::vector<uint16_t> utf8to16(const std::string& s) {
    std::vector<uint16_t> w;
    for (size_t i = 0; i < s.size();) {
        uint32_t c = (uint8_t)s[i]; int n = 0;
        if (c < 0x80) n = 0; else if ((c >> 5) == 6) { c &= 0x1F; n = 1; } else if ((c >> 4) == 14) { c &= 0x0F; n = 2; } else { c &= 0x07; n = 3; }
        ++i; for (int k = 0; k < n && i < s.size(); ++k, ++i) c = (c << 6) | ((uint8_t)s[i] & 0x3F);
        if (c >= 0x10000) { c -= 0x10000; w.push_back((uint16_t)(0xD800 + (c >> 10))); w.push_back((uint16_t)(0xDC00 + (c & 0x3FF))); } else w.push_back((uint16_t)c);
    }
    return w;
}
int64_t ftToUnix(uint64_t ft) { return (int64_t)(ft / 10000000ull) - 11644473600ll; }
}

// ================================================================ reader
Status open7z(Archive& a) {
    try {
        std::ifstream f(a.path, std::ios::binary); if (!f) return Status::IoError;
        uint8_t sh[32]; f.read((char*)sh, 32); if (!f) return Status::Corrupt;
        if (crc32(0, sh + 12, 20) != (uint32_t)(sh[8] | (sh[9] << 8) | (sh[10] << 16) | ((uint32_t)sh[11] << 24))) return Status::Corrupt;
        Rd hs{sh + 12, 20}; uint64_t off = hs.u64(), size = hs.u64(); uint32_t hcrc = hs.u32();
        a.base = 0; auto sd = std::make_shared<Data>(); a.priv = sd;
        if (size == 0) return Status::Ok;
        if (32 + off + size > a.fileSize) return Status::Corrupt;
        std::vector<uint8_t> hdr((size_t)size); f.seekg((std::streamoff)(32 + off)); f.read((char*)hdr.data(), (std::streamsize)size);
        if (!f || crc32(0, hdr.data(), hdr.size()) != hcrc) return Status::Corrupt;
        for (int depth = 0;; ++depth) {
            if (depth > 4 || hdr.empty()) return Status::Corrupt;
            if (hdr[0] == 0x17) {                                       // encoded header: LZMA-compressed real header
                Rd r{hdr.data(), hdr.size(), 1}; Data tmp; readStreams(r, tmp);
                if (tmp.folders.empty()) return Status::Corrupt;
                std::vector<uint8_t> real; if (auto s = decodeFolder(a.path, tmp, 0, real); s != Status::Ok) return s;
                if (tmp.folders[0].hasCrc && crc32(0, real.data(), real.size()) != tmp.folders[0].crc) return Status::Corrupt;
                hdr = std::move(real); continue;
            }
            if (hdr[0] != 0x01) return Status::Corrupt;
            break;
        }
        Rd r{hdr.data(), hdr.size(), 1};
        struct F { std::string name; bool emptyStream = false, emptyFile = false, hasT = false, hasA = false; uint64_t mt = 0; uint32_t attr = 0; };
        std::vector<F> files;
        for (;;) {
            uint8_t id = r.u8(); if (id == 0) break;
            if (id == 0x02) { for (;;) { uint8_t t = r.u8(); if (t == 0) break; r.skip(r.num()); } }
            else if (id == 0x03) { Data dummy; readStreams(r, dummy); }
            else if (id == 0x04) readStreams(r, *sd);
            else if (id == 0x05) {
                size_t nf = (size_t)r.num(); files.assign(nf, F{}); std::vector<bool> es, ef; size_t numEmpty = 0;
                for (;;) {
                    uint64_t type = r.num(); if (type == 0) break; uint64_t psz = r.num(); if (psz > r.n - r.pos) throw Bad();
                    Rd p{r.p + r.pos, (size_t)psz}; r.skip(psz);
                    if (type == 0x0E) { es = bitVec(p, nf); for (size_t i = 0; i < nf; ++i) if (es[i]) { files[i].emptyStream = true; ++numEmpty; } }
                    else if (type == 0x0F) { ef = bitVec(p, numEmpty); size_t k = 0; for (size_t i = 0; i < nf; ++i) if (files[i].emptyStream) files[i].emptyFile = ef[k++]; }
                    else if (type == 0x11) {
                        if (p.u8() != 0) throw Bad();
                        for (size_t i = 0; i < nf; ++i) { std::vector<uint16_t> w; for (;;) { uint16_t c = (uint16_t)(p.u8() | (p.u8() << 8)); if (!c) break; w.push_back(c); } files[i].name = utf16to8(w); }
                    } else if (type == 0x14 || type == 0x15) {
                        uint8_t all = p.u8(); std::vector<bool> def = all ? std::vector<bool>(nf, true) : bitVec(p, nf);
                        if (p.u8() != 0) throw Bad();
                        for (size_t i = 0; i < nf; ++i) if (def[i]) { if (type == 0x14) { files[i].mt = p.u64(); files[i].hasT = true; } else { files[i].attr = p.u32(); files[i].hasA = true; } }
                    }
                }
            } else throw Bad();
        }
        size_t si = 0;
        for (auto& fi : files) {
            Entry e; std::string n = fi.name; std::replace(n.begin(), n.end(), '\\', '/');
            bool dir = fi.emptyStream && !fi.emptyFile; if (fi.hasA && (fi.attr & 0x10)) dir = true;
            e.name = (dir && (n.empty() || n.back() != '/')) ? n + "/" : n; e.flags = 0x800; e.method = 0; e.attr = fi.hasA ? (fi.attr & 0xFFFF) : (dir ? 0x10 : 0x20);
            if (fi.hasT) toDos(ftToUnix(fi.mt), e.dosTime, e.dosDate); else { e.dosDate = 0x21; }
            if (!fi.emptyStream) {
                if (si >= sd->subs.size()) return Status::Corrupt;
                const Sub& s = sd->subs[si++]; e.usize = s.size; e.folder = (int)s.folder; e.folderOffset = s.offset; e.hasCrc = s.hasCrc; e.crc = s.crc;
                const Folder& fo = sd->folders[s.folder]; uint64_t fu = fo.unpack.at(fo.mainOut()), fp = 0;
                for (size_t k = 0; k < fo.packedIn.size(); ++k) if (fo.firstPack + k < sd->packSize.size()) fp += sd->packSize[fo.firstPack + k];
                e.csize = fu ? (uint64_t)((double)fp * (double)s.size / (double)fu) : 0;
            } else e.hasCrc = false;
            a.entries.push_back(std::move(e));
        }
        return Status::Ok;
    } catch (const Bad&) { return Status::Corrupt; } catch (const std::out_of_range&) { return Status::Corrupt; }
}

Status read7z(const Archive& a, const Entry& e, std::vector<uint8_t>& out) {
    out.clear(); if (e.isDir() || e.folder < 0) return Status::Ok;
    auto sd = std::static_pointer_cast<Data>(a.priv); if (!sd) return Status::Corrupt;
    try {
        if (a.cacheFolder != e.folder || !a.cache) {
            auto buf = std::make_shared<std::vector<uint8_t>>();
            if (auto s = decodeFolder(a.path, *sd, (size_t)e.folder, *buf); s != Status::Ok) return s;
            a.cache = buf; a.cacheFolder = e.folder;
        }
    } catch (const std::exception&) { return Status::Corrupt; }
    if (e.folderOffset + e.usize > a.cache->size()) return Status::Corrupt;
    out.assign(a.cache->begin() + (std::ptrdiff_t)e.folderOffset, a.cache->begin() + (std::ptrdiff_t)(e.folderOffset + e.usize));
    if (e.hasCrc && crc32(0, out.data(), out.size()) != e.crc) return Status::Corrupt;
    return Status::Ok;
}

// ================================================================ writer
namespace {
void putNum(std::vector<uint8_t>& o, uint64_t v) {
    for (int i = 0; i < 8; ++i) if (v < (1ull << (7 * (i + 1)))) {
        o.push_back((uint8_t)(((0xFF00 >> i) & 0xFF) | (uint8_t)(v >> (8 * i)))); for (int j = 0; j < i; ++j) o.push_back((uint8_t)(v >> (8 * j))); return;
    }
    o.push_back(0xFF); for (int j = 0; j < 8; ++j) o.push_back((uint8_t)(v >> (8 * j)));
}
void put32(std::vector<uint8_t>& o, uint32_t v) { for (int i = 0; i < 4; ++i) o.push_back((uint8_t)(v >> (8 * i))); }
void put64(std::vector<uint8_t>& o, uint64_t v) { for (int i = 0; i < 8; ++i) o.push_back((uint8_t)(v >> (8 * i))); }
void putBits(std::vector<uint8_t>& o, const std::vector<bool>& b) {
    uint8_t cur = 0, mask = 0x80; for (bool x : b) { if (x) cur |= mask; mask >>= 1; if (!mask) { o.push_back(cur); cur = 0; mask = 0x80; } } if (mask != 0x80) o.push_back(cur);
}
void putProp(std::vector<uint8_t>& h, uint8_t id, const std::vector<uint8_t>& body) { h.push_back(id); putNum(h, body.size()); h.insert(h.end(), body.begin(), body.end()); }
}

bool write7zFile(const std::filesystem::path& path, const std::vector<PendingEntry>& items, int level) {
    // solid block = all non-empty files concatenated
    std::vector<uint8_t> solid; std::vector<size_t> streamIdx; std::vector<uint32_t> crcs; std::vector<uint64_t> sizes;
    for (size_t i = 0; i < items.size(); ++i) if (!items[i].dir && !items[i].data.empty()) {
        streamIdx.push_back(i); sizes.push_back(items[i].data.size()); crcs.push_back(crc32(0, items[i].data.data(), items[i].data.size()));
        solid.insert(solid.end(), items[i].data.begin(), items[i].data.end());
    }
    std::vector<uint8_t> packed; uint8_t props[5] = {0};
    if (!solid.empty()) { if (level <= 0) packed = solid; else lzmaEncode(solid.data(), solid.size(), level, packed, props); }

    std::vector<uint8_t> h; h.push_back(0x01);
    if (!solid.empty()) {
        h.push_back(0x04);
        h.push_back(0x06); putNum(h, 0); putNum(h, 1); h.push_back(0x09); putNum(h, packed.size()); h.push_back(0x00);
        h.push_back(0x07); h.push_back(0x0B); putNum(h, 1); h.push_back(0x00);
        putNum(h, 1);                                                    // one coder
        if (level <= 0) h.push_back(0x01), h.push_back(0x00);            // id size 1, id = Copy
        else { h.push_back(0x23); h.push_back(0x03); h.push_back(0x01); h.push_back(0x01); putNum(h, 5); h.insert(h.end(), props, props + 5); }
        h.push_back(0x0C); putNum(h, solid.size()); h.push_back(0x00);
        h.push_back(0x08); h.push_back(0x0D); putNum(h, streamIdx.size());
        if (streamIdx.size() > 1) { h.push_back(0x09); for (size_t i = 0; i + 1 < sizes.size(); ++i) putNum(h, sizes[i]); }
        h.push_back(0x0A); h.push_back(0x01); for (auto c : crcs) put32(h, c); h.push_back(0x00);
        h.push_back(0x00);
    }
    if (!items.empty()) {
        h.push_back(0x05); putNum(h, items.size());
        std::vector<bool> empty, emptyFile; bool anyEmpty = false;
        for (auto& it : items) { bool e = it.dir || it.data.empty(); empty.push_back(e); anyEmpty |= e; if (e) emptyFile.push_back(!it.dir); }
        if (anyEmpty) { std::vector<uint8_t> b; putBits(b, empty); putProp(h, 0x0E, b); b.clear(); putBits(b, emptyFile); putProp(h, 0x0F, b); }
        std::vector<uint8_t> nm{0}; for (auto& it : items) { std::string n = it.name; if (it.dir && !n.empty() && n.back() == '/') n.pop_back(); for (uint16_t c : utf8to16(n)) { nm.push_back((uint8_t)c); nm.push_back((uint8_t)(c >> 8)); } nm.push_back(0); nm.push_back(0); }
        putProp(h, 0x11, nm);
        std::vector<uint8_t> mt{1, 0}, at{1, 0};
        for (auto& it : items) { put64(mt, (uint64_t)(dosToUnix(it.dosTime, it.dosDate) + 11644473600ll) * 10000000ull); put32(at, it.dir ? 0x10u : 0x20u); }
        putProp(h, 0x14, mt); putProp(h, 0x15, at);
        h.push_back(0x00);
    }
    h.push_back(0x00);
    if (items.empty()) h.clear();

    std::vector<uint8_t> sh; sh.insert(sh.end(), {'7', 'z', 0xBC, 0xAF, 0x27, 0x1C, 0, 4});
    std::vector<uint8_t> st; put64(st, packed.size()); put64(st, h.size()); put32(st, h.empty() ? 0 : crc32(0, h.data(), h.size()));
    put32(sh, crc32(0, st.data(), st.size())); sh.insert(sh.end(), st.begin(), st.end());
    std::ofstream f(path, std::ios::binary | std::ios::trunc); if (!f) return false;
    f.write((const char*)sh.data(), (std::streamsize)sh.size()); f.write((const char*)packed.data(), (std::streamsize)packed.size()); f.write((const char*)h.data(), (std::streamsize)h.size());
    return (bool)f;
}
}
