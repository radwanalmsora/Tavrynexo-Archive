// Tavrynexo Archive 1.0 - native Win32 / C++20 archive manager (offline, no third-party libraries)
#include "dialogs.hpp"
#include <appmodel.h>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <set>

using tvx::Status;

// =============================================================== model
struct ArchiveFile { tvx::Archive a; std::vector<std::wstring> names; std::wstring pathW; };

struct Item {
    std::wstring name, type, full; bool dir = false, up = false, hasTime = false, hasCrc = true;
    uint64_t size = 0, packed = 0; uint32_t crc = 0; FILETIME ft{}; int icon = 0, entry = -1;
};
enum Col { C_NAME, C_SIZE, C_PACKED, C_TYPE, C_MOD, C_CRC };

static struct {
    HWND wnd = nullptr, tb = nullptr, list = nullptr, status = nullptr, addr = nullptr, upBtn = nullptr;
    HIMAGELIST il = nullptr; HICON hApp = nullptr, hArcSm = nullptr; HFONT font = nullptr; int dpi = 96;
    ArchiveFile arc; bool inArc = false; std::wstring arcDir; fs::path fsDir;
    std::vector<Item> items; std::vector<int> cols; int sortCol = 0; bool asc = true;
    std::string pw; std::map<std::wstring, int> iconCache; std::map<std::wstring, std::wstring> typeCache;
    std::vector<fs::path> pendingAdd; int folderIcon = 0;
} G;

static const wchar_t* kClass = L"TavrynexoArchiveWnd";
#define WM_RUN_PENDING (WM_APP + 1)

// =============================================================== helpers
static std::wstring entryW(const tvx::Entry& e) {
    std::wstring w = toW(e.name, e.utf8() ? CP_UTF8 : CP_OEMCP);
    for (auto& c : w) if (c == L'\\') c = L'/';
    return w;
}
static bool loadArc(const fs::path& p, ArchiveFile& out, Status* stOut = nullptr) {
    ArchiveFile a; Status st = a.a.open(p);
    if (stOut) *stOut = st;
    if (st != Status::Ok) return false;
    for (auto& e : a.a.entries) a.names.push_back(entryW(e));
    a.pathW = p.wstring(); out = std::move(a); return true;
}
static void msg(HWND w, const std::wstring& t, UINT icon = MB_ICONINFORMATION) { MessageBoxW(w, t.c_str(), L"Tavrynexo Archive", MB_OK | icon); }
static void msgStatus(HWND w, Status s) {
    switch (s) {
    case Status::WrongPassword: msg(w, T(Str::MsgWrongPw), MB_ICONWARNING); break;
    case Status::Unsupported:   msg(w, T(Str::MsgUnsup), MB_ICONWARNING); break;
    case Status::Corrupt:       msg(w, T(Str::MsgCorrupt), MB_ICONERROR); break;
    default:                    msg(w, T(Str::MsgIo), MB_ICONERROR); break;
    }
}
static bool isArchiveExt(const std::wstring& n) {
    std::wstring l = lower(n);
    for (const wchar_t* e : {L".zip", L".7z", L".tar", L".tar.gz", L".tgz"}) { size_t k = wcslen(e); if (l.size() > k && l.compare(l.size() - k, k, e) == 0) return true; }
    return false;
}
static tvx::Format fmtOfName(const std::wstring& n) { switch (formatFromName(n)) { case 1: return tvx::Format::SevenZip; case 2: return tvx::Format::Tar; case 3: return tvx::Format::TarGz; default: return tvx::Format::Zip; } }
static std::wstring typeOf(tvx::Format f) { return TF(Str::TypeArc, std::wstring(tvx::Archive::formatName(f))); }
static std::wstring archiveStem(const fs::path& p) {
    std::wstring s = p.stem().wstring(); std::wstring l = lower(s);
    if (l.size() > 4 && l.compare(l.size() - 4, 4, L".tar") == 0) s.resize(s.size() - 4);
    return s;
}
static int dpiScale(int v) { return MulDiv(v, G.dpi, 96); }
static void dosToFt(uint16_t d, uint16_t t, FILETIME& ft) { DosDateTimeToFileTime(d, t, &ft); }

