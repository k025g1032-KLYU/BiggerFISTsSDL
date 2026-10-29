# 波次設定與 EncounterEditor

Day1、Day2 的波次分別存放在 `config/day1-encounter.cfg` 和
`config/day2-encounter.cfg`。每個 `wave` 到 `endwave` 是一波，`spawn` 是一組
敵人的總數、首批數量與出生區域。可新增、刪除及重新排序波次；同一敵種也可
在不同區域有多個 `spawn` 群組。Boss、教學與練習場不使用這兩個檔案。

```text
# wave id maxTotal maxMissile maxBomber maxCharge first periodic respawn interWave waitProjectiles
wave example 2 2 0 0 0.25 0.0 3.0 2.0 1
initialInterval 0.55
spawn MissileUnit 3 1 0
spawn MissileUnit 3 1 4
endwave
```

- `maxTotal` 是同場敵人總上限；接下來三個數字是各敵種上限。
- `first` 是這波第一名敵人進場前的秒數，`initialInterval` 是首批敵人之間的秒數。
- `periodic` 大於零才會定時補生；設成 `0` 仍會在敵人被擊倒後，經過 `respawn` 秒補生。
- `interWave` 是這波完成後到下一波的秒數；`waitProjectiles` 的 `1` 表示等敵方投射物消失後才開始過波。
- 每筆 `spawn` 的格式是 `spawn 敵種 總數 首批數量 區域`。區域為 `0`（最左）到 `4`（最右），實際位置在各區內隨機選取。區域的世界邊界由 `enemy-combat.cfg` 決定。
- 舊檔可以省略 `initialInterval`，此時沿用原版的 `0.55` 秒。

## 使用編輯器

在 Visual Studio 建置 `EncounterEditor`，執行與 `BiggerFISTsSDL.exe` 同資料夾的
`EncounterEditor.exe`。它預設開啟專案 `config` 目錄；也可按 **Open folder**
選擇包含兩個 encounter 檔的資料夾。

先選 Day 1／Day 2，再選波次及生成群組。修改欄位後可按 **Apply wave** 或
**Apply group**；切換項目、按 **Validate**、**Save** 或 **Test preview** 時也會先套用
目前欄位。波次與群組都能增刪和排序。底部五欄示意圖會標出選中群組的區域。
星號表示該天有未儲存的修改。**Save** 只儲存目前選取的那一天，不會自動改寫另一個檔案。

**Test preview** 以目前資料夾啟動對應的 Day1／Day2 戰鬥預覽。如果有未儲存
修改，會先詢問是否儲存。編輯器與遊戲共用讀取及驗證程式；設定錯誤時不覆蓋
原檔。遊戲在進入關卡，以及按 R 重設或失敗後重新開始時重新讀檔；進行中的
波次不會因磁碟檔案改變而突然切換。

若要自行啟動預覽，可使用：

```powershell
& '.\build\Debug\BiggerFISTsSDL.exe' --battle-preview=day1 --encounter-dir='G:\class\GameCreator\EX\robot game 3D 001\BiggerFISTsSDL\config'
```

沒有指定 `--encounter-dir` 時，遊戲仍讀取執行檔旁的設定。CMake 建置時會把
專案 `config` 複製到該處；編輯器的 **Test preview** 直接指定專案設定目錄，
所以調整波次不需要重建遊戲。正式發布時請把要使用的 `.cfg` 放在執行檔旁。
