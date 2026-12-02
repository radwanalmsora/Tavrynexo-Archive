# Tavrynexo Archive 1.0

مدير أرشيف أصلي لويندوز (Win32 + C++20) يعمل بدون إنترنت وبدون أي مكتبة خارجية.
Native Windows archive manager, C++20, fully offline, zero third-party libraries.

## Build on GitHub
1. Upload the contents of this folder to a repository (keep `.github/workflows/build.yml`).
2. Open **Actions → Build Tavrynexo Archive → Run workflow** (or just push).
3. Download the artifact **TavrynexoArchive-windows-x64** → `TavrynexoArchive.exe`.

## Features
- ZIP: create, add to existing, delete, extract, test, repair, comment, ZipCrypto password
- Own Deflate/Inflate/CRC32 engine (verified against Python zipfile / unzip)
- Self-extracting (SFX) archives, Windows Defender scan (offline), Explorer context menu
- Languages: English, العربية (RTL), 中文, 日本語 (Options → Language)
- Icons: inside an archive, items use file-type icons; in the file browser `.zip` files use the Tavrynexo archive icon; the app icon is the teal/violet crate.

## Layout
- `src/zipcore.*`  portable ZIP engine
- `src/main.cpp`, `dialogs.hpp`, `winutil.hpp`  UI
- `src/i18n.hpp`   all 4 languages
- `assets/`        generated icons (PNG/ICO/BMP); regenerate with `python tools/make_icons.py`

Notes: ZIP64 (>4 GB) and RAR creation are not supported (RAR is proprietary).
