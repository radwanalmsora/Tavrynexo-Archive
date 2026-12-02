// Tavrynexo Archive - portable ZIP engine (C++20, no third-party dependencies)
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace tvx {

enum class Status { Ok, NeedPassword, WrongPassword, Unsupported, Corrupt, IoError };

uint32_t crc32(uint32_t crc, const uint8_t* data, size_t n);

// Raw DEFLATE. level: 1 (fastest) .. 5 (best)
void deflateBuffer(const uint8_t* data, size_t n, int level, std::vector<uint8_t>& out);
bool inflateBuffer(const uint8_t* in, size_t n, std::vector<uint8_t>& out, size_t* consumed = nullptr);

struct Entry {
    std::string name;            // as stored (UTF-8 if flags & 0x800, otherwise OEM code page)
    uint16_t flags = 0, method = 0;
    uint32_t crc = 0, csize = 0, usize = 0;
    uint16_t dosTime = 0, dosDate = 0;
    uint32_t attr = 0, localOffset = 0;
    bool isDir() const { return !name.empty() && (name.back() == '/' || name.back() == '\\'); }
    bool encrypted() const { return flags & 1; }
    bool utf8() const { return flags & 0x800; }
};

class Archive {
public:
    std::filesystem::path path;
    std::vector<Entry> entries;
    std::string comment;
    uint64_t base = 0;           // offset of the archive inside the file (SFX stubs)
    uint64_t fileSize = 0;

    Status open(const std::filesystem::path& p);
    Status read(const Entry& e, const std::string& password, std::vector<uint8_t>& out) const;
    Status readRaw(const Entry& e, std::vector<uint8_t>& raw) const;   // compressed (and encrypted) bytes
    Status test(const Entry& e, const std::string& password) const;
    bool hasEncrypted() const;
    uint64_t totalUnpacked() const;
    uint64_t totalPacked() const;
};

class Writer {
public:
    ~Writer();
    bool begin(const std::filesystem::path& p);
    // level 0 = store, 1..5 = deflate. password empty = no encryption.
    Status addData(const std::string& utf8Name, const uint8_t* data, size_t n, int level,
                   const std::string& password, uint16_t dosTime, uint16_t dosDate, uint32_t attr);
    Status addDir(const std::string& utf8Name, uint16_t dosTime, uint16_t dosDate);
    Status addRaw(const Entry& e, const std::vector<uint8_t>& raw);
    bool finish(const std::string& comment);
    void abort();
    struct Impl;
private:
    Impl* d = nullptr;
};

// Scans a damaged archive for local headers and rebuilds a fresh one. Returns recovered entry count (-1 on I/O error).
int repair(const std::filesystem::path& src, const std::filesystem::path& dst);

void toDos(int64_t unixTime, uint16_t& dosTime, uint16_t& dosDate);
}
