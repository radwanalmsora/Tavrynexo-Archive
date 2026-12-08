# Tavrynexo Archive 1.0

مدير أرشيف أصلي لويندوز (Win32 + C++20) يعمل بدون إنترنت وبدون أي مكتبة خارجية.
Native Windows archive manager, C++20, fully offline, zero third-party libraries.

## Build on GitHub
1. Upload the contents of this folder to a repository (keep `.github/workflows/build.yml`).
2. Open **Actions → Build Tavrynexo Archive → Run workflow** (or just push).
3. Download `portable-exe-x64` or `portable-exe-arm64` → the exe.

## Features
- Formats: ZIP (ZipCrypto + **AES-256**), **7z** (LZMA, LZMA2, BCJ, Delta), **TAR**, **TAR.GZ** — create / add / delete / extract / test
- ZIP-only extras: repair, comment, self-extracting (SFX)
- Own Deflate/Inflate/CRC32 engine (verified against Python zipfile / unzip)
- Self-extracting (SFX) archives, Windows Defender scan (offline), Explorer context menu
- Languages: English, العربية (RTL), 中文, 日本語 (Options → Language)
- Icons: inside an archive, items use file-type icons; in the file browser `.zip` files use the Tavrynexo archive icon; the app icon is the teal/violet crate.

## Layout
- `src/zipcore.*`  portable ZIP engine
- `src/main.cpp`, `dialogs.hpp`, `winutil.hpp`  UI
- `src/i18n.hpp`   all 4 languages
- `assets/`        generated icons (PNG/ICO/BMP); regenerate with `python tools/make_icons.py`

Notes: ZIP64 (>4 GB), password-protected 7z, ZIP AES-128/192 and RAR are not supported.

## Microsoft Store
See `store/README.md`. The workflow builds x64 and ARM64 and produces `TavrynexoArchive-STORE-msixbundle` (submit this), per-arch portable exes, and a signed x64 sideload-test package.