static void getDos(const fs::path& p, uint16_t& t, uint16_t& d, uint32_t& attr) {
    WIN32_FILE_ATTRIBUTE_DATA fa{}; t = 0; d = 0x21; attr = 0x20;
    if (GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fa)) {
        FILETIME l; FileTimeToLocalFileTime(&fa.ftLastWriteTime, &l); FileTimeToDosDateTime(&l, &d, &t); attr = fa.dwFileAttributes;
    }
}
static fs::path safeRel(const std::wstring& rel, bool& bad) {
    fs::path out; size_t i = 0; bad = false;
    while (i <= rel.size()) {
        size_t j = rel.find(L'/', i); if (j == std::wstring::npos) j = rel.size();
        std::wstring part = rel.substr(i, j - i); i = j + 1;
        if (part.empty() || part == L".") continue;
        if (part == L"..") { bad = true; return {}; }
        for (auto& c : part) if (c < 32 || wcschr(L"<>:\"|?*\\", c)) c = L'_';
        while (!part.empty() && (part.back() == L'.' || part.back() == L' ')) part.pop_back();
        if (part.empty()) continue;
        out /= part;
    }
    return out;
}
static fs::path uniquePath(const fs::path& p) {
    for (int i = 1; i < 10000; ++i) {
        fs::path q = p.parent_path() / (p.stem().wstring() + L" (" + std::to_wstring(i) + L")" + p.extension().wstring());
        std::error_code ec; if (!fs::exists(q, ec)) return q;
    }
    return p;
}
static bool writeFileData(const fs::path& out, const std::vector<uint8_t>& data, uint16_t dd, uint16_t dt) {
    HANDLE h = CreateFileW(out.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    size_t off = 0; bool ok = true;
    while (off < data.size()) {
        DWORD chunk = (DWORD)std::min<size_t>(data.size() - off, 1u << 24), wr = 0;
        if (!WriteFile(h, data.data() + off, chunk, &wr, nullptr) || wr == 0) { ok = false; break; }
        off += wr;
    }
    FILETIME l, u; if (dosToFt(dd, dt, l), LocalFileTimeToFileTime(&l, &u)) SetFileTime(h, &u, &u, &u);
    CloseHandle(h); return ok;
}

// =============================================================== icons
static int getIcon(const std::wstring& name, bool dir, bool real, const std::wstring& full, std::wstring& type) {
    std::wstring ext = dir ? L"<dir>" : lower(fs::path(name).extension().wstring());
    bool ownArc = real && !dir && isArchiveExt(name);      // archives in the file browser use the Tavrynexo archive icon
    std::wstring key = ownArc ? L"<tvx>" + ext : ((real && !dir && (ext.empty() || ext == L".exe" || ext == L".ico" || ext == L".lnk")) ? lower(full) : ext);
    if (auto it = G.iconCache.find(key); it != G.iconCache.end()) { type = G.typeCache[key]; return it->second; }
    int idx = 0;
    if (ownArc) { idx = ImageList_AddIcon(G.il, G.hArcSm); type = typeOf(fmtOfName(name)); }
    else {
        SHFILEINFOW sfi{}; DWORD fl = SHGFI_ICON | SHGFI_SMALLICON | SHGFI_TYPENAME; if (!real) fl |= SHGFI_USEFILEATTRIBUTES;
        const wchar_t* path = real ? full.c_str() : (dir ? L"folder" : name.c_str());
        SHGetFileInfoW(path, dir ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL, &sfi, sizeof sfi, fl);
        if (sfi.hIcon) { idx = ImageList_AddIcon(G.il, sfi.hIcon); DestroyIcon(sfi.hIcon); }
        type = dir ? T(Str::TypeFolder) : sfi.szTypeName;
    }
    G.iconCache[key] = idx; G.typeCache[key] = type; return idx;
}

// =============================================================== listing
static void setupColumns() {
    while (ListView_DeleteColumn(G.list, 0)) {}
    G.cols = G.inArc ? std::vector<int>{C_NAME, C_SIZE, C_PACKED, C_TYPE, C_MOD, C_CRC} : std::vector<int>{C_NAME, C_SIZE, C_TYPE, C_MOD};
    static const Str names[] = {Str::ColName, Str::ColSize, Str::ColPacked, Str::ColType, Str::ColModified, Str::ColCRC};
    static const int widths[] = {230, 100, 100, 130, 140, 90};
    for (size_t i = 0; i < G.cols.size(); ++i) {
        int c = G.cols[i]; std::wstring t = T(names[c]);
        LVCOLUMNW col{}; col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT; col.pszText = t.data(); col.cx = dpiScale(widths[c]);
        col.fmt = (c == C_SIZE || c == C_PACKED) ? LVCFMT_RIGHT : LVCFMT_LEFT; ListView_InsertColumn(G.list, (int)i, &col);
    }
    G.sortCol = 0; G.asc = true;
}
static void sortItems() {
    int col = G.cols[std::min<size_t>(G.sortCol, G.cols.size() - 1)];
    std::stable_sort(G.items.begin(), G.items.end(), [&](const Item& a, const Item& b) {
        if (a.up != b.up) return a.up;
        if (a.dir != b.dir) return a.dir;
        int c = 0;
        switch (col) {
        case C_SIZE: c = a.size < b.size ? -1 : a.size > b.size; break;
        case C_PACKED: c = a.packed < b.packed ? -1 : a.packed > b.packed; break;
        case C_TYPE: c = _wcsicmp(a.type.c_str(), b.type.c_str()); break;
        case C_MOD: c = CompareFileTime(&a.ft, &b.ft); break;
        case C_CRC: c = a.crc < b.crc ? -1 : a.crc > b.crc; break;
        }
        if (c == 0) c = _wcsicmp(a.name.c_str(), b.name.c_str());
        return G.asc ? c < 0 : c > 0;
    });
}
static void updateChrome() {
    // title (like a file manager: the archive file name, or the folder name)
    std::wstring title = L"Tavrynexo Archive", addr;
    if (G.inArc) {
        title = fs::path(G.arc.pathW).filename().wstring();
        std::wstring inner = G.arcDir; std::replace(inner.begin(), inner.end(), L'/', L'\\');
        if (!inner.empty() && inner.back() == L'\\') inner.pop_back();
        addr = TF(Str::AddrArcFmt, G.arc.pathW + (inner.empty() ? L"" : L"\\" + inner), fmtNum(G.arc.a.totalUnpacked()), typeOf(G.arc.a.format));
    } else {
        addr = G.fsDir.empty() ? T(Str::ThisPC) : G.fsDir.wstring();
        title = G.fsDir.empty() ? T(Str::ThisPC) : (G.fsDir.filename().empty() ? G.fsDir.wstring() : G.fsDir.filename().wstring());
    }
    SetWindowTextW(G.wnd, title.c_str()); SetWindowTextW(G.addr, addr.c_str());
    // status bar: [state icon][lock icon][text]
    unsigned long long total = 0; int dirs = 0, files = 0;
    for (auto& it : G.items) { if (it.up) continue; total += it.size; (it.dir ? dirs : files)++; }
    std::wstring text = G.inArc ? TF(Str::StatArc, dirs, files, fmtNum(total)) : (dirs ? TF(Str::StatFsDir, fmtNum(total), files, dirs) : TF(Str::StatFs, fmtNum(total), files));
    SendMessageW(G.status, SB_SETTEXTW, 2, (LPARAM)text.c_str());
    SendMessageW(G.status, SB_SETICON, 0, (LPARAM)(G.inArc ? G.hArcSm : G.hApp));
    HICON lock = nullptr;
    if (G.inArc && G.arc.a.hasEncrypted()) { SHSTOCKICONINFO si{sizeof si}; if (SUCCEEDED(SHGetStockIconInfo(SIID_LOCK, SHGSI_ICON | SHGSI_SMALLICON, &si))) lock = si.hIcon; }
    SendMessageW(G.status, SB_SETICON, 1, (LPARAM)lock);
}
static void populate() {
    G.items.clear();
    Item up; up.up = up.dir = true; up.name = L".."; std::wstring ty; up.icon = getIcon(L"x", true, false, L"", ty); up.type = T(Str::TypeFolder);
    G.items.push_back(up);
    if (G.inArc) {
        std::map<std::wstring, Item> folders; std::vector<Item> files;
        for (size_t i = 0; i < G.arc.names.size(); ++i) {
            const std::wstring& n = G.arc.names[i];
            if (n.compare(0, G.arcDir.size(), G.arcDir) != 0) continue;
            std::wstring rest = n.substr(G.arcDir.size()); if (rest.empty()) continue;
            const auto& e = G.arc.a.entries[i]; size_t sl = rest.find(L'/');
            if (sl == std::wstring::npos) {
                Item it; it.name = rest; it.size = e.usize; it.packed = e.csize; it.crc = e.crc; it.hasCrc = e.hasCrc; it.entry = (int)i; dosToFt(e.dosDate, e.dosTime, it.ft); it.hasTime = true;
                it.icon = getIcon(rest, false, false, L"", it.type); files.push_back(std::move(it));
            } else {
                std::wstring fn = rest.substr(0, sl); Item& f = folders[fn];
                if (!f.dir) { f.dir = true; f.name = fn; f.icon = getIcon(fn, true, false, L"", f.type); f.type = T(Str::TypeFolder); }
                if (sl + 1 == rest.size()) { f.entry = (int)i; dosToFt(e.dosDate, e.dosTime, f.ft); f.hasTime = true; }
                else { f.size += e.usize; f.packed += e.csize; if (!f.hasTime) { dosToFt(e.dosDate, e.dosTime, f.ft); f.hasTime = true; } }
            }
        }
        for (auto& [k, v] : folders) G.items.push_back(v);
        for (auto& f : files) G.items.push_back(std::move(f));
    } else if (G.fsDir.empty()) {
        DWORD mask = GetLogicalDrives();
        for (int i = 0; i < 26; ++i) if (mask & (1u << i)) {
            Item it; it.name = std::wstring(1, (wchar_t)(L'A' + i)) + L":\\"; it.full = it.name; it.dir = true;
            SHFILEINFOW sfi{}; SHGetFileInfoW(it.full.c_str(), 0, &sfi, sizeof sfi, SHGFI_ICON | SHGFI_SMALLICON | SHGFI_TYPENAME);
            if (sfi.hIcon) { it.icon = ImageList_AddIcon(G.il, sfi.hIcon); DestroyIcon(sfi.hIcon); } it.type = sfi.szTypeName; G.items.push_back(std::move(it));
        }
    } else {
        WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileExW((G.fsDir / L"*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
                Item it; it.name = fd.cFileName; it.dir = fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY; it.full = (G.fsDir / it.name).wstring();
                it.size = it.dir ? 0 : (((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow);
                FileTimeToLocalFileTime(&fd.ftLastWriteTime, &it.ft); it.hasTime = true;
                it.icon = getIcon(it.name, it.dir, true, it.full, it.type); G.items.push_back(std::move(it));
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    sortItems();
    ListView_SetItemCountEx(G.list, (int)G.items.size(), LVSICF_NOSCROLL);
    ListView_SetItemState(G.list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_SetItemState(G.list, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    InvalidateRect(G.list, nullptr, TRUE); updateChrome();
}
static std::vector<int> selectedRows() {
    std::vector<int> r; int i = -1;
    while ((i = ListView_GetNextItem(G.list, i, LVNI_SELECTED)) >= 0) if (i < (int)G.items.size() && !G.items[i].up) r.push_back(i);
    return r;
}

// =============================================================== archive navigation
static void openArchive(const fs::path& p) {
    ArchiveFile a; Status st;
    if (!loadArc(p, a, &st)) { msgStatus(G.wnd, st); return; }
    G.arc = std::move(a); G.inArc = true; G.arcDir.clear(); G.pw.clear(); G.fsDir = p.parent_path();
    setupColumns(); populate();
}
static void closeArchive() { G.inArc = false; setupColumns(); populate(); }
static void goUp() {
    if (G.inArc) {
        if (G.arcDir.empty()) { closeArchive(); return; }
        G.arcDir.pop_back(); size_t p = G.arcDir.rfind(L'/'); G.arcDir = (p == std::wstring::npos) ? L"" : G.arcDir.substr(0, p + 1);
    } else {
        if (G.fsDir.empty()) return;
        fs::path par = G.fsDir.parent_path(); G.fsDir = (par == G.fsDir || par.empty()) ? fs::path() : par;
        if (G.fsDir.wstring().size() == 2 && G.fsDir.wstring()[1] == L':') G.fsDir += L"\\";
    }
    populate();
}
static void navigateTo(const std::wstring& text) {
    std::error_code ec; fs::path p(text);
    if (fs::is_directory(p, ec)) { G.inArc = false; G.fsDir = p; setupColumns(); populate(); }
    else if (fs::is_regular_file(p, ec) && isArchiveExt(text)) openArchive(p);
}

// =============================================================== password / read / extract
static bool askPassword(HWND parent, const std::wstring& file) {
    PwParams p{file}; if (runDialog(IDD_PASSWORD, parent, pwProc, (LPARAM)&p) != IDOK) return false;
    G.pw = toU8(p.pw); return true;
}
static Status readWithPw(HWND parent, const ArchiveFile& A, int i, std::vector<uint8_t>& out) {
    for (;;) {
        Status st = A.a.read(A.a.entries[i], G.pw, out);
        if (st == Status::NeedPassword || st == Status::WrongPassword) {
            if (st == Status::WrongPassword && !G.pw.empty()) msg(parent, T(Str::MsgWrongPw), MB_ICONWARNING);
            if (!askPassword(parent, A.pathW)) return st;
            continue;
        }
        return st;
    }
}
struct ExtractStats { int ok = 0, failed = 0; bool canceled = false; };
static ExtractStats extractEntries(const ArchiveFile& A, const std::vector<int>& idx, const std::wstring& strip, const fs::path& dest, int ow, Progress& pr) {
    ExtractStats st; uint64_t total = 1, done = 0; for (int i : idx) total += A.a.entries[i].usize;
    for (int i : idx) {
        const auto& e = A.a.entries[i]; const std::wstring& name = A.names[i];
        std::wstring rel = (!strip.empty() && name.compare(0, strip.size(), strip) == 0) ? name.substr(strip.size()) : name;
        bool bad; fs::path rp = safeRel(rel, bad);
        if (bad) { ++st.failed; continue; }
        if (rp.empty()) continue;
        fs::path out = dest / rp; std::error_code ec;
        if (!pr.step(rp.wstring(), (int)(done * 100 / total))) { st.canceled = true; break; }
        if (e.isDir()) { fs::create_directories(out, ec); ++st.ok; continue; }
        fs::create_directories(out.parent_path(), ec);
        if (fs::exists(out, ec)) {
            if (ow == 2) { done += e.usize; continue; }
            if (ow == 3) out = uniquePath(out);
            else if (ow == 0) {
                int r = MessageBoxW(pr.dlg, TF(Str::MsgOver, out.wstring()).c_str(), L"Tavrynexo Archive", MB_YESNOCANCEL | MB_ICONQUESTION);
                if (r == IDCANCEL) { st.canceled = true; break; }
                if (r == IDNO) { done += e.usize; continue; }
            }
        }
        std::vector<uint8_t> data; Status s = readWithPw(pr.dlg, A, i, data);
        if (s == Status::NeedPassword || s == Status::WrongPassword) { st.canceled = true; break; }
        if (s != Status::Ok || !writeFileData(out, data, e.dosDate, e.dosTime)) { ++st.failed; continue; }
        done += e.usize; ++st.ok;
    }
    pr.step(L"", 100); return st;
}
static std::vector<int> allEntries(const ArchiveFile& A) { std::vector<int> v; for (size_t i = 0; i < A.a.entries.size(); ++i) v.push_back((int)i); return v; }
static std::vector<int> entriesForRows(const ArchiveFile& A, const std::vector<int>& rows) {
    std::set<int> s;
    for (int r : rows) {
        const Item& it = G.items[r];
        if (it.dir) { std::wstring pre = G.arcDir + it.name + L"/"; for (size_t i = 0; i < A.names.size(); ++i) if (A.names[i].compare(0, pre.size(), pre) == 0) s.insert((int)i); }
        else if (it.entry >= 0) s.insert(it.entry);
    }
    return {s.begin(), s.end()};
}
static void runExtract(HWND parent, const ArchiveFile& A, const std::vector<int>& idx, const std::wstring& strip, bool sfxMode = false) {
    ExtractParams p; p.dest = (fs::path(A.pathW).parent_path() / archiveStem(A.pathW)).wstring();
    if (runDialog(IDD_EXTRACT, parent, extractProc, (LPARAM)&p) != IDOK) return;
    Progress pr; pr.start(parent, Str::PrgExtract);
    auto st = extractEntries(A, idx, strip, p.dest, p.ow, pr); pr.end();
    if (st.failed) msg(parent, TF(Str::MsgExtOk, st.ok, st.failed), MB_ICONWARNING);
    if (!st.canceled && (p.openExp || sfxMode)) ShellExecuteW(nullptr, L"open", p.dest.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

// =============================================================== build / rewrite archives
struct AddSrc { fs::path path; std::wstring arcName; bool dir; };
static void collectSources(const fs::path& p, const std::wstring& prefix, std::vector<AddSrc>& out) {
    std::error_code ec;
    if (fs::is_directory(p, ec)) {
        std::wstring base = prefix + p.filename().wstring(); out.push_back({p, base + L"/", true});
        for (fs::recursive_directory_iterator it(p, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
            if (ec) break;
            std::wstring rel = fs::relative(it->path(), p, ec).generic_wstring();
            bool d = it->is_directory(ec); out.push_back({it->path(), base + L"/" + rel + (d ? L"/" : L""), d});
        }
    } else out.push_back({p, prefix + p.filename().wstring(), false});
}
static bool rewriteArchive(HWND parent, const fs::path& dest, const ArchiveFile* src, const std::function<bool(int)>& keep,
                           const std::vector<AddSrc>& adds, int level, const std::string& pw, const std::string& comment, Str title, bool& canceled,
                           tvx::Format fmt = tvx::Format::Zip, int crypto = 1) {
    fs::path tmp = dest; tmp += L".tvxtmp";
    tvx::Writer w; if (!w.begin(tmp, fmt)) return false;
    w.setCrypto(crypto);
    Progress pr; pr.start(parent, title); canceled = false; bool ok = true;
    std::set<std::wstring> newNames; for (auto& a : adds) newNames.insert(lower(a.arcName));
    size_t total = adds.size() + (src ? src->a.entries.size() : 0) + 1, done = 0;
    if (src) for (size_t i = 0; i < src->a.entries.size() && ok; ++i, ++done) {
        if (!keep((int)i) || newNames.count(lower(src->names[i]))) continue;
        if (!pr.step(src->names[i], (int)(done * 100 / total))) { canceled = true; ok = false; break; }
        const auto& se = src->a.entries[i];
        if (src->a.format == tvx::Format::Zip && fmt == tvx::Format::Zip) {            // fast path: copy compressed bytes untouched
            std::vector<uint8_t> raw; if (src->a.readRaw(se, raw) != Status::Ok || w.addRaw(se, raw) != Status::Ok) ok = false;
        } else if (se.isDir()) { if (w.addDir(toU8(src->names[i]), se.dosTime, se.dosDate) != Status::Ok) ok = false; }
        else {                                                                          // cross-format / non-ZIP: decode and re-encode
            std::vector<uint8_t> data; Status rs = readWithPw(pr.dlg, *src, (int)i, data);
            if (rs == Status::NeedPassword || rs == Status::WrongPassword) { canceled = true; ok = false; break; }
            if (rs != Status::Ok || w.addData(toU8(src->names[i]), data.data(), data.size(), level, "", se.dosTime, se.dosDate, se.attr) != Status::Ok) ok = false;
        }
    }
    for (auto& a : adds) {
        if (!ok) break; ++done;
        if (!pr.step(a.arcName, (int)(done * 100 / total))) { canceled = true; ok = false; break; }
        uint16_t t, d; uint32_t attr; getDos(a.path, t, d, attr);
        std::string n = toU8(a.arcName);
        if (a.dir) { if (w.addDir(n, t, d) != Status::Ok) ok = false; continue; }
        HANDLE h = CreateFileW(a.path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;                       // unreadable (locked) file: skip
        LARGE_INTEGER sz; GetFileSizeEx(h, &sz); std::vector<uint8_t> data((size_t)sz.QuadPart); size_t off = 0;
        while (off < data.size()) { DWORD r = 0; if (!ReadFile(h, data.data() + off, (DWORD)std::min<size_t>(data.size() - off, 1u << 24), &r, nullptr) || !r) break; off += r; }
        CloseHandle(h); data.resize(off);
        if (w.addData(n, data.data(), data.size(), level, pw, t, d, attr) != Status::Ok) ok = false;
    }
    if (ok) ok = w.finish(comment);
    pr.end(); if (!ok) w.abort();
    if (ok && !MoveFileExW(tmp.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING)) ok = false;
    return ok;
}
static bool samePath(const fs::path& a, const fs::path& b) { std::error_code ec; return lower(a.lexically_normal().wstring()) == lower(b.lexically_normal().wstring()); }

static void doAdd(const std::vector<fs::path>& sources) {
    if (sources.empty()) { msg(G.wnd, T(Str::MsgSelect)); return; }
    AddParams p; const fs::path& first = sources[0];
    if (G.inArc) p.name = G.arc.pathW;
    else { std::wstring stem = sources.size() == 1 ? first.stem().wstring() : first.parent_path().filename().wstring(); if (stem.empty()) stem = L"archive"; p.name = (first.parent_path() / (stem + L".zip")).wstring(); }
    if (runDialog(IDD_ADD, G.wnd, addProc, (LPARAM)&p) != IDOK) return;
    tvx::Format fmt = (tvx::Format)p.format; fs::path target = p.name; std::error_code ec;
    ArchiveFile existing; bool useExisting = false; std::string comment = toU8(p.comment);
    if (G.inArc && samePath(target, G.arc.pathW)) { existing = G.arc; useExisting = true; }
    else if (fs::exists(target, ec) && loadArc(target, existing)) useExisting = true;
    if (useExisting && existing.a.format != fmt) { useExisting = false; existing = ArchiveFile(); }       // different format: replace, don't merge
    if (useExisting && comment.empty()) comment = existing.a.comment;
    std::vector<AddSrc> adds; std::wstring prefix = (G.inArc && useExisting && samePath(target, G.arc.pathW)) ? G.arcDir : L"";
    for (auto& s : sources) collectSources(s, prefix, adds);
    bool canceled; std::string pw = toU8(p.pw);
    bool ok = rewriteArchive(G.wnd, target, useExisting ? &existing : nullptr, [](int) { return true; }, adds, p.level, pw, comment, Str::PrgAdd, canceled, fmt, p.enc);
    if (!ok) { if (!canceled) msg(G.wnd, T(Str::MsgIo), MB_ICONERROR); return; }
    if (p.test) { ArchiveFile t; if (loadArc(target, t)) { int bad = 0; for (size_t i = 0; i < t.a.entries.size(); ++i) if (t.a.test(t.a.entries[i], pw) != Status::Ok) ++bad; if (bad) msg(G.wnd, TF(Str::MsgTestBad, bad, L"-"), MB_ICONERROR); } }
    if (p.del) for (auto& s : sources) fs::remove_all(s, ec);
    if (G.inArc && samePath(target, G.arc.pathW)) { ArchiveFile a; if (loadArc(target, a)) { G.arc = std::move(a); populate(); } }
    else if (!G.inArc) populate();
}

// =============================================================== commands
static std::vector<fs::path> pickFiles(HWND parent, bool archivesOnly, bool multi) {
    std::vector<wchar_t> buf(65536); OPENFILENAMEW o{sizeof o}; o.hwndOwner = parent; o.lpstrFile = buf.data(); o.nMaxFile = (DWORD)buf.size();
    o.lpstrFilter = archivesOnly ? L"ZIP / 7z / TAR / SFX\0*.zip;*.7z;*.tar;*.gz;*.tgz;*.exe\0*.*\0*.*\0\0" : L"*.*\0*.*\0\0";
    o.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | (multi ? OFN_ALLOWMULTISELECT : 0);
    std::vector<fs::path> r; if (!GetOpenFileNameW(&o)) return r;
    std::wstring first = buf.data(); const wchar_t* p = buf.data() + first.size() + 1;
    if (*p == 0) r.push_back(first);
    else { for (; *p; p += wcslen(p) + 1) r.push_back(fs::path(first) / p); }
    return r;
}
static std::vector<fs::path> selectedFsPaths() { std::vector<fs::path> v; for (int r : selectedRows()) v.push_back(G.items[r].full); return v; }

// resolves the archive a command applies to: the open archive, or the archive selected in the file browser
static bool targetArchive(ArchiveFile& out) {
    if (G.inArc) { out = G.arc; return true; }
    for (int r : selectedRows()) if (!G.items[r].dir && isArchiveExt(G.items[r].name)) { Status st; if (loadArc(G.items[r].full, out, &st)) return true; msgStatus(G.wnd, st); return false; }
    msg(G.wnd, T(Str::MsgNoArc)); return false;
}
static void cmdExtract() {
    ArchiveFile A; if (!targetArchive(A)) return;
    auto rows = selectedRows();
    if (G.inArc && !rows.empty()) { auto idx = entriesForRows(A, rows); if (!idx.empty()) { runExtract(G.wnd, A, idx, G.arcDir); return; } }
    runExtract(G.wnd, A, allEntries(A), L"");
}
static void cmdTest() {
    ArchiveFile A; if (!targetArchive(A)) return;
    Progress pr; pr.start(G.wnd, Str::PrgTest); int bad = 0; std::wstring first; size_t n = A.a.entries.size(); std::vector<uint8_t> sink;
    for (size_t i = 0; i < n; ++i) {
        if (!pr.step(A.names[i], (int)(i * 100 / std::max<size_t>(n, 1)))) break;
        Status s = readWithPw(pr.dlg, A, (int)i, sink);
        if (s == Status::NeedPassword) break;
        if (s != Status::Ok) { if (!bad) first = A.names[i]; ++bad; }
    }
    pr.end();
    if (bad) msg(G.wnd, TF(Str::MsgTestBad, bad, first), MB_ICONERROR); else msg(G.wnd, TF(Str::MsgTestOk, (int)n));
}
static void cmdView() {
    auto rows = selectedRows(); if (rows.empty()) { msg(G.wnd, T(Str::MsgSelect)); return; }
    const Item& it = G.items[rows[0]];
    if (!G.inArc) { ShellExecuteW(G.wnd, L"open", it.full.c_str(), nullptr, nullptr, SW_SHOWNORMAL); return; }
    if (it.dir || it.entry < 0) return;
    std::vector<uint8_t> data; if (readWithPw(G.wnd, G.arc, it.entry, data) != Status::Ok) return;
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
    fs::path dir = fs::path(tmp) / L"TavrynexoArchive" / std::to_wstring(GetTickCount64()); std::error_code ec; fs::create_directories(dir, ec);
    bool bad; fs::path out = dir / (safeRel(it.name, bad).empty() ? fs::path(L"file") : safeRel(it.name, bad));
    uint16_t d = G.arc.a.entries[it.entry].dosDate, t = G.arc.a.entries[it.entry].dosTime;
    if (writeFileData(out, data, d, t)) if ((INT_PTR)ShellExecuteW(G.wnd, L"open", out.c_str(), nullptr, nullptr, SW_SHOWNORMAL) <= 32) ShellExecuteW(G.wnd, L"openas", out.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
static void cmdDelete() {
    auto rows = selectedRows(); if (rows.empty()) { msg(G.wnd, T(Str::MsgSelect)); return; }
    if (!G.inArc) {
        if (MessageBoxW(G.wnd, T(Str::MsgDelFs).c_str(), L"Tavrynexo Archive", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
        std::wstring list; for (int r : rows) { list += G.items[r].full; list.push_back(L'\0'); } list.push_back(L'\0');
        SHFILEOPSTRUCTW op{}; op.hwnd = G.wnd; op.wFunc = FO_DELETE; op.pFrom = list.c_str(); op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION;
        SHFileOperationW(&op); populate(); return;
    }
    if (MessageBoxW(G.wnd, T(Str::MsgDelArc).c_str(), L"Tavrynexo Archive", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    auto idx = entriesForRows(G.arc, rows); std::set<int> drop(idx.begin(), idx.end()); bool canceled;
    ArchiveFile keepCopy = G.arc;
    if (rewriteArchive(G.wnd, G.arc.pathW, &keepCopy, [&](int i) { return !drop.count(i); }, {}, 3, "", G.arc.a.comment, Str::PrgAdd, canceled, G.arc.a.format, 1)) {
        ArchiveFile a; if (loadArc(G.arc.pathW, a)) { G.arc = std::move(a); populate(); }
    } else if (!canceled) msg(G.wnd, T(Str::MsgIo), MB_ICONERROR);
}
static void cmdFind() {
    std::wstring q; if (runDialog(IDD_FIND, G.wnd, findProc, (LPARAM)&q) != IDOK || q.empty()) return;
    std::wstring lq = lower(q); int n = 0;
    ListView_SetItemState(G.list, -1, 0, LVIS_SELECTED);
    for (size_t i = 0; i < G.items.size(); ++i) if (!G.items[i].up && lower(G.items[i].name).find(lq) != std::wstring::npos) { ListView_SetItemState(G.list, (int)i, LVIS_SELECTED, LVIS_SELECTED); if (!n) ListView_EnsureVisible(G.list, (int)i, FALSE); ++n; }
    msg(G.wnd, TF(Str::MsgFound, n));
    SetFocus(G.list);
}
static void cmdInfo() {
    ArchiveFile A; if (!targetArchive(A)) return;
    uint64_t tot = A.a.totalUnpacked(), pk = A.a.totalPacked(); int dirs = 0, files = 0;
    for (auto& e : A.a.entries) (e.isDir() ? dirs : files)++;
    InfoParams ip; ip.pct = tot ? (int)std::min<uint64_t>(100, pk * 100 / tot) : 0;
    ip.rows = {{T(Str::IType), typeOf(A.a.format)}, {L"", L""}, {T(Str::IFolders), fmtNum(dirs)}, {T(Str::IFiles), fmtNum(files)}, {T(Str::ISize), fmtNum(tot)},
               {T(Str::IPacked), fmtNum(pk)}, {T(Str::IRatio), std::to_wstring(ip.pct) + L"%"}, {L"", L""},
               {T(Str::IOffset), fmtNum(A.a.base) + L" B"}, {T(Str::IComment), T(A.a.comment.empty() ? Str::IAbsent : Str::IPresent)},
               {T(Str::IEnc), T(A.a.hasEncrypted() ? Str::IPresent : Str::IAbsent)}};
    runDialog(IDD_INFO, G.wnd, infoProc, (LPARAM)&ip);
}
static void cmdComment() {
    if (!G.inArc) { msg(G.wnd, T(Str::MsgNoArc)); return; }
    if (G.arc.a.format != tvx::Format::Zip) { msg(G.wnd, T(Str::MsgZipOnly), MB_ICONWARNING); return; }
    std::wstring c = toW(G.arc.a.comment); if (runDialog(IDD_COMMENT, G.wnd, commentProc, (LPARAM)&c) != IDOK) return;
    bool canceled; ArchiveFile copy = G.arc;
    if (rewriteArchive(G.wnd, G.arc.pathW, &copy, [](int) { return true; }, {}, 0, "", toU8(c), Str::PrgAdd, canceled)) { ArchiveFile a; if (loadArc(G.arc.pathW, a)) G.arc = std::move(a); }
}
static void cmdSfx() {
    ArchiveFile A; if (!targetArchive(A)) return;
    if (A.a.format != tvx::Format::Zip) { msg(G.wnd, T(Str::MsgZipOnly), MB_ICONWARNING); return; }
    wchar_t self[MAX_PATH]; GetModuleFileNameW(nullptr, self, MAX_PATH);
    fs::path out = fs::path(A.pathW).replace_extension(L".exe");
    std::ifstream exe(self, std::ios::binary), zip(A.pathW, std::ios::binary); std::ofstream o(out, std::ios::binary | std::ios::trunc);
    if (!exe || !zip || !o) { msg(G.wnd, T(Str::MsgIo), MB_ICONERROR); return; }
    o << exe.rdbuf(); o << zip.rdbuf(); o.close();
    msg(G.wnd, TF(Str::MsgSfxOk, out.wstring()));
}
static void cmdRepair() {
    fs::path src;
    if (G.inArc) src = G.arc.pathW;
    else { bool f = false; for (int r : selectedRows()) if (!G.items[r].dir) { src = G.items[r].full; f = true; break; } if (!f) { msg(G.wnd, T(Str::MsgNoArc)); return; } }
    if (fmtOfName(src.wstring()) != tvx::Format::Zip) { msg(G.wnd, T(Str::MsgZipOnly), MB_ICONWARNING); return; }
    fs::path dst = src.parent_path() / (L"fixed." + src.filename().wstring());
    Progress pr; pr.start(G.wnd, Str::PrgRepair); pr.step(src.filename().wstring(), 50); int n = tvx::repair(src, dst); pr.end();
    if (n > 0) { msg(G.wnd, TF(Str::MsgRepOk, n, dst.wstring())); if (!G.inArc) populate(); } else { std::error_code ec; fs::remove(dst, ec); msg(G.wnd, T(Str::MsgRepNone), MB_ICONWARNING); }
}
static void cmdVirus() {
    fs::path target;
    if (G.inArc) target = G.arc.pathW; else { auto r = selectedRows(); if (r.empty()) { msg(G.wnd, T(Str::MsgSelect)); return; } target = G.items[r[0]].full; }
    wchar_t pf[MAX_PATH]; ExpandEnvironmentStringsW(L"%ProgramFiles%\\Windows Defender\\MpCmdRun.exe", pf, MAX_PATH);
    if (!fs::exists(pf)) { msg(G.wnd, T(Str::MsgVirusNA), MB_ICONWARNING); return; }
    std::wstring cmd = L"\"" + std::wstring(pf) + L"\" -Scan -ScanType 3 -DisableRemediation -File \"" + target.wstring() + L"\"";
    STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) { msg(G.wnd, T(Str::MsgVirusNA), MB_ICONWARNING); return; }
    HCURSOR old = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    while (WaitForSingleObject(pi.hProcess, 50) == WAIT_TIMEOUT) pumpMessages();
    DWORD code = 0; GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); SetCursor(old);
    if (code == 0) msg(G.wnd, T(Str::MsgVirusOk)); else msg(G.wnd, TF(Str::MsgVirusBad, (int)code), MB_ICONWARNING);
}
static void cmdWizard() {
    int choice = 0; if (runDialog(IDD_WIZARD, G.wnd, wizardProc, (LPARAM)&choice) != IDOK) return;
    if (choice == 0) { auto f = pickFiles(G.wnd, true, false); if (f.empty()) return; ArchiveFile A; Status st; if (!loadArc(f[0], A, &st)) { msgStatus(G.wnd, st); return; } runExtract(G.wnd, A, allEntries(A), L""); }
    else if (choice == 1) { auto f = pickFiles(G.wnd, false, true); if (!f.empty()) { bool was = G.inArc; if (was) closeArchive(); doAdd(f); } }
    else { auto a = pickFiles(G.wnd, true, false); if (a.empty()) return; openArchive(a[0]); if (!G.inArc) return; auto f = pickFiles(G.wnd, false, true); if (!f.empty()) doAdd(f); }
}

// =============================================================== shell integration + settings
static std::wstring selfPath() { wchar_t s[MAX_PATH]; GetModuleFileNameW(nullptr, s, MAX_PATH); return s; }
static void regStr(const std::wstring& key, const wchar_t* name, const std::wstring& val) {
    RegSetKeyValueW(HKEY_CURRENT_USER, (L"Software\\Classes\\" + key).c_str(), name, REG_SZ, val.c_str(), (DWORD)((val.size() + 1) * sizeof(wchar_t)));
}
static void shellIntegration(bool on) {
    static const wchar_t* exts[] = {L".zip", L".7z", L".tar", L".gz", L".tgz"};
    if (!on) {
        for (const wchar_t* k : {L"Tavrynexo.Archive", L"*\\shell\\Tavrynexo.Add", L"Directory\\shell\\Tavrynexo.Add"}) RegDeleteTreeW(HKEY_CURRENT_USER, (L"Software\\Classes\\" + std::wstring(k)).c_str());
        for (const wchar_t* e : exts) {
            RegDeleteTreeW(HKEY_CURRENT_USER, (L"Software\\Classes\\SystemFileAssociations\\" + std::wstring(e) + L"\\shell\\Tavrynexo.Extract").c_str());
            RegDeleteKeyValueW(HKEY_CURRENT_USER, (L"Software\\Classes\\" + std::wstring(e) + L"\\OpenWithProgids").c_str(), L"Tavrynexo.Archive");
        }
        return;
    }
    std::wstring exe = L"\"" + selfPath() + L"\"";
    regStr(L"Tavrynexo.Archive", nullptr, L"Tavrynexo Archive");
    regStr(L"Tavrynexo.Archive\\DefaultIcon", nullptr, exe + L",-2");
    regStr(L"Tavrynexo.Archive\\shell\\open\\command", nullptr, exe + L" \"%1\"");
    for (const wchar_t* k : {L"*\\shell\\Tavrynexo.Add", L"Directory\\shell\\Tavrynexo.Add"}) {
        regStr(k, nullptr, T(Str::CtxAdd)); regStr(k, L"Icon", exe + L",0"); regStr(std::wstring(k) + L"\\command", nullptr, exe + L" /add \"%1\"");
    }
    for (const wchar_t* e : exts) {
        RegSetKeyValueW(HKEY_CURRENT_USER, (L"Software\\Classes\\" + std::wstring(e) + L"\\OpenWithProgids").c_str(), L"Tavrynexo.Archive", REG_NONE, nullptr, 0);
        std::wstring k = L"SystemFileAssociations\\" + std::wstring(e) + L"\\shell\\Tavrynexo.Extract";
        regStr(k, nullptr, T(Str::CtxExtract)); regStr(k, L"Icon", exe + L",0"); regStr(k + L"\\command", nullptr, exe + L" /x \"%1\"");
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
static void loadLang() {
    DWORD v = 0, sz = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Tavrynexo\\Archive", L"Language", RRF_RT_REG_DWORD, nullptr, &v, &sz) == ERROR_SUCCESS && v < 4) { g_lang = (Lang)v; return; }
    switch (PRIMARYLANGID(GetUserDefaultUILanguage())) { case LANG_ARABIC: g_lang = Lang::AR; break; case LANG_CHINESE: g_lang = Lang::ZH; break; case LANG_JAPANESE: g_lang = Lang::JA; break; default: g_lang = Lang::EN; }
}
static void setLang(int l) {
    DWORD v = (DWORD)l; RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Tavrynexo\\Archive", L"Language", REG_DWORD, &v, sizeof v);
    std::wstring arg = G.inArc ? G.arc.pathW : G.fsDir.wstring();
    if (!arg.empty() && arg.back() == L'\\') arg += L'\\';   // keep the closing quote intact for CommandLineToArgvW
    ShellExecuteW(nullptr, L"open", selfPath().c_str(), (L"\"" + arg + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
    DestroyWindow(G.wnd);
}

// =============================================================== main window
// True when running from the Microsoft Store (MSIX). Registry writes there are virtualised, so Explorer integration is unavailable.
static bool isPackaged() { UINT32 len = 0; return GetCurrentPackageFullName(&len, nullptr) != APPMODEL_ERROR_NO_PACKAGE; }
static HMENU buildMenu() {
    HMENU bar = CreateMenu(), f = CreatePopupMenu(), c = CreatePopupMenu(), t = CreatePopupMenu(), fav = CreatePopupMenu(), o = CreatePopupMenu(), h = CreatePopupMenu(), lg = CreatePopupMenu();
    AppendMenuW(f, MF_STRING, ID_FILE_OPEN, T(Str::Open).c_str()); AppendMenuW(f, MF_STRING, ID_FILE_CLOSE, T(Str::Close).c_str());
    AppendMenuW(f, MF_SEPARATOR, 0, nullptr); AppendMenuW(f, MF_STRING, ID_FILE_EXIT, T(Str::Exit).c_str());
    struct { int id; Str s; } cm[] = {{ID_CMD_ADD, Str::Add}, {ID_CMD_EXTRACT, Str::Extract}, {ID_CMD_TEST, Str::Test}, {ID_CMD_VIEW, Str::View}, {ID_CMD_DELETE, Str::Delete},
                                      {ID_CMD_FIND, Str::Find}, {0, Str::Add}, {ID_CMD_COMMENT, Str::Comment}, {ID_CMD_SFX, Str::Sfx}, {ID_CMD_SELALL, Str::SelectAll}, {ID_CMD_REFRESH, Str::Refresh}};
    for (auto& e : cm) { if (!e.id) AppendMenuW(c, MF_SEPARATOR, 0, nullptr); else AppendMenuW(c, MF_STRING, e.id, T(e.s).c_str()); }
    struct { int id; Str s; } tm[] = {{ID_CMD_WIZARD, Str::Wizard}, {ID_CMD_INFO, Str::Info}, {ID_CMD_VIRUS, Str::VirusScan}, {ID_CMD_REPAIR, Str::Repair}};
    for (auto& e : tm) AppendMenuW(t, MF_STRING, e.id, T(e.s).c_str());
    const wchar_t* ln[] = {L"English", L"العربية", L"中文 (简体)", L"日本語"};
    for (int i = 0; i < 4; ++i) AppendMenuW(lg, MF_STRING | (i == (int)g_lang ? MF_CHECKED : 0), ID_LANG_BASE + i, ln[i]);
    AppendMenuW(o, MF_POPUP, (UINT_PTR)lg, T(Str::Language).c_str()); AppendMenuW(o, MF_SEPARATOR, 0, nullptr);
    UINT shellFlags = MF_STRING | (isPackaged() ? MF_GRAYED : 0);
    AppendMenuW(o, shellFlags, ID_SHELL_ON, T(Str::ShellOn).c_str()); AppendMenuW(o, shellFlags, ID_SHELL_OFF, T(Str::ShellOff).c_str());
    AppendMenuW(h, MF_STRING, ID_HELP_ABOUT, T(Str::About).c_str());
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)f, T(Str::MFile).c_str()); AppendMenuW(bar, MF_POPUP, (UINT_PTR)c, T(Str::MCommands).c_str());
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)t, T(Str::MTools).c_str()); AppendMenuW(bar, MF_POPUP, (UINT_PTR)fav, T(Str::MFavorites).c_str());
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)o, T(Str::MOptions).c_str()); AppendMenuW(bar, MF_POPUP, (UINT_PTR)h, T(Str::MHelp).c_str());
    return bar;
}
static void layout() {
    RECT rc; GetClientRect(G.wnd, &rc); int W = rc.right, H = rc.bottom;
    SendMessageW(G.tb, TB_AUTOSIZE, 0, 0); RECT tbR; GetWindowRect(G.tb, &tbR); int tbH = tbR.bottom - tbR.top;
    SendMessageW(G.status, WM_SIZE, 0, 0); RECT sr; GetWindowRect(G.status, &sr); int sbH = sr.bottom - sr.top;
    int w1 = dpiScale(30); int parts[3] = {w1, w1 * 2, -1}; SendMessageW(G.status, SB_SETPARTS, 3, (LPARAM)parts);
    int ah = dpiScale(26), pad = dpiScale(4), bw = dpiScale(28);
    MoveWindow(G.upBtn, pad, tbH + pad, bw, ah, TRUE);
    MoveWindow(G.addr, pad * 2 + bw, tbH + pad, W - bw - pad * 3, ah, TRUE);
    int top = tbH + ah + pad * 2; MoveWindow(G.list, 0, top, W, std::max(0, H - top - sbH), TRUE);
}
static LRESULT CALLBACK addrProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if (m == WM_KEYDOWN && w == VK_RETURN) { int n = GetWindowTextLengthW(h); std::wstring s((size_t)n + 1, L'\0'); GetWindowTextW(h, s.data(), n + 1); s.resize((size_t)n); navigateTo(s); return 0; }
    if (m == WM_CHAR && w == VK_RETURN) return 0;
    return DefSubclassProc(h, m, w, l);
}
static void createChildren(HWND hwnd) {
    NONCLIENTMETRICSW ncm{sizeof ncm}; SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0, G.dpi); G.font = CreateFontIndirectW(&ncm.lfMessageFont);
    int icoSz = dpiScale(16);
    G.hApp = (HICON)LoadImageW(g_inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, icoSz, icoSz, LR_DEFAULTCOLOR);
    G.hArcSm = (HICON)LoadImageW(g_inst, MAKEINTRESOURCEW(IDI_ARCHIVE), IMAGE_ICON, icoSz, icoSz, LR_DEFAULTCOLOR);
    // toolbar
    G.tb = CreateWindowExW(0, TOOLBARCLASSNAMEW, nullptr, WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | CCS_NODIVIDER, 0, 0, 0, 0, hwnd, nullptr, g_inst, nullptr);
    SendMessageW(G.tb, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    int tsz = G.dpi >= 144 ? 48 : 32;
    HBITMAP bmp = (HBITMAP)LoadImageW(g_inst, MAKEINTRESOURCEW(tsz == 48 ? IDB_TB48 : IDB_TB32), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
    HIMAGELIST tbIl = ImageList_Create(tsz, tsz, ILC_COLOR32, 12, 0); ImageList_Add(tbIl, bmp, nullptr); DeleteObject(bmp);
    SendMessageW(G.tb, TB_SETIMAGELIST, 0, (LPARAM)tbIl);
    struct { int id; Str s; int img; } defs[] = {{ID_CMD_ADD, Str::Add, 0}, {ID_CMD_EXTRACT, Str::Extract, 1}, {ID_CMD_TEST, Str::Test, 2}, {ID_CMD_VIEW, Str::View, 3},
        {ID_CMD_DELETE, Str::Delete, 4}, {ID_CMD_FIND, Str::Find, 5}, {ID_CMD_WIZARD, Str::Wizard, 6}, {ID_CMD_INFO, Str::Info, 7}, {-1, Str::Add, 0},
        {ID_CMD_VIRUS, Str::VirusScan, 8}, {ID_CMD_COMMENT, Str::Comment, 9}, {ID_CMD_SFX, Str::Sfx, 10}, {ID_CMD_REPAIR, Str::Repair, 11}};
    std::vector<wchar_t> strs; for (auto& d : defs) if (d.id > 0) { auto s = T(d.s); strs.insert(strs.end(), s.begin(), s.end()); strs.push_back(0); } strs.push_back(0);
    int base = (int)SendMessageW(G.tb, TB_ADDSTRING, 0, (LPARAM)strs.data()); int k = 0; std::vector<TBBUTTON> btn;
    for (auto& d : defs) {
        TBBUTTON b{}; if (d.id < 0) { b.fsStyle = BTNS_SEP; } else { b.iBitmap = d.img; b.idCommand = d.id; b.fsState = TBSTATE_ENABLED; b.fsStyle = BTNS_AUTOSIZE; b.iString = base + k++; }
        btn.push_back(b);
    }
    SendMessageW(G.tb, TB_ADDBUTTONS, (WPARAM)btn.size(), (LPARAM)btn.data());
    // address row
    G.upBtn = CreateWindowExW(0, L"BUTTON", L"\u2191", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)ID_CMD_UP, g_inst, nullptr);
    G.addr = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, hwnd, nullptr, g_inst, nullptr);
    SetWindowSubclass(G.addr, addrProc, 1, 0);
    // list
    G.list = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, nullptr, WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_OWNERDATA | LVS_SHAREIMAGELISTS | WS_TABSTOP, 0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)5000, g_inst, nullptr);
    ListView_SetExtendedListViewStyle(G.list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_HEADERDRAGDROP | LVS_EX_LABELTIP);
    SetWindowTheme(G.list, L"Explorer", nullptr);
    G.il = ImageList_Create(icoSz, icoSz, ILC_COLOR32 | ILC_MASK, 64, 64); ListView_SetImageList(G.list, G.il, LVSIL_SMALL);
    {   std::wstring ty; G.folderIcon = getIcon(L"x", true, false, L"", ty); }
    G.status = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr, WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, hwnd, nullptr, g_inst, nullptr);
    for (HWND c : {G.list, G.addr, G.status, G.upBtn}) SendMessageW(c, WM_SETFONT, (WPARAM)G.font, TRUE);
    SendMessageW(G.tb, WM_SETFONT, (WPARAM)G.font, TRUE);
    DragAcceptFiles(hwnd, TRUE);
}
static void showContextMenu(POINT pt) {
    HMENU m = CreatePopupMenu();
    struct { int id; Str s; } e[] = {{ID_CMD_EXTRACT, Str::Extract}, {ID_CMD_ADD, Str::Add}, {ID_CMD_VIEW, Str::View}, {ID_CMD_DELETE, Str::Delete}, {ID_CMD_TEST, Str::Test}, {ID_CMD_INFO, Str::Info}};
    for (auto& x : e) AppendMenuW(m, MF_STRING, x.id, T(x.s).c_str());
    UINT flags = TPM_RIGHTBUTTON | (isRtl() ? TPM_LAYOUTRTL : 0); TrackPopupMenu(m, flags, pt.x, pt.y, 0, G.wnd, nullptr); DestroyMenu(m);
}
static void openRow(int i) {
    if (i < 0 || i >= (int)G.items.size()) return;
    Item it = G.items[i];
    if (it.up) { goUp(); return; }
    if (it.dir) { if (G.inArc) G.arcDir += it.name + L"/"; else G.fsDir = it.full; populate(); return; }
    if (G.inArc) { cmdView(); return; }
    if (isArchiveExt(it.name)) openArchive(it.full); else ShellExecuteW(G.wnd, L"open", it.full.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
static void onCommand(int id) {
    switch (id) {
    case ID_FILE_OPEN: { auto f = pickFiles(G.wnd, true, false); if (!f.empty()) openArchive(f[0]); break; }
    case ID_FILE_CLOSE: if (G.inArc) closeArchive(); break;
    case ID_FILE_EXIT: DestroyWindow(G.wnd); break;
    case ID_CMD_ADD: {
        if (G.inArc) { auto f = pickFiles(G.wnd, false, true); if (!f.empty()) doAdd(f); }
        else doAdd(selectedFsPaths());
        break; }
    case ID_CMD_EXTRACT: cmdExtract(); break;
    case ID_CMD_TEST: cmdTest(); break;
    case ID_CMD_VIEW: cmdView(); break;
    case ID_CMD_DELETE: cmdDelete(); break;
    case ID_CMD_FIND: cmdFind(); break;
    case ID_CMD_WIZARD: cmdWizard(); break;
    case ID_CMD_INFO: cmdInfo(); break;
    case ID_CMD_VIRUS: cmdVirus(); break;
    case ID_CMD_COMMENT: cmdComment(); break;
    case ID_CMD_SFX: cmdSfx(); break;
    case ID_CMD_REPAIR: cmdRepair(); break;
    case ID_CMD_UP: goUp(); break;
    case ID_CMD_REFRESH: populate(); break;
    case ID_CMD_SELALL: if (GetFocus() == G.addr) SendMessageW(G.addr, EM_SETSEL, 0, -1); else ListView_SetItemState(G.list, -1, LVIS_SELECTED, LVIS_SELECTED); break;
    case ID_SHELL_ON: shellIntegration(true); msg(G.wnd, T(Str::MsgShellDone)); break;
    case ID_SHELL_OFF: shellIntegration(false); msg(G.wnd, T(Str::MsgShellDone)); break;
    case ID_HELP_ABOUT: runDialog(IDD_ABOUT, G.wnd, aboutProc, 0); break;
    default: if (id >= ID_LANG_BASE && id < ID_LANG_BASE + 4 && id - ID_LANG_BASE != (int)g_lang) setLang(id - ID_LANG_BASE); break;
    }
}
static LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE: G.wnd = h; G.dpi = (int)GetDpiForWindow(h); createChildren(h); setupColumns(); return 0;
    case WM_SIZE: layout(); return 0;
    case WM_DPICHANGED: { RECT* r = (RECT*)l; SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
    case WM_SETFOCUS: SetFocus(G.list); return 0;
    case WM_COMMAND: if (HIWORD(w) == 0 || HIWORD(w) == 1) { onCommand(LOWORD(w)); return 0; } break;
    case WM_RUN_PENDING: { auto v = G.pendingAdd; G.pendingAdd.clear(); doAdd(v); return 0; }
    case WM_DROPFILES: {
        HDROP dr = (HDROP)w; UINT n = DragQueryFileW(dr, 0xFFFFFFFF, nullptr, 0); std::vector<fs::path> v;
        for (UINT i = 0; i < n; ++i) { UINT len = DragQueryFileW(dr, i, nullptr, 0); std::wstring s(len + 1, L'\0'); DragQueryFileW(dr, i, s.data(), len + 1); s.resize(len); v.push_back(s); }
        DragFinish(dr);
        if (v.size() == 1 && isArchiveExt(v[0].wstring()) && !G.inArc) openArchive(v[0]); else doAdd(v);
        return 0; }
    case WM_CONTEXTMENU: if ((HWND)w == G.list) { POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)}; if (pt.x == -1) { RECT r; GetWindowRect(G.list, &r); pt = {r.left + 20, r.top + 20}; } showContextMenu(pt); return 0; } break;
    case WM_NOTIFY: {
        NMHDR* nh = (NMHDR*)l;
        if (nh->hwndFrom == G.list) {
            switch (nh->code) {
            case LVN_GETDISPINFOW: {
                auto* di = (NMLVDISPINFOW*)l; if (di->item.iItem < 0 || di->item.iItem >= (int)G.items.size()) return 0;
                const Item& it = G.items[di->item.iItem];
                if (di->item.mask & LVIF_IMAGE) di->item.iImage = it.icon;
                if (di->item.mask & LVIF_TEXT) {
                    std::wstring t; int col = G.cols[di->item.iSubItem];
                    switch (col) {
                    case C_NAME: t = it.name; break;
                    case C_SIZE: if (!it.up && !(it.dir && !G.inArc)) t = fmtNum(it.size); break;
                    case C_PACKED: if (!it.up) t = fmtNum(it.packed); break;
                    case C_TYPE: t = it.type; break;
                    case C_MOD: if (it.hasTime) t = fmtTime(it.ft); break;
                    case C_CRC: if (!it.dir && it.hasCrc) { wchar_t b[16]; swprintf(b, 16, L"%08X", it.crc); t = b; } break;
                    }
                    wcsncpy_s(di->item.pszText, di->item.cchTextMax, t.c_str(), _TRUNCATE);
                }
                return 0; }
            case LVN_ITEMACTIVATE: openRow(((NMITEMACTIVATE*)l)->iItem); return 0;
            case LVN_COLUMNCLICK: { int c = ((NMLISTVIEW*)l)->iSubItem; if (c == G.sortCol) G.asc = !G.asc; else { G.sortCol = c; G.asc = true; } sortItems(); InvalidateRect(G.list, nullptr, TRUE); return 0; }
            case LVN_ITEMCHANGED: {
                auto* nl = (NMLISTVIEW*)l; if (!(nl->uChanged & LVIF_STATE)) break;
                auto rows = selectedRows(); if (rows.empty()) { updateChrome(); return 0; }
                unsigned long long tot = 0; for (int r : rows) tot += G.items[r].size;
                SendMessageW(G.status, SB_SETTEXTW, 2, (LPARAM)TF(Str::StatSel, (int)rows.size(), fmtNum(tot)).c_str()); return 0; }
            case LVN_KEYDOWN: {
                WORD k = ((NMLVKEYDOWN*)l)->wVKey;
                if (k == VK_BACK) goUp(); else if (k == VK_DELETE) cmdDelete(); return 0; }
            }
        }
        break; }
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// =============================================================== entry point
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    g_inst = inst; OleInitialize(nullptr);
    INITCOMMONCONTROLSEX ic{sizeof ic, ICC_WIN95_CLASSES | ICC_BAR_CLASSES | ICC_LISTVIEW_CLASSES | ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES}; InitCommonControlsEx(&ic);
    loadLang();
    int argc = 0; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    // --- self-extracting mode: this exe carries an appended ZIP
    { ArchiveFile self; if (loadArc(selfPath(), self) && self.a.base > 0 && !self.a.entries.empty()) {
        runExtract(nullptr, self, allEntries(self), L"", true); return 0; } }

    // --- /x <archive> : extract to a folder next to the archive, no main window
    if (argc >= 3 && !wcscmp(argv[1], L"/x")) {
        ArchiveFile A; Status st; if (!loadArc(argv[2], A, &st)) { msgStatus(nullptr, st); return 1; }
        fs::path dest = fs::path(A.pathW).parent_path() / archiveStem(A.pathW);
        Progress pr; pr.start(nullptr, Str::PrgExtract); auto r = extractEntries(A, allEntries(A), L"", dest, 3, pr); pr.end();
        if (r.failed) msg(nullptr, TF(Str::MsgExtOk, r.ok, r.failed), MB_ICONWARNING);
        else if (!r.canceled) ShellExecuteW(nullptr, L"open", dest.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return 0;
    }
    WNDCLASSEXW wc{sizeof wc}; wc.lpfnWndProc = wndProc; wc.hInstance = inst; wc.lpszClassName = kClass; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hIcon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    wc.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    RegisterClassExW(&wc);

    wchar_t down[MAX_PATH] = L""; SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, down); G.fsDir = fs::path(down) / L"Downloads";
    std::error_code ec; if (!fs::is_directory(G.fsDir, ec)) G.fsDir = down;
    fs::path openPath; bool addMode = false;
    if (argc >= 3 && !wcscmp(argv[1], L"/add")) { addMode = true; for (int i = 2; i < argc; ++i) G.pendingAdd.push_back(argv[i]); G.fsDir = G.pendingAdd[0].parent_path(); }
    else if (argc >= 2) openPath = argv[1];
    if (!openPath.empty() && fs::is_directory(openPath, ec)) { G.fsDir = openPath; openPath.clear(); }

    int sysDpi = (int)GetDpiForSystem();
    HWND hwnd = CreateWindowExW(isRtl() ? WS_EX_LAYOUTRTL : 0, kClass, L"Tavrynexo Archive", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, MulDiv(900, sysDpi, 96), MulDiv(620, sysDpi, 96), nullptr, buildMenu(), inst, nullptr);
    if (!hwnd) return 1;
    populate(); ShowWindow(hwnd, show); UpdateWindow(hwnd);
    if (!openPath.empty()) openArchive(openPath);
    if (addMode) PostMessageW(hwnd, WM_RUN_PENDING, 0, 0);

    ACCEL acc[] = {{FCONTROL | FVIRTKEY, 'O', ID_FILE_OPEN}, {FCONTROL | FVIRTKEY, 'A', ID_CMD_SELALL}, {FVIRTKEY, VK_F5, ID_CMD_REFRESH}};
    HACCEL ha = CreateAcceleratorTableW(acc, 3);
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { if (!TranslateAcceleratorW(hwnd, ha, &m)) { TranslateMessage(&m); DispatchMessageW(&m); } }
    return (int)m.wParam;
}
