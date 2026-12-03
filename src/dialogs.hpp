// Tavrynexo Archive - modal dialogs
#pragma once
#include "winutil.hpp"

struct AddParams { std::wstring name, pw, comment; int level = 3, format = 0, enc = 1; bool del = false, test = false; };

static int formatFromName(const std::wstring& n) {
    std::wstring l = n; for (auto& c : l) c = (wchar_t)towlower(c);
    auto ends = [&](const wchar_t* e) { size_t k = wcslen(e); return l.size() >= k && l.compare(l.size() - k, k, e) == 0; };
    if (ends(L".7z")) return 1; if (ends(L".tar.gz") || ends(L".tgz")) return 3; if (ends(L".tar")) return 2; return 0;
}
static std::wstring withFormatExt(std::wstring n, int fmt) {
    std::wstring l = n; for (auto& c : l) c = (wchar_t)towlower(c);
    for (const wchar_t* e : {L".tar.gz", L".tgz", L".zip", L".7z", L".tar"}) { size_t k = wcslen(e); if (l.size() > k && l.compare(l.size() - k, k, e) == 0) { n.resize(n.size() - k); break; } }
    static const wchar_t* ext[] = {L".zip", L".7z", L".tar", L".tar.gz"}; return n + ext[fmt];
}
static void syncAddControls(HWND d) {      // password / encryption / comment are ZIP-only features
    bool zip = SendDlgItemMessageW(d, IDC_FORMAT, CB_GETCURSEL, 0, 0) == 0;
    for (int id : {IDC_PASSWORD, IDC_SHOWPW, IDC_ENC, IDC_L3, IDC_L6, IDC_COMMENT, IDC_L4}) EnableWindow(GetDlgItem(d, id), zip);
    bool lvl = SendDlgItemMessageW(d, IDC_FORMAT, CB_GETCURSEL, 0, 0) != 2; EnableWindow(GetDlgItem(d, IDC_LEVEL), lvl);
}
struct ExtractParams { std::wstring dest; int ow = 0; bool openExp = false; };
struct PwParams { std::wstring file, pw; };
struct InfoParams { std::vector<std::pair<std::wstring, std::wstring>> rows; int pct = 0; };

static void togglePw(HWND d, int editId, int chkId) {
    bool show = IsDlgButtonChecked(d, chkId) == BST_CHECKED;
    SendDlgItemMessageW(d, editId, EM_SETPASSWORDCHAR, show ? 0 : 0x25CF, 0);
    InvalidateRect(GetDlgItem(d, editId), nullptr, TRUE);
}
static std::wstring getText(HWND d, int id) {
    int n = GetWindowTextLengthW(GetDlgItem(d, id)); std::wstring s((size_t)n + 1, L'\0');
    GetDlgItemTextW(d, id, s.data(), n + 1); s.resize((size_t)n); return s;
}

