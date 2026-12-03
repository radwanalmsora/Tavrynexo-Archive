// Tavrynexo Archive - TAR (ustar / pax / GNU long names) and TAR.GZ back end
#include "zipcore.hpp"
#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <cstring>
#include <fstream>
#include <map>

namespace tvx {
namespace {

inline uint32_t le32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

bool getBytes(const Archive& a, uint64_t off, size_t n, std::vector<uint8_t>& out) {
    if (a.mem) { if (off + n > a.mem->size()) return false; out.assign(a.mem->begin() + (std::ptrdiff_t)off, a.mem->begin() + (std::ptrdiff_t)(off + n)); return true; }
    std::ifstream f(a.path, std::ios::binary); if (!f) return false;
    out.resize(n); f.seekg((std::streamoff)off); f.read((char*)out.data(), (std::streamsize)n);
    return (bool)f || n == 0;
}
uint64_t total(const Archive& a) { return a.mem ? a.mem->size() : a.fileSize; }

uint64_t parseOctal(const uint8_t* p, size_t n) {
    if (p[0] & 0x80) { uint64_t v = p[0] & 0x7F; for (size_t i = 1; i < n; ++i) v = (v << 8) | p[i]; return v; }   // GNU base-256
    uint64_t v = 0; size_t i = 0; while (i < n && (p[i] == ' ' || p[i] == 0)) ++i;
    for (; i < n && p[i] >= '0' && p[i] <= '7'; ++i) v = (v << 3) | (uint64_t)(p[i] - '0');
    return v;
}
std::string cstr(const uint8_t* p, size_t n) { size_t l = 0; while (l < n && p[l]) ++l; return std::string((const char*)p, l); }
bool checksumOk(const uint8_t* h) {
    uint64_t sum = 0; for (int i = 0; i < 512; ++i) sum += (i >= 148 && i < 156) ? ' ' : h[i];
    return sum == parseOctal(h + 148, 8);
}
std::string normName(std::string n) {
    std::replace(n.begin(), n.end(), '\\', '/');
    while (n.rfind("./", 0) == 0) n.erase(0, 2);
    while (!n.empty() && n[0] == '/') n.erase(0, 1);
    return n;
}
// "len key=value\n" records
void parsePax(const std::vector<uint8_t>& d, std::map<std::string, std::string>& kv) {
    size_t p = 0;
    while (p < d.size()) {
        size_t sp = p; size_t len = 0; while (sp < d.size() && d[sp] >= '0' && d[sp] <= '9') len = len * 10 + (d[sp++] - '0');
        if (sp >= d.size() || d[sp] != ' ' || len == 0 || p + len > d.size()) break;
        std::string rec((const char*)&d[sp + 1], len - (sp + 1 - p)); if (!rec.empty() && rec.back() == '\n') rec.pop_back();
        size_t eq = rec.find('='); if (eq != std::string::npos) kv[rec.substr(0, eq)] = rec.substr(eq + 1);
        p += len;
    }
}
}

Status openTar(Archive& a, bool gz) {
    a.entries.clear();
    if (gz) {
        std::ifstream f(a.path, std::ios::binary); if (!f) return Status::IoError;
        std::vector<uint8_t> raw((std::istreambuf_iterator<char>(f)), {});
        if (raw.size() < 18 || raw[0] != 0x1F || raw[1] != 0x8B || raw[2] != 8) return Status::Corrupt;
        size_t p = 10; uint8_t fl = raw[3];
        if (fl & 4) { if (p + 2 > raw.size()) return Status::Corrupt; p += 2 + (raw[p] | (raw[p + 1] << 8)); }
        if (fl & 8) { while (p < raw.size() && raw[p]) ++p; ++p; }
        if (fl & 16) { while (p < raw.size() && raw[p]) ++p; ++p; }
        if (fl & 2) p += 2;
        if (p >= raw.size()) return Status::Corrupt;
        auto m = std::make_shared<std::vector<uint8_t>>(); size_t used = 0;
        if (!inflateBuffer(raw.data() + p, raw.size() - p, *m, &used)) return Status::Corrupt;
        if (p + used + 8 > raw.size() || le32(&raw[p + used]) != crc32(0, m->data(), m->size())) return Status::Corrupt;
        a.mem = m;
    }
    uint64_t size = total(a), off = 0; std::string longName; std::map<std::string, std::string> pax;
    std::vector<uint8_t> h;
    while (off + 512 <= size) {
        if (!getBytes(a, off, 512, h)) return Status::IoError;
        bool zero = true; for (int i = 0; i < 512; ++i) if (h[i]) { zero = false; break; }
        if (zero) break;
        if (!checksumOk(h.data())) { if (a.entries.empty() && longName.empty()) return Status::Corrupt; break; }
        uint64_t sz = parseOctal(&h[124], 12), data = off + 512, next = data + ((sz + 511) & ~511ull);
        char type = (char)h[156]; if (type == 0) type = '0';
        if (data + sz > size) return Status::Corrupt;
        if (type == 'L' || type == 'x') {
            std::vector<uint8_t> d; if (!getBytes(a, data, (size_t)sz, d)) return Status::IoError;
            if (type == 'L') longName = cstr(d.data(), d.size()); else parsePax(d, pax);
        } else if (type == 'g') { /* global pax header: ignored */ }
        else if (type == '0' || type == '7' || type == '5') {
            std::string name = pax.count("path") ? pax["path"] : (!longName.empty() ? longName : cstr(&h[0], 100));
            if (pax.empty() && longName.empty() && std::memcmp(&h[257], "ustar", 5) == 0) { std::string pre = cstr(&h[345], 155); if (!pre.empty()) name = pre + "/" + name; }
            if (pax.count("size")) sz = std::strtoull(pax["size"].c_str(), nullptr, 10), next = data + ((sz + 511) & ~511ull);
            int64_t mt = (int64_t)parseOctal(&h[136], 12); if (pax.count("mtime")) mt = (int64_t)std::strtod(pax["mtime"].c_str(), nullptr);
            Entry e; e.name = normName(name); bool dir = type == '5' || (!e.name.empty() && e.name.back() == '/');
            if (dir && (e.name.empty() || e.name.back() != '/')) e.name += '/';
            if (!e.name.empty()) {
                e.flags = 0x800; e.method = 0; e.usize = e.csize = dir ? 0 : sz; e.localOffset = data; e.hasCrc = false; e.attr = dir ? 0x10 : 0x20;
                toDos(mt, e.dosTime, e.dosDate); a.entries.push_back(std::move(e));
            }
            longName.clear(); pax.clear();
        } else { longName.clear(); pax.clear(); }            // symlinks, devices, ...: not listed
        off = next;
    }
    return Status::Ok;
}

Status readTar(const Archive& a, const Entry& e, std::vector<uint8_t>& out) {
    if (e.isDir()) { out.clear(); return Status::Ok; }
    return getBytes(a, e.localOffset, (size_t)e.usize, out) ? Status::Ok : Status::IoError;
}

// ---------------------------------------------------------------- writer
namespace {
void putOct(uint8_t* f, size_t n, uint64_t v) { for (size_t i = n - 1; i-- > 0;) { f[i] = (uint8_t)('0' + (v & 7)); v >>= 3; } f[n - 1] = 0; }
void header(std::vector<uint8_t>& out, const std::string& name, const std::string& prefix, uint64_t size, int64_t mtime, uint32_t mode, char type) {
    uint8_t h[512] = {0};
    std::memcpy(h, name.data(), std::min<size_t>(100, name.size())); putOct(h + 100, 8, mode); putOct(h + 108, 8, 0); putOct(h + 116, 8, 0);
    putOct(h + 124, 12, size); putOct(h + 136, 12, (uint64_t)std::max<int64_t>(0, mtime)); std::memset(h + 148, ' ', 8); h[156] = (uint8_t)type;
    std::memcpy(h + 257, "ustar\0", 6); h[263] = '0'; h[264] = '0'; putOct(h + 329, 8, 0); putOct(h + 337, 8, 0);
    std::memcpy(h + 345, prefix.data(), std::min<size_t>(155, prefix.size()));
    uint32_t sum = 0; for (int i = 0; i < 512; ++i) sum += h[i];
    for (int i = 5; i >= 0; --i) { h[148 + i] = (uint8_t)('0' + (sum & 7)); sum >>= 3; } h[154] = 0; h[155] = ' ';
    out.insert(out.end(), h, h + 512);
}
void pad(std::vector<uint8_t>& out) { while (out.size() % 512) out.push_back(0); }
bool splitName(const std::string& n, std::string& pre, std::string& nm) {
    if (n.size() <= 100) { pre.clear(); nm = n; return true; }
    for (size_t i = n.size(); i-- > 0;) if (n[i] == '/' && i <= 155 && n.size() - i - 1 <= 100 && i > 0) { pre = n.substr(0, i); nm = n.substr(i + 1); return true; }
    return false;
}
}

bool writeTarFile(const std::filesystem::path& p, const std::vector<PendingEntry>& items, bool gz, int level) {
    std::vector<uint8_t> tar;
    for (auto& it : items) {
        std::string name = it.name; bool dir = it.dir; if (dir && name.back() != '/') name += '/';
        std::string pre, nm; bool ascii = std::all_of(name.begin(), name.end(), [](unsigned char c) { return c < 128; });
        bool simple = ascii && splitName(name, pre, nm);
        int64_t mt = dosToUnix(it.dosTime, it.dosDate);
        if (!simple) {                                                                    // pax extended header carries the UTF-8 / long path
            std::string body; std::string rec = " path=" + name + "\n"; size_t len = rec.size() + 1;
            while (std::to_string(len).size() + rec.size() != len) len = std::to_string(len).size() + rec.size();
            body = std::to_string(len) + rec;
            header(tar, "PaxHeader/entry", "", body.size(), mt, 0644, 'x'); tar.insert(tar.end(), body.begin(), body.end()); pad(tar);
            nm = name.substr(0, 100); pre.clear();
            if (nm.size() == 100 && nm.back() == '/') nm.pop_back();
        }
        header(tar, nm, pre, dir ? 0 : it.data.size(), mt, dir ? 0755 : 0644, dir ? '5' : '0');
        if (!dir) { tar.insert(tar.end(), it.data.begin(), it.data.end()); pad(tar); }
    }
    tar.insert(tar.end(), 1024, 0);
    std::ofstream f(p, std::ios::binary | std::ios::trunc); if (!f) return false;
    if (!gz) { f.write((const char*)tar.data(), (std::streamsize)tar.size()); return (bool)f; }
    std::vector<uint8_t> z{0x1F, 0x8B, 8, 0, 0, 0, 0, 0, 0, 3};
    deflateBuffer(tar.data(), tar.size(), std::max(1, level), z);
    uint32_t c = crc32(0, tar.data(), tar.size()), sz = (uint32_t)tar.size();
    for (int i = 0; i < 4; ++i) z.push_back((uint8_t)(c >> (8 * i)));
    for (int i = 0; i < 4; ++i) z.push_back((uint8_t)(sz >> (8 * i)));
    f.write((const char*)z.data(), (std::streamsize)z.size()); return (bool)f;
}
}
