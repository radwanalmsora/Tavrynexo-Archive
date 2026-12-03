# Microsoft Store package (MSIX)

Identity used (already in `AppxManifest.xml`):
| Field | Value |
|---|---|
| Package/Identity/Name | `RadwanAlmsora.TavrynexoArchive` |
| Package/Identity/Publisher | `CN=DB86E487-92CC-4FB9-BDBC-F161416E3A4E` |
| PublisherDisplayName | `Radwan Almsora` |
| Package Family Name | `RadwanAlmsora.TavrynexoArchive_ys76xt3sgtetj` |
| Store ID | `9NHFJQ9B6F37` |

## Steps
1. Push to GitHub → Actions → open the latest run → download artifact **TavrynexoArchive-STORE-msix**.
2. Partner Center → your app → **Start your submission → Packages** → upload the `.msix` (it is intentionally unsigned; the Store signs it).
3. **Store listings** → add language(s) and paste text from `listing/LISTING.md`. Upload from `listing/images/`: `app_icon_300x300.png` (logo), `box_art_1080x1080.png`, `poster_720x1080.png`.
4. **Screenshots (required, min. 1366×768)**: take them yourself from the running app (e.g. Win+Shift+S) – I cannot produce real screenshots of a Windows window.
5. **Properties**: Category *Utilities & tools → File managers*. **Age rating**: answer the IARC questionnaire "No" everywhere.
6. **Privacy policy URL**: not mandatory (the app collects nothing), but you can host `PRIVACY_POLICY.md` (e.g. GitHub Pages / a gist) and paste its link.
7. **Submission options → Notes for certification**: paste `CERTIFICATION_NOTES.md` (explains the `runFullTrust` capability).
8. Version rule: every new upload needs a higher version – the workflow uses `1.1.<run number>.0` automatically.

## Test locally before submitting (optional)
Artifact **TavrynexoArchive-sideload-test** is signed with a throw-away certificate: install the `.cer` into *Local Machine → Trusted People*, then double-click the `.msix`.

## Notes
- In the Store build the "Explorer integration" menu items are greyed out (registry writes are virtualised inside MSIX). File-type association (.zip/.7z/.tar/.tgz) is declared in the manifest instead; Windows lets the user pick the app via *Open with*.
- Tile images are in `Assets/` (regenerate with `python tools/make_store_assets.py`).
