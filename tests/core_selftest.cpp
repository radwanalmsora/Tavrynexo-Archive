// Round-trip self-test for every format of the Tavrynexo engine. Exit code 0 = all good.
#include "../src/zipcore.hpp"
#include <filesystem>
#include <iostream>
#include <random>
using namespace tvx;
namespace fs = std::filesystem;

static std::vector<uint8_t> mk(size_t n, unsigned seed) {
    std::mt19937 r(seed); std::vector<uint8_t> v; const char* w[] = {"hello ", "tavrynexo ", "archive ", "\xe8\x01\x00\x00\x00", "0123456789"};
    while (v.size() < n) { if (r() % 4 == 0) v.push_back((uint8_t)r()); else for (const char* s = w[r() % 5]; *s; ++s) v.push_back((uint8_t)*s); }
    v.resize(n); return v;
}
int main() {
    auto a = mk(300000, 1), b = mk(1200, 2), c = mk(70000, 3);
    std::string uni = std::string("dir/") + (const char*)u8"\u0645\u0631\u062d\u0628\u0627_\u4e2d\u6587_\u65e5\u672c\u8a9e.txt";
    std::string longName = "deep/"; for (int i = 0; i < 12; ++i) longName += "very_long_directory_name_" + std::to_string(i) + "/"; longName += "file.txt";
    uint16_t t, d; toDos(1700000000, t, d);
    struct Case { Format f; const char* ext; std::string pw; int crypto; };
    const Case cases[] = {{Format::Zip, "zip", "", 0}, {Format::Zip, "zc.zip", "pw", 0}, {Format::Zip, "aes.zip", "s3cret-P\xc3\xa4ssw\xc3\xb6rd", 1},
                          {Format::SevenZip, "7z", "", 0}, {Format::Tar, "tar", "", 0}, {Format::TarGz, "tar.gz", "", 0}};
    int failures = 0; fs::path dir = fs::temp_directory_path() / "tvx_selftest"; fs::create_directories(dir);
    for (const auto& cs : cases) {
        fs::path p = dir / (std::string("t.") + cs.ext);
        Writer w; if (!w.begin(p, cs.f)) { std::cout << "FAIL begin " << cs.ext << "\n"; ++failures; continue; }
        w.setCrypto(cs.crypto);
        w.addDir("dir/", t, d); w.addData("dir/a.bin", a.data(), a.size(), 4, cs.pw, t, d, 0x20); w.addData("b.txt", b.data(), b.size(), 3, cs.pw, t, d, 0x20);
        w.addData(uni, c.data(), c.size(), 3, cs.pw, t, d, 0x20); w.addData("empty.txt", nullptr, 0, 3, cs.pw, t, d, 0x20); w.addData(longName, b.data(), b.size(), 2, cs.pw, t, d, 0x20);
        if (!w.finish("")) { std::cout << "FAIL finish " << cs.ext << "\n"; ++failures; continue; }
        Archive ar; if (ar.open(p) != Status::Ok || ar.entries.size() != 6) { std::cout << "FAIL open " << cs.ext << "\n"; ++failures; continue; }
        bool ok = true;
        for (auto& e : ar.entries) {
            std::vector<uint8_t> o; Status st = ar.read(e, cs.pw, o); const std::vector<uint8_t>* ref = nullptr;
            if (e.name == "dir/a.bin") ref = &a; else if (e.name == "b.txt" || e.name == longName) ref = &b; else if (e.name == uni) ref = &c;
            if (st != Status::Ok) ok = false; else if (e.isDir() || e.name == "empty.txt") ok &= o.empty(); else ok &= ref && o == *ref;
        }
        if (!cs.pw.empty()) { std::vector<uint8_t> o; ok &= ar.read(ar.entries[1], "", o) == Status::NeedPassword && ar.read(ar.entries[1], "wrong", o) == Status::WrongPassword; }
        std::cout << (ok ? "ok   " : "FAIL ") << cs.ext << "  (" << fs::file_size(p) << " bytes)\n"; if (!ok) ++failures;
    }
    // repair of a truncated ZIP
    { fs::path z = dir / "t.zip", br = dir / "broken.zip", fx = dir / "fixed.zip"; auto sz = fs::file_size(z);
      fs::copy_file(z, br, fs::copy_options::overwrite_existing); fs::resize_file(br, sz - 40);
      int n = repair(br, fx); Archive ar; bool ok = n > 0 && ar.open(fx) == Status::Ok; std::cout << (ok ? "ok   " : "FAIL ") << "repair (" << n << " entries)\n"; if (!ok) ++failures; }
    fs::remove_all(dir); std::cout << (failures ? "SELFTEST FAILED\n" : "SELFTEST PASSED\n"); return failures ? 1 : 0;
}
