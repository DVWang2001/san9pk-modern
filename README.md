<div align="center">

# 三國志9 PK 現代化補丁

[![下載](https://img.shields.io/github/v/release/DVWang2001/san9pk-modern?label=%E4%B8%8B%E8%BC%89&color=2ea44f)](https://github.com/DVWang2001/san9pk-modern/releases/latest)
![遊戲版本](https://img.shields.io/badge/Steam%20%E7%89%88-1.2.0.0-1b2838?logo=steam)
[![授權](https://img.shields.io/github/license/DVWang2001/san9pk-modern?label=%E6%8E%88%E6%AC%8A)](LICENSE)

[**下載最新版**](https://github.com/DVWang2001/san9pk-modern/releases/latest) ・ [安裝](#安裝) ・ [功能](#功能) ・ [常見問題](#常見問題) ・ [更新日誌](CHANGELOG.md)

<img src="docs/multi-pick.jpg" width="800" alt="登庸的執行武將清單：可以勾選多人，軍師說會成功的六位排在最前面名字以藍字顯示">

<sub>登庸時一次勾選多人。名字是藍色的，就是軍師說會成功的武將，後面才是其他人。</sub>

</div>

## 裝了以後差在哪

| 原本 | 裝了補丁 |
|---|---|
| 一道指令只能派一個人，想派五個人就要重複五次 | 一次勾選多人，一起出發 |
| 要一個一個點開，才知道軍師覺得會不會成功 | 會成功的排最前面，名字變成藍色 |
| 每回合都要等動畫、訊息和音樂淡出 | 按 F10 加快，最高 16 倍 |
| 讀同一個存檔，每次都要等約 2.5 秒 | 第二次起約 0.1 秒 |
| 1024×768 的小視窗 | 放大到整個螢幕 |

## 安裝

需要 **Steam 版、繁體中文、1.2.0.0**。第一次使用前，請先備份存檔。

1. 關閉遊戲，[下載最新版的 zip](https://github.com/DVWang2001/san9pk-modern/releases/latest)，解壓縮到任何地方。
2. 執行 **`install.bat`**。它會自動找到遊戲、檢查版本，並備份原本的檔案。
3. 從 Steam 開啟遊戲。

更新時重複同樣的步驟。不想用了，執行 `uninstall.bat` 就會恢復原狀。

<details>
<summary>想自己手動安裝</summary>

1. 到遊戲資料夾（`...\steamapps\common\San9WPK`），把 `MyDoc.dll` 改名為 `MyDoc_orig.dll`。
2. 把 zip 裡 `patch` 資料夾的 `MyDoc.dll` 複製進去。

移除時刪掉補丁的 `MyDoc.dll`，再把 `MyDoc_orig.dll` 改回 `MyDoc.dll`。

</details>

## 功能

### 一次派多人

適用於這些指令：

- **人材**：登庸、探索
- **計略**：離間、燒夷、奪取、流言、偽報、擾亂、激勵、救援
- **外交**：贈與、請求、勸降（贈與是每人各送一份同額的禮物）

一次派多人時只有第一位會說話，不用一直點掉重複的對話。

### 軍師說可以的排最前面

武將、地域、設施、部隊和勢力的清單都適用，交還俘虜也有。登庸時選好對象，還會自動帶出軍師說可以、而且政治最高的人。

> [!NOTE]
> 軍師說可以，不代表一定成功。遊戲在下令時先預估一次，武將到場後會再重新判定。

### 快進

<img src="docs/fast-forward.jpg" width="640" alt="回合進行中，畫面左上角顯示快進 ×4">

**F10** 加快、**F9** 減慢，可以選 ×1、2、3、4、6、8、12、16，預設 ×4。回合、單挑、戰法特寫和音樂淡出都會加速。

| 測試項目 | ×1 | ×4 | ×16 |
|---|---:|---:|---:|
| 一場單挑（含 3 句喊話） | 23.9 秒 | 7.0 秒 | 2.5 秒 |

一般訊息最多停 2 秒就自己關掉，回合中的訊息會跟著倍率縮短。需要你選選項的視窗一定會等你。

### 其他

- **全螢幕**：用 AMD FSR 1.0 把畫面放大到整個螢幕。
- **快速重讀**：同一格存檔讀第二次起，略過側邊欄動畫、音樂淡出和「請下令」訊息。
- **全事件**：右上角「情報」選單的「全寶物」下面多了一項，列出 50 個事件，包含條件到了自動發生的，和派武將探索才會遇到的。可以看到每個事件現在能不能觸發、哪個勢力可以觸發、在哪些地方。點一列會寫出發生條件和發生率，再按「看選項與結果」可以看每個選項成功或失敗的效果；要派誰由你決定，不會推薦武將。
- **探索事件會說明好處**：遇到祭祀時，視窗直接寫出這位武將的能力會加多少、會習得哪一種兵法、五種兵法的習得順序，以及下次該帶哪件寶物去哪裡、寶物在誰手上。遇到兵法訓練時，寫出熟練度會從多少升到多少。
- **修正遊戲原本的錯誤**：左慈討回天書時，「允諾」和「拒絕」的效果原本相反，已經對調；驅逐賊匪時「以金錢懷柔」會照畫面寫的金額扣錢（原本一律扣 800）；懲治惡人和為民除妖的「智力解決」其實看政治，改名為「政治解決」。
- **看得到隱藏數值**：武將清單多一個「隱藏」分頁，列出情義、野心、親密、忠誠警戒線、叛離機率和壽限。
- **兵法連鎖機率**：出征選將時，直接看到各武將和已選武將的連鎖機率，特殊搭檔用金色標示。
- **標出精通的兵法**：武將精通的那一系，熟練數字會變成金色粗體，武將清單的各系分頁和武將情報的「兵法」頁都看得到。精通的系熟練度升得比較快，遊戲原本只在編輯武將時才顯示。
- **顯示相性**：武將情報的標題，以及所有武將清單的「能力」分頁，以及出征選將的「出征」分頁，都在姓名後一欄，點標題可以排序。

## 關閉部分功能

在遊戲資料夾放一個同名的空檔案，再重新開啟遊戲：

| 檔名 | 關閉的功能 |
|---|---|
| `no_1080.on` | 全螢幕放大 |
| `no_speed.on` | 快進、快速重讀 |
| `no_hdr.on` | 武將清單的相性欄、精通的金色數字、「隱藏」分頁和連鎖欄 |
| `no_hidden.on` | 只關閉武將清單的「隱藏」分頁 |
| `no_event.on` | 情報選單的「全事件」 |

## 常見問題

**會改到我的存檔或遊戲檔案嗎？**
安裝時只會換掉 `MyDoc.dll`，原檔備份成 `MyDoc_orig.dll`。補丁不會自己修改存檔，移除後存檔可以照常使用。

**Windows 或防毒軟體跳出警告？**
這個補丁沒有數位簽章，又會在執行時修改遊戲的程式，所以可能被警告。原始碼全部在這裡，不放心可以[自己編譯](#編譯與測試)。

**可以和「優化伴侶」等其他補丁一起用嗎？**
不行，請先移除其他補丁。

**為什麼有些清單沒有變色？**
請求的第一個對象要先選好目標設施，軍師才能判斷。開墾、商業這類內政指令，遊戲本來就沒有軍師判斷。

**訊息或單挑快到看不清楚？**
按 F9 降低倍率，正在顯示的訊息也會立刻變慢。

**有多人版的「交涉」嗎？**
目前沒有。另外，「總括選擇」會連君主一起選，出發前請留意。

遇到問題請[回報](https://github.com/DVWang2001/san9pk-modern/issues)，並附上遊戲資料夾裡的 `san9patch.log`。

## 給開發者

<details>
<summary>運作原理</summary>

遊戲啟動時會載入 `MyDoc.dll`，它只提供一個取得「我的文件」路徑的函式。補丁是它的代理 DLL：把原函式轉給 `MyDoc_orig.dll`，等遊戲視窗出現後再修改記憶體中的程式。

- **多選**：攔截各指令選擇執行武將的地方，改用遊戲自己的多選清單。多出來的指令透過遊戲的指令佇列依序建立。
- **軍師判斷**：建立暫時的指令物件，呼叫遊戲自己的判斷函式，不顯示訊息。
- **變色**：在名字前後加上遊戲文字本來就支援的顏色代碼。
- **快進**：回合、單挑和戰法特寫期間，讓 `timeGetTime` / `GetTickCount` 回傳加速的時間；不看時鐘的固定等待則依倍率縮短。

所有位址都寫死在 `src/patch.c`，只對應 1.2.0.0。

</details>

### 編譯與測試

需要 32 位元 MinGW gcc，以及含有 `d3d11.h` 的 mingw-w64 標頭檔。`build.bat` 預設使用 `C:\MinGW` 和 Strawberry Perl 附的標頭檔，路徑不同請自行修改。

```
build.bat                                                        編譯出 MyDoc.dll
python dist/pack.py v1.0.0                                       打包成 zip
python tests/take_snapshot.py                                    產生測試用的快照（會啟動遊戲）
powershell -ExecutionPolicy Bypass -File tests/run_tests.ps1     離線測試，約 10 秒
powershell -ExecutionPolicy Bypass -File tests/coverage.ps1 -List  覆蓋率
```

離線測試共 2159 項，涵蓋 `src/patch.c` 的每一行。細節見 [tests/README.md](tests/README.md)。

## English

Unofficial patch for the Steam version of *Romance of the Three Kingdoms IX with Power Up Kit* (1.2.0.0, Traditional Chinese). Send several officers with one command, see the officers your advisor approves first and in blue, fast-forward turns up to 16x (F10 / F9), and play full screen. Download the zip from [Releases](https://github.com/DVWang2001/san9pk-modern/releases/latest) and run `install.bat`.

## 授權與聲明

補丁採用 [MIT 授權](LICENSE)。`src/fsr/` 裡的 `ffx_a.h` 和 `ffx_fsr1.h` 是 AMD FidelityFX Super Resolution 1.0，同為 MIT 授權。

這是非官方作品，與 KOEI TECMO 無關。三國志是其商標，截圖中的遊戲畫面屬於原權利人。本倉庫不含遊戲檔案或存檔，使用風險自負。
