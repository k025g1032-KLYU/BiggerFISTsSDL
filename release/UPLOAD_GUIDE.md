# itch.io 上傳步驟（由開發者操作）

開始前確認 `ASSET_RIGHTS.md` 的第三方音效來源及 Kokoro 系統語音替換結果，
並查看 `RELEASE_CHECKLIST.md` 的 beta.4 連結、驗收結果與公開條件。

1. 登入 itch.io，進入 Dashboard。有 BiggerFISTs 頁面就開啟該頁編輯，首次發布才使用 **Create new project**。
2. 將標題設為 **BiggerFISTs**；類型選 **Game**，內容選可下載遊戲。
   只標示已測試的 **Windows** 平台，描述清楚寫 **Public Beta**。
3. 以免費下載、可自願贊助的方式設定價格（最低價格為 0）。
4. 從 `ITCH_PAGE.md` 複製英文簡介與詳細說明。公開前，先填妥 Credits
   裡的第三方來源及系統語音替換結果，並完成 AI 語音揭露。
5. 上傳 `dist/beta.4-review/cover-630x500.png` 作為封面，並從
   `dist/beta.4-review/screenshots/` 選 3–5 張 beta.4 實際遊戲畫面。
6. 核對 ZIP 的 SHA-256 與同名 `.sha256` 檔相符，再上傳
   `dist/BiggerFISTs-beta.4-windows-x64.zip`，標記 Windows。
   ZIP 根目錄應可看到 `BiggerFISTsSDL.exe`、`.itch.toml`、`SDL3.dll`、
   `assets/`、`shaders/` 和設定檔。不要上傳 `release/` 源文件或測試執行檔。
7. 新頁面先儲存為 **Draft**，檢查頁面文字、圖片、價格、平台和下載檔。
   從頁面下載 ZIP 到新的資料夾、解壓並啟動；若安裝 itch app，
   也試一次 app 的安裝與啟動。核對封面及遊戲內新版背景相符。
8. 確認上述項目及發布權利後，再把頁面切換為 **Public**。

公開後保留這次的 ZIP 和 `SHA256SUMS.txt`，後續修正上傳新版本並在
頁面更新版本說明。若 itch.io 介面名稱與本文件略有不同，以畫面中
的相應欄位為準。

官方說明：
- https://itch.io/docs/creators/getting-started
- https://itch.io/docs/creators/pricing
- https://itch.io/docs/creators/quality-guidelines
- https://itch.io/docs/itch/integrating/platforms/windows.html
