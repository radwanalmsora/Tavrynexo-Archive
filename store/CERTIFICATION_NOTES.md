# Notes for certification (paste into Partner Center > Submission options > "Notes for certification")

Tavrynexo Archive is a native Win32 (C++20) archive manager packaged with MSIX.

**Why `runFullTrust` is declared:** the app is a desktop (Win32) application that must read and write arbitrary user-selected files and folders anywhere on disk in order to create, extract, test and modify archives. This is core functionality and cannot be done from a UWP sandbox.

**How to test**
1. Launch the app. The file browser shows the user's Downloads folder.
2. Select a few files, click **Add**, choose format ZIP (try AES-256 + a password), OK. An archive is created next to the files.
3. Double-click the archive, or use **Extract To**, to extract it. Wrong passwords are rejected; the right password extracts correctly.
4. Try **Test**, **Info**, **Find**, **Wizard**. Supported formats: ZIP (ZipCrypto / AES-256), 7z, TAR, TAR.GZ.
5. **Options > Language** switches between English, Arabic (right-to-left), Chinese and Japanese (the app restarts itself).

No account, sign-in, internet connection or special hardware is required. The app contains no ads, in-app purchases or network code.
