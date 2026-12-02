// Tavrynexo Archive - Win32 helpers shared by the UI
#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <ole2.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <uxtheme.h>

#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <format>
#include <string>
#include <vector>

#include "i18n.hpp"
#include "resource.h"
#include "zipcore.hpp"

namespace fs = std::filesystem;

inline Lang g_lang = Lang::EN;
inline HINSTANCE g_inst = nullptr;

inline bool isRtl() { return g_lang == Lang::AR; }
inline std::wstring T(Str s) { return tr(g_lang, s); }
template <class... A> std::wstring TF(Str s, A... a) {
    return std::vformat(std::wstring_view(tr(g_lang, s)), std::make_wformat_args(a...));
}
inline void setT(HWND d, int id, Str s) { SetDlgItemTextW(d, id, tr(g_lang, s)); }

inline std::wstring toW(const std::string& s, UINT cp = CP_UTF8) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0'); MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), w.data(), n); return w;
}
inline std::string toU8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, '\0'); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr); return s;
}
inline std::wstring lower(std::wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }

// 1.234.567 style number using the user's locale separators
inline std::wstring fmtNum(unsigned long long v) {
    wchar_t sep[8] = L",", dec[8] = L".";
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_STHOUSAND, sep, 8);
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SDECIMAL, dec, 8);
    wchar_t in[40]; swprintf(in, 40, L"%llu", v);
    NUMBERFMTW nf{}; nf.NumDigits = 0; nf.LeadingZero = 0; nf.Grouping = 3; nf.lpDecimalSep = dec; nf.lpThousandSep = sep; nf.NegativeOrder = 1;
    wchar_t out[80]; if (GetNumberFormatEx(LOCALE_NAME_USER_DEFAULT, 0, in, &nf, out, 80)) return out;
    return in;
}
inline std::wstring fmtTime(const FILETIME& localFt) {
    SYSTEMTIME st; if (!FileTimeToSystemTime(&localFt, &st)) return {};
    wchar_t d[64], t[32];
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &st, L"dd MMM yyyy", d, 64, nullptr);
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &st, L"H:mm", t, 32);
    return std::wstring(d) + L" " + t;
}

// Loads a dialog template; for Arabic the extended style WS_EX_LAYOUTRTL is patched in so the dialog is mirrored.
inline std::vector<BYTE> dlgTemplate(int id) {
    HRSRC r = FindResourceW(g_inst, MAKEINTRESOURCEW(id), RT_DIALOG);
    HGLOBAL g = LoadResource(g_inst, r); DWORD sz = SizeofResource(g_inst, r);
    const BYTE* p = (const BYTE*)LockResource(g);
    std::vector<BYTE> b(p, p + sz);
    if (isRtl() && sz > 12) { DWORD ex; memcpy(&ex, b.data() + 8, 4); ex |= WS_EX_LAYOUTRTL; memcpy(b.data() + 8, &ex, 4); }
    return b;
}
inline INT_PTR runDialog(int id, HWND parent, DLGPROC proc, LPARAM lp) {
    auto b = dlgTemplate(id);
    return DialogBoxIndirectParamW(g_inst, (LPCDLGTEMPLATEW)b.data(), parent, proc, lp);
}
inline void pumpMessages() {
    MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
}

struct Progress {
    HWND dlg = nullptr, parent = nullptr; bool cancel = false; DWORD last = 0;
    static INT_PTR CALLBACK proc(HWND d, UINT m, WPARAM w, LPARAM l) {
        if (m == WM_INITDIALOG) { SetWindowLongPtrW(d, DWLP_USER, l); return TRUE; }
        if (m == WM_COMMAND && LOWORD(w) == IDCANCEL) { ((Progress*)GetWindowLongPtrW(d, DWLP_USER))->cancel = true; return TRUE; }
        return FALSE;
    }
    void start(HWND par, Str title) {
        parent = par; auto b = dlgTemplate(IDD_PROGRESS);
        dlg = CreateDialogIndirectParamW(g_inst, (LPCDLGTEMPLATEW)b.data(), par, proc, (LPARAM)this);
        SetWindowTextW(dlg, T(title).c_str()); setT(dlg, IDCANCEL, Str::Cancel);
        SendDlgItemMessageW(dlg, IDC_PROGBAR, PBM_SETRANGE32, 0, 100);
        if (par) EnableWindow(par, FALSE);
        ShowWindow(dlg, SW_SHOW); pumpMessages();
    }
    bool step(const std::wstring& text, int pct) {
        DWORD now = GetTickCount();
        if (now - last > 40 || pct >= 100) {
            last = now; SetDlgItemTextW(dlg, IDC_PROGTEXT, text.c_str());
            SendDlgItemMessageW(dlg, IDC_PROGBAR, PBM_SETPOS, (WPARAM)std::clamp(pct, 0, 100), 0);
            MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); } }
        }
        return !cancel;
    }
    void end() { if (parent) EnableWindow(parent, TRUE); if (dlg) DestroyWindow(dlg); dlg = nullptr; if (parent) SetForegroundWindow(parent); }
};
