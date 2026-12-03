// Tavrynexo Archive - portable archive engine (ZIP / 7z / TAR / TAR.GZ), C++20, no third-party dependencies
#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace tvx {

enum class Status { Ok, NeedPassword, WrongPassword, Unsupported, Corrupt, IoError };
enum class Format { Zip, SevenZip, Tar, TarGz };

uint32_t crc32(uint32_t crc, const uint8_t* data, size_t n);

// Raw DEFLATE. level: 1 (fastest) .. 5 (best)
void deflateBuffer(const uint8_t* data, size_t n, int level, std::vector<uint8_t>& out);
bool inflateBuffer(const uint8_t* in, size_t n, std::vector<uint8_t>& out, size_t* consumed = nullptr);

struct Entry {
    std::string name;            // ZIP: UTF-8 if flags & 0x800 else OEM code page. Other formats: always UTF-8
    uint16_t flags = 0, method = 0;
    uint32_t crc = 0;
    uint64_t csize = 0, usize = 0, localOffset = 0;
    uint16_t dosTime = 0, dosDate = 0;
    uint32_t attr = 0;
    bool hasCrc = true;
    // ZIP WinZip-AES (method 99)
    uint8_t aes = 0; uint16_t aesVersion = 2, realMethod = 0;
    // 7z
    int folder = -1; uint64_t folderOffset = 0;

    bool isDir() const { return !name.empty() && (name.back() == '/' || name.back() == '\\'); }
    bool encrypted() const { return flags & 1; }
    bool utf8() const { return flags & 0x800; }
};

class Archive {
public:
    std::filesystem::path path;
    Format format = Format::Zip;
    std::vector<Entry> entries;
    std::string comment;
    uint64_t base = 0;           // offset of the archive inside the file (SFX stubs)
    uint64_t fileSize = 0;
    // format-private state (shared so copies of Archive stay cheap)
    std::shared_ptr<void> priv;
    std::shared_ptr<std::vector<uint8_t>> mem;               // decompressed .tar.gz payload
    mutable std::shared_ptr<std::vector<uint8_t>> cache;     // last decoded 7z solid block
    mutable int cacheFolder = -1;

    Status open(const std::filesystem::path& p);             // auto-detects the format
    Status read(const Entry& e, const std::string& password, std::vector<uint8_t>& out) const;
    Status readRaw(const Entry& e, std::vector<uint8_t>& raw) const;   // ZIP only
    Status test(const Entry& e, const std::string& password) const;
    bool hasEncrypted() const;
    uint64_t totalUnpacked() const;
    uint64_t totalPacked() const;
    static const wchar_t* formatName(Format f);
private:
    Status openZip(const std::filesystem::path& p);
};

struct PendingEntry { std::string name; std::vector<uint8_t> data; bool dir = false; uint16_t dosTime = 0, dosDate = 0; uint32_t attr = 0; };

class Writer {
public:
    struct Impl;
    ~Writer();
    bool begin(const std::filesystem::path& p, Format fmt = Format::Zip);
    void setCrypto(int mode) ;      // ZIP only: 0 = ZipCrypto, 1 = AES-256 (WinZip AE-2)
    // level 0 = store, 1..5 = compress. password applies to ZIP only.
    Status addData(const std::string& utf8Name, const uint8_t* data, size_t n, int level,
                   const std::string& password, uint16_t dosTime, uint16_t dosDate, uint32_t attr);
    Status addDir(const std::string& utf8Name, uint16_t dosTime, uint16_t dosDate);
    Status addRaw(const Entry& e, const std::vector<uint8_t>& raw);    // ZIP only (copies compressed bytes)
    bool finish(const std::string& comment);
    void abort();
private:
    Impl* d = nullptr;
};

// Scans a damaged ZIP for local headers and rebuilds a fresh one. Returns recovered entry count (-1 on I/O error).
int repair(const std::filesystem::path& src, const std::filesystem::path& dst);

void toDos(int64_t unixTime, uint16_t& dosTime, uint16_t& dosDate);
int64_t dosToUnix(uint16_t dosTime, uint16_t dosDate);

// per-format back ends (tar.cpp / sevenzip.cpp)
Status openTar(Archive& a, bool gz);
Status readTar(const Archive& a, const Entry& e, std::vector<uint8_t>& out);
bool writeTarFile(const std::filesystem::path& p, const std::vector<PendingEntry>& items, bool gz, int level);
Status open7z(Archive& a);
Status read7z(const Archive& a, const Entry& e, std::vector<uint8_t>& out);
bool write7zFile(const std::filesystem::path& p, const std::vector<PendingEntry>& items, int level);
}