static INT_PTR CALLBACK addProc(HWND d, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_INITDIALOG) {
        SetWindowLongPtrW(d, DWLP_USER, l); auto* p = (AddParams*)l;
        SetWindowTextW(d, T(Str::AddTitle).c_str());
        setT(d, IDC_L1, Str::ArcName); setT(d, IDC_L2, Str::Level); setT(d, IDC_L5, Str::FormatLbl); setT(d, IDC_L6, Str::EncLbl); setT(d, IDC_L3, Str::Password); setT(d, IDC_L4, Str::CommentLbl);
        setT(d, IDC_BROWSE, Str::Browse); setT(d, IDC_SHOWPW, Str::ShowPw); setT(d, IDC_DELSRC, Str::DelSrc);
        setT(d, IDC_TESTAFTER, Str::TestAfter); setT(d, IDOK, Str::OK); setT(d, IDCANCEL, Str::Cancel);
        for (Str s : {Str::LvStore, Str::LvFastest, Str::LvFast, Str::LvNormal, Str::LvGood, Str::LvBest})
            SendDlgItemMessageW(d, IDC_LEVEL, CB_ADDSTRING, 0, (LPARAM)T(s).c_str());
        SendDlgItemMessageW(d, IDC_LEVEL, CB_SETCURSEL, p->level, 0);
        for (const wchar_t* f : {L"ZIP", L"7z", L"TAR", L"TAR.GZ"}) SendDlgItemMessageW(d, IDC_FORMAT, CB_ADDSTRING, 0, (LPARAM)f);
        SendDlgItemMessageW(d, IDC_FORMAT, CB_SETCURSEL, formatFromName(p->name), 0);
        SendDlgItemMessageW(d, IDC_ENC, CB_ADDSTRING, 0, (LPARAM)T(Str::EncZip).c_str()); SendDlgItemMessageW(d, IDC_ENC, CB_ADDSTRING, 0, (LPARAM)T(Str::EncAes).c_str());
        SendDlgItemMessageW(d, IDC_ENC, CB_SETCURSEL, p->enc, 0); syncAddControls(d);
        SetDlgItemTextW(d, IDC_NAME, p->name.c_str()); SetDlgItemTextW(d, IDC_COMMENT, p->comment.c_str());
        CheckDlgButton(d, IDC_DELSRC, p->del); CheckDlgButton(d, IDC_TESTAFTER, p->test);
        SendDlgItemMessageW(d, IDC_PASSWORD, EM_SETPASSWORDCHAR, 0x25CF, 0);
        return TRUE;
    }
    if (m == WM_COMMAND) {
        auto* p = (AddParams*)GetWindowLongPtrW(d, DWLP_USER);
        switch (LOWORD(w)) {
        case IDC_SHOWPW: togglePw(d, IDC_PASSWORD, IDC_SHOWPW); return TRUE;
        case IDC_FORMAT:
            if (HIWORD(w) == CBN_SELCHANGE) { int f = (int)SendDlgItemMessageW(d, IDC_FORMAT, CB_GETCURSEL, 0, 0); SetDlgItemTextW(d, IDC_NAME, withFormatExt(getText(d, IDC_NAME), f).c_str()); syncAddControls(d); }
            return TRUE;
        case IDC_BROWSE: {
            wchar_t buf[MAX_PATH * 2]; wcsncpy_s(buf, getText(d, IDC_NAME).c_str(), _TRUNCATE);
            OPENFILENAMEW o{sizeof o}; o.hwndOwner = d; o.lpstrFile = buf; o.nMaxFile = MAX_PATH * 2;
            o.lpstrFilter = L"ZIP / 7z / TAR\0*.zip;*.7z;*.tar;*.tar.gz;*.tgz\0\0"; o.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_EXPLORER;
            if (GetSaveFileNameW(&o)) SetDlgItemTextW(d, IDC_NAME, buf);
            return TRUE; }
        case IDOK:
            p->name = getText(d, IDC_NAME); p->pw = getText(d, IDC_PASSWORD); p->comment = getText(d, IDC_COMMENT);
            p->level = (int)SendDlgItemMessageW(d, IDC_LEVEL, CB_GETCURSEL, 0, 0);
            p->format = (int)SendDlgItemMessageW(d, IDC_FORMAT, CB_GETCURSEL, 0, 0); p->enc = (int)SendDlgItemMessageW(d, IDC_ENC, CB_GETCURSEL, 0, 0);
            p->name = withFormatExt(p->name, p->format); if (p->format != 0) { p->pw.clear(); p->comment.clear(); }
            p->del = IsDlgButtonChecked(d, IDC_DELSRC) == BST_CHECKED; p->test = IsDlgButtonChecked(d, IDC_TESTAFTER) == BST_CHECKED;
            if (p->name.empty()) return TRUE;
            EndDialog(d, IDOK); return TRUE;
        case IDCANCEL: EndDialog(d, IDCANCEL); return TRUE;
        }
    }
    return FALSE;
}

static INT_PTR CALLBACK extractProc(HWND d, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_INITDIALOG) {
        SetWindowLongPtrW(d, DWLP_USER, l); auto* p = (ExtractParams*)l;
        SetWindowTextW(d, T(Str::ExtTitle).c_str());
        setT(d, IDC_L1, Str::DestPath); setT(d, IDC_BROWSE, Str::Browse); setT(d, IDC_GRP_OW, Str::OwMode);
        setT(d, IDC_OW_ASK, Str::OwAsk); setT(d, IDC_OW_ALL, Str::OwAll); setT(d, IDC_OW_SKIP, Str::OwSkip); setT(d, IDC_OW_REN, Str::OwRename);
        setT(d, IDC_OPENEXP, Str::OpenExp); setT(d, IDOK, Str::OK); setT(d, IDCANCEL, Str::Cancel);
        SetDlgItemTextW(d, IDC_DEST, p->dest.c_str());
        CheckRadioButton(d, IDC_OW_ASK, IDC_OW_REN, IDC_OW_ASK + p->ow); CheckDlgButton(d, IDC_OPENEXP, p->openExp);
        return TRUE;
    }
    if (m == WM_COMMAND) {
        auto* p = (ExtractParams*)GetWindowLongPtrW(d, DWLP_USER);
        switch (LOWORD(w)) {
        case IDC_BROWSE: {
            BROWSEINFOW bi{}; bi.hwndOwner = d; bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            if (PIDLIST_ABSOLUTE pi = SHBrowseForFolderW(&bi)) { wchar_t pth[MAX_PATH]; if (SHGetPathFromIDListW(pi, pth)) SetDlgItemTextW(d, IDC_DEST, pth); CoTaskMemFree(pi); }
            return TRUE; }
        case IDOK:
            p->dest = getText(d, IDC_DEST); if (p->dest.empty()) return TRUE;
            for (int i = 0; i < 4; ++i) if (IsDlgButtonChecked(d, IDC_OW_ASK + i) == BST_CHECKED) p->ow = i;
            p->openExp = IsDlgButtonChecked(d, IDC_OPENEXP) == BST_CHECKED; EndDialog(d, IDOK); return TRUE;
        case IDCANCEL: EndDialog(d, IDCANCEL); return TRUE;
        }
    }
    return FALSE;
}

static INT_PTR CALLBACK pwProc(HWND d, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_INITDIALOG) {
        SetWindowLongPtrW(d, DWLP_USER, l); auto* p = (PwParams*)l;
        SetWindowTextW(d, T(Str::PwTitle).c_str()); SetDlgItemTextW(d, IDC_L1, TF(Str::PwFor, p->file).c_str());
        setT(d, IDC_SHOWPW, Str::ShowPw); setT(d, IDOK, Str::OK); setT(d, IDCANCEL, Str::Cancel);
        SendDlgItemMessageW(d, IDC_PASSWORD, EM_SETPASSWORDCHAR, 0x25CF, 0);
        return TRUE;
    }
    if (m == WM_COMMAND) {
        auto* p = (PwParams*)GetWindowLongPtrW(d, DWLP_USER);
        switch (LOWORD(w)) {
        case IDC_SHOWPW: togglePw(d, IDC_PASSWORD, IDC_SHOWPW); return TRUE;
        case IDOK: p->pw = getText(d, IDC_PASSWORD); EndDialog(d, IDOK); return TRUE;
        case IDCANCEL: EndDialog(d, IDCANCEL); return TRUE;
        }
    }
    return FALSE;
}

static INT_PTR CALLBACK infoProc(HWND d, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_INITDIALOG) {
        auto* p = (InfoParams*)l; SetWindowTextW(d, T(Str::InfoTitle).c_str()); setT(d, IDOK, Str::OK);
        HWND bar = GetDlgItem(d, IDC_INFOBAR); SetWindowTheme(bar, L"", L"");
        SendMessageW(bar, PBM_SETRANGE32, 0, 100); SendMessageW(bar, PBM_SETPOS, p->pct, 0);
        SendMessageW(bar, PBM_SETBARCOLOR, 0, RGB(222, 52, 138)); SendMessageW(bar, PBM_SETBKCOLOR, 0, RGB(92, 132, 255));
        SetDlgItemTextW(d, IDC_INFOPCT, (std::to_wstring(p->pct) + L"%").c_str());
        HWND lv = GetDlgItem(d, IDC_INFOLIST); UINT dpi = GetDpiForWindow(d);
        ListView_SetExtendedListViewStyle(lv, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        LVCOLUMNW c{}; c.mask = LVCF_WIDTH; c.cx = MulDiv(190, dpi, 96); ListView_InsertColumn(lv, 0, &c);
        c.cx = MulDiv(130, dpi, 96); ListView_InsertColumn(lv, 1, &c);
        int i = 0;
        for (auto& r : p->rows) {
            LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = i; it.pszText = (LPWSTR)r.first.c_str(); ListView_InsertItem(lv, &it);
            ListView_SetItemText(lv, i, 1, (LPWSTR)r.second.c_str()); ++i;
        }
        return TRUE;
    }
    if (m == WM_COMMAND && (LOWORD(w) == IDOK || LOWORD(w) == IDCANCEL)) { EndDialog(d, IDOK); return TRUE; }
    return FALSE;
}

static INT_PTR CALLBACK commentProc(HWND d, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_INITDIALOG) {
        SetWindowLongPtrW(d, DWLP_USER, l); auto* s = (std::wstring*)l;
        SetWindowTextW(d, T(Str::CmtTitle).c_str()); setT(d, IDOK, Str::OK); setT(d, IDCANCEL, Str::Cancel);
        SetDlgItemTextW(d, IDC_COMMENT, s->c_str()); return TRUE;
    }
    if (m == WM_COMMAND) {
        if (LOWORD(w) == IDOK) { *(std::wstring*)GetWindowLongPtrW(d, DWLP_USER) = getText(d, IDC_COMMENT); EndDialog(d, IDOK); return TRUE; }
        if (LOWORD(w) == IDCANCEL) { EndDialog(d, IDCANCEL); return TRUE; }
    }
    return FALSE;
}

static INT_PTR CALLBACK wizardProc(HWND d, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_INITDIALOG) {
        SetWindowLongPtrW(d, DWLP_USER, l); SetWindowTextW(d, T(Str::WizTitle).c_str());
        setT(d, IDC_L1, Str::WizHelp); setT(d, IDC_WIZ1, Str::WizUnpack); setT(d, IDC_WIZ2, Str::WizCreate); setT(d, IDC_WIZ3, Str::WizAddEx);
        setT(d, IDOK, Str::Next); setT(d, IDCANCEL, Str::Cancel); CheckRadioButton(d, IDC_WIZ1, IDC_WIZ3, IDC_WIZ1);
        return TRUE;
    }
    if (m == WM_COMMAND) {
        if (LOWORD(w) == IDOK) {
            int* r = (int*)GetWindowLongPtrW(d, DWLP_USER);
            for (int i = 0; i < 3; ++i) if (IsDlgButtonChecked(d, IDC_WIZ1 + i) == BST_CHECKED) *r = i;
            EndDialog(d, IDOK); return TRUE;
        }
        if (LOWORD(w) == IDCANCEL) { EndDialog(d, IDCANCEL); return TRUE; }
    }
    return FALSE;
}

static INT_PTR CALLBACK aboutProc(HWND d, UINT m, WPARAM w, LPARAM) {
    if (m == WM_INITDIALOG) { SetWindowTextW(d, T(Str::About).c_str()); SetDlgItemTextW(d, IDC_L1, T(Str::AboutBody).c_str()); setT(d, IDOK, Str::OK); return TRUE; }
    if (m == WM_COMMAND && (LOWORD(w) == IDOK || LOWORD(w) == IDCANCEL)) { EndDialog(d, IDOK); return TRUE; }
    return FALSE;
}

static INT_PTR CALLBACK findProc(HWND d, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_INITDIALOG) {
        SetWindowLongPtrW(d, DWLP_USER, l); SetWindowTextW(d, T(Str::FindTitle).c_str()); setT(d, IDC_L1, Str::FindLbl);
        setT(d, IDOK, Str::OK); setT(d, IDCANCEL, Str::Cancel); return TRUE;
    }
    if (m == WM_COMMAND) {
        if (LOWORD(w) == IDOK) { *(std::wstring*)GetWindowLongPtrW(d, DWLP_USER) = getText(d, IDC_NAME); EndDialog(d, IDOK); return TRUE; }
        if (LOWORD(w) == IDCANCEL) { EndDialog(d, IDCANCEL); return TRUE; }
    }
    return FALSE;
}
