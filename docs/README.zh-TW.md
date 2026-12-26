# 油費計算機

[简体中文](../readme.md) · **繁體中文** · [English](README.en.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [Français](README.fr.md) · [Deutsch](README.de.md) · [Español](README.es.md) · [Русский](README.ru.md)

匯入 CSV 的行駛里程與費用，以 **總費用 ÷ 總里程** 計算每公里平均費用。每一列請填寫該次行駛的距離。

## 快速開始

1. 每次成功匯入都會重新判斷原幣別。優先採用金額欄標題的幣別代碼或名稱，例如 `里程,金額（USD）` 表示美元。未標示時依標題列語言判斷，沒有標題列則依 Windows 顯示語言判斷。匯入後可在左下角 **CSV** 選單修改目前檔案的原幣別，切換介面語言會保留這項選擇。
2. 按 **匯入 CSV** 選取檔案。下方顯示平均費用、總里程、總費用和筆數。按 **開啟資料夾** 可找到來源檔案。
3. 拖曳欄位標題之間的分隔線即可調整欄寬。每欄至少佔 25%，縮放視窗會保留比例。

```csv
里程,金額
120.5,80.00
95.3,65.50
```

若原幣別與顯示幣別皆為新臺幣，合計 **215.8 公里、145.50 元**，平均 **0.67 元／公里**。

**略過標記** — `不準` · `作廢` · `錯誤` · `無效`

所有介面語言都能辨識這九種語言的標題列與備註。請在里程或金額後以括號加註。若同時有說明和無效標記，會略過整列。測試檔案共 7 筆，應匯入 2 筆，標為無效 4 筆，備註不明 1 筆。 [測試檔案](../tests/fixtures/annotations-zh-TW.csv)

## 金額與有效數字

- 單筆金額、總費用和每公里費用依顯示幣別四捨五入。日圓和韓元取整數，其他支援的幣別保留兩位小數。金額不受四位有效數字限制，例如新臺幣 `123456.785 → 12,3456.79`。
- 單筆或總里程未達 10 萬 公里時保留原值，去掉多餘的尾端零。循環小數以分數表示，例如 `=1/3 → 1/3`。
- 里程達 10 萬 公里才採用四位有效數字的科學記號，例如 `100000 → 1.000×10⁵`、`123456 → 1.235×10⁵`。

換算與加總使用未四捨五入的數值。兩筆 0.005 元各顯示為 0.01 元，合計仍為 0.01 元。中文每四位一組。換算後達 100 萬的金額以萬、億、兆縮寫，最多保留兩位小數，若有四捨五入會標示 `≈`，例如 `≈1.23億`。超出範圍則使用科學記號。顯示格式不影響原值或 CSV。

備註的略過詞不分全半形與大小寫，`ＩＮＶＡＬＩＤ` 和 `ＩnＶＡＬＩＤ` 都會略過整列。

[amounts-compact.csv](../tests/fixtures/amounts-compact.csv) · [annotations-width.csv](../tests/fixtures/annotations-width.csv)

## 語言、匯率與外觀

右上角的語言選單預設跟隨 Windows，未支援時使用英文。里程和幣別預設依語言顯示，分別取消勾選可保留 CSV 原里程單位或原幣別。其他語言預設顯示公里。每英里為 1.609344 公里，總里程與單位費用同步換算。

**原里程單位**優先依里程欄標題，例如 `里程（英里）,金額` 或 `Mileage (km),Amount`。支援單位名稱、`mi`、`km`，不分大小寫與全半形。未標示單位時依標題語言及地區判斷。沒有標題列時依 Windows 顯示語言判斷。左下角 **CSV** 選單可分別修改原里程單位與原幣別。切換語言會保留選擇，重新匯入會再次辨識，原檔不變。

英文介面、英文標題以及英文系統上的無標題資料依 Windows 國家或地區選用預設幣別和里程單位。明確標示的單位和幣別各自優先。

NZ → NZD · km / SG → SGD · km / IN → INR · km / GB → GBP · mi / CA → CAD · km / AU → AUD · km / IE → EUR · km / HK → HKD · km / US & 其他地區 → USD · mi

fr-CA → CAD · fr-CH / de-CH → CHF · es-MX → MXN · zh-HK → HKD · zh-MO → MOP（km）

[distance-miles-zh.csv](../tests/fixtures/distance-miles-zh.csv) · [distance-km-en.csv](../tests/fixtures/distance-km-en.csv) · [distance-implicit-en.csv](../tests/fixtures/distance-implicit-en.csv) · [distance-no-header.csv](../tests/fixtures/distance-no-header.csv) · [`mileage(km),amount(cny)`](../tests/fixtures/distance-km-cny.csv)

### 拖放、數字格式與精確值

可一次拖入一個 CSV 檔案。支援不同語言的欄位標題，例如 `Mileage(km),金额`。若單位或幣別不支援或有衝突，會停止匯入並保留原資料。滑鼠停留在儲存格或摘要上可查看換算後未四捨五入的數值，循環小數以分數顯示。

一般數字支援全半形小數點與逗號、空格、撇號、三位或四位分組及印度式分組。算式請使用點號小數，不加分組。欄位含分隔符時請用雙引號包住，例如 `"1,234.56","78,90"`，也可用 `123,45;67,89`。

遇到 `1,234` 這類數字時，先檢查同欄所有有效資料，再看另一欄，最後參考標題語言和地區。後續資料也會納入，略過的列不參與。只依標題時，美式英文讀成 `1234`，法文讀成 `1.234`。

四位分組的 `1，2345.00` 會讀成 `12345`。在以點作小數點、半形逗號分欄的 Excel 環境中，實測此格式、`"1,2345.00"` 和 `12345.00` 都讀成數值。跨地區交換檔案建議用不分組的 `12345.00`。

- [numbers-four-digit.csv](../tests/fixtures/numbers-four-digit.csv) · [numbers-header-en.csv](../tests/fixtures/numbers-header-en.csv) · [numbers-header-fr.csv](../tests/fixtures/numbers-header-fr.csv)
- [numbers-later.csv](../tests/fixtures/numbers-later.csv) · [numbers-columns.csv](../tests/fixtures/numbers-columns.csv) · [numbers-conflict.csv](../tests/fixtures/numbers-conflict.csv) · [numbers-unknown.csv](../tests/fixtures/numbers-unknown.csv)

Excel 依地區設定解析數字。全形逗號或與設定不同的小數點可能變成文字。若分欄錯誤，請從「資料 → 從文字/CSV」指定分隔符號和地區。

**範例與錯誤案例**

- [regional-excel.csv](../tests/fixtures/regional-excel.csv) · [regional-de.csv](../tests/fixtures/regional-de.csv) · [regional-fr.csv](../tests/fixtures/regional-fr.csv) · [regional-fullwidth.csv](../tests/fixtures/regional-fullwidth.csv)
- [regional-groups.csv](../tests/fixtures/regional-groups.csv) · [regional-ambiguous.csv](../tests/fixtures/regional-ambiguous.csv) · [regional-mixed.csv](../tests/fixtures/regional-mixed.csv) · [regional-macao.csv](../tests/fixtures/regional-macao.csv)
- [hover-exact.csv](../tests/fixtures/hover-exact.csv) · [invalid-unit.csv](../tests/fixtures/invalid-unit.csv) · [invalid-currency.csv](../tests/fixtures/invalid-currency.csv) · [conflict-units.csv](../tests/fixtures/conflict-units.csv)

點選右下角圖示可循環切換跟隨系統、日間與夜間。程式記住語言、外觀和兩項單位偏好。

### 統計期間、車輛別名與匯出

從左下角 CSV 選單開啟預覽。提醒門檻以公里計，預設 2,000，請填正整數。累計模式預設跨越斷點。重新起算時，每輛車在略過資料後的首筆有效讀數只作起點，不計費用。無法定位斷點時停止匯入。

確認匯入後，目前 Windows 使用者會跨檔案保留門檻、斷點處理方式與明文別名。清空別名並確認即可刪除對應。用分號分隔「別名=統一名稱」，支援全半形、大小寫和 🟰。先合併別名再去重、計算。勾選多輛車並填寫期間，套用後核對預覽。期間含首尾，留空不限，更換檔案時重設篩選。

`2025` · `2025-Q1` · `2025-03` · `2025-03-01` · `2025-03-01..2025-03-15`

`🚗🟰CarA；ＡＢＣ－１２３＝CarA`

預設按結束日計入整筆。按日估算時，累計讀數使用上次讀數日期，單次里程使用「開始日期」或 📅▶。不計起始日，計結束日，里程與費用按重疊天數分攤，歷史匯率仍按結束日。提醒按結束日彙總本期分攤的里程。同日或缺少起始日時整筆計入結束日。

CSV 選單匯出帶 BOM 的 UTF-8。一般報表含原始列、換算、匯率來源、提醒及彙總。隱私模式移除車牌、車名、別名、原始備註及原始列，仍保留日期、時間和列號。數值模式只列計入的明細，單位與幣別分欄，小數用點，循環小數約取 15 位有效數字。兩種模式可併用。

#### [跨年分攤範例](../tests/fixtures/share-days.csv) · km / CNY

選擇累計里程模式，統計期間填 `2025-01`。讀數從 100 增至 500 公里，跨年行程共 400 公里、200 CNY。另有同日行程 20 公里、10 CNY。預設按結束日統計，1 月合計 420 公里、210 CNY。勾選「按天估算分攤」後，首段只計 3/4，同日行程全計，合計 **320 公里、160 CNY**。

匯入後開啟 **CSV → 匯出計算結果 CSV**。核對原始列用一般報表，試算表計算用純數值模式，分享前可再選隱私模式。加總分攤結果時請使用計算後的里程與金額欄，原始欄仍是完整讀數與金額。

[days](../tests/fixtures/share-days.csv) · [filter](../tests/fixtures/share-filter.csv) · [languages](../tests/fixtures/share-languages.csv) · [leap](../tests/fixtures/share-leap.csv) · [numbers](../tests/fixtures/share-numbers.csv) · [prefs](../tests/fixtures/share-prefs.csv) · [privacy](../tests/fixtures/share-privacy.csv)

[aliases](../tests/fixtures/view-aliases.csv) · [export](../tests/fixtures/view-export.csv) · [gap](../tests/fixtures/view-gap.csv) · [languages](../tests/fixtures/view-languages.csv) · [limits](../tests/fixtures/view-limits.csv) · [period](../tests/fixtures/view-period.csv)

### 合併日期時間與混合單位

`日期時間,車輛,里程,單位,金額,幣別` · `📅🕒,🚙,🛣️,📏,💰,💱`

 `2025-01-01 08:30:00` · `2025-01-01T08:30:00+08:00` · `2025-01-01 08:30 PM`

支援 AM/PM、上午及下午。含時區時依實際時間排序，匯率仍按當地交易日期。累計模式請勿混用有時區和無時區的讀數。每車每日達設定門檻（無日期則逐列）或略過累計讀數時提醒，保留有效資料。

請用 km 或 mi 及 ISO 幣別代碼。混合里程統一換算為公里。同車改變單位時需重設。不同幣別只在換算後加總。左下角 CSV 選單可查看快取日期及位元組數、更新或確認清除。更新失敗保留舊值，清除後切回目前匯率。

[cache](../tests/fixtures/time-cache.csv) · [far](../tests/fixtures/time-far.csv) · [gap](../tests/fixtures/time-gap.csv) · [iso](../tests/fixtures/time-iso.csv) · [languages](../tests/fixtures/time-languages.csv) · [swap](../tests/fixtures/time-swap.csv) · [twelve](../tests/fixtures/time-twelve.csv) · [units](../tests/fixtures/time-units.csv)

### 日期、車輛與備註

`日期,時間,車輛,里程,金額,重設,備註` · `📅,🕒,🚙,🛣️,💰,🔄,📝`

欄名支援九種語言、大小寫、全半形及常見圖示。建議 YYYY-MM-DD 和 HH:MM 或 HH:MM:SS。日期不明時可在預覽選擇日月順序。累計模式按車輛及日期時間排序。重設欄填是、1 或 🔄 時該列僅作新起點，不計費用。去重比較車輛、日期、時間、里程、金額及重設標記。備註含排除詞或 ❌、🚫、❎ 時略過整列。

左下角 CSV 選單可查看各車筆數、里程、總費用與單位費用。預設使用目前匯率。交易日模式依 Windows 使用者儲存 Currency API 日期、匯率及來源，重啟後仍可離線使用。換算後可查逐筆匯率、原列號及來源。缺日期或匯率時整表保留原幣。重新勾選可重試。

[archive](../tests/fixtures/log-archive.csv) · [clock](../tests/fixtures/log-clock.csv) · [dates](../tests/fixtures/log-dates.csv) · [fleet](../tests/fixtures/log-fleet.csv) · [invalid](../tests/fixtures/log-invalid.csv) · [languages](../tests/fixtures/log-languages.csv) · [reset](../tests/fixtures/log-reset.csv)

[fleet](../tests/fixtures/trip-fleet.csv) · [history](../tests/fixtures/trip-history.csv) · [invalid](../tests/fixtures/trip-invalid.csv) · [match](../tests/fixtures/trip-match.csv) · [mixed](../tests/fixtures/trip-mixed.csv) · [notes](../tests/fixtures/trip-notes.csv)

### 欄位對應與累計里程

九種語言的里程和金額欄可交換順序，可混用大小寫、全半形與常見圖示。未辨識的額外欄位不納入計算。無標題時固定為里程、金額兩欄。重複的 sep 宣告須一致。幣別符號不明時請確認原幣別。

左下角 CSV 選單可在匯入前開啟預覽，自動偵測或手選編碼。大型檔案在背景解析，可取消。里程及金額相同時可全部保留或每組只留首筆。

預設使用單次里程。勾選累計里程表後，首筆有效讀數僅作起點，不計費用。後續費用對應相鄰有效讀數的差額，讀數必須嚴格遞增。

UTF-8 · UTF-16 BOM · GBK · Big5 · Shift-JIS · CP949 · Windows-1252 · Windows-1251

 `💰ＡｍＯＵＮＴ（ＣＮＹ），🚗ＭiＬＥＡＧＥ（Ｋｍ）`

[dollar](../tests/fixtures/smart-dollar.csv) · [duplicate-header](../tests/fixtures/smart-duplicate-header.csv) · [duplicates](../tests/fixtures/smart-duplicates.csv) · [extras](../tests/fixtures/smart-extras.csv) · [joined](../tests/fixtures/smart-joined.csv) · [languages](../tests/fixtures/smart-languages.csv) · [legacy-fr](../tests/fixtures/smart-legacy-fr.csv) · [legacy-ja](../tests/fixtures/smart-legacy-ja.csv) · [legacy-ko](../tests/fixtures/smart-legacy-ko.csv) · [legacy-ru](../tests/fixtures/smart-legacy-ru.csv) · [legacy-zh](../tests/fixtures/smart-legacy-zh.csv) · [odometer](../tests/fixtures/smart-odometer.csv) · [progress](../tests/fixtures/smart-progress.csv) · [reverse](../tests/fixtures/smart-reverse.csv) · [rollback](../tests/fixtures/smart-rollback.csv) · [sep-conflict](../tests/fixtures/smart-sep-conflict.csv) · [symbol](../tests/fixtures/smart-symbol.csv)

### CSV 分欄與預覽

第一個非空白列可寫 `sep=;`。字母和等號可混用全半形及大小寫，分隔符號本身必須完全相同。省略宣告會自動偵測。分欄或數字有歧義時，請在預覽中確認標有問號的選項。左下角 CSV 選單可分欄設定小數點與分組格式，重新解析匯入時的原文。取消會保留舊資料。

單位與幣別相同的重複標題會略過。標題分隔符號、單位或幣別衝突時停止匯入。跨列欄位會略過，引號未閉合時會嘗試復原後續資料。錯誤詳情列出原始列號、原文及原因，每頁 50 筆。

科學記號的尾數不分組。`1.234e3` 和 `1,234×10³` 均為 1234，`=1.234` 固定為 1.234。正數金額四捨五入為零時顯示 `<0.01` 或 `<1`，原值不變。

本程式的分隔符號宣告和算式均支援 `=`、`＝`、`﹦`、`🟰`。本機 Excel 將 `sep🟰;` 視為資料列。 [review-sep-emoji.csv](../tests/fixtures/review-sep-emoji.csv)

本機 Excel 16 實測，半形 `sep=;`、`SEP=;`、`SeP=;` 都能分欄，但中文標題可能亂碼。全形字母、等號或分隔符號可能導致辨識失敗。當地清單分隔符號為逗號時，建議使用含 BOM 的 UTF-8、半形逗號且不寫宣告。

- **Excel 建議範例**  [review-sep-none.csv](../tests/fixtures/review-sep-none.csv)
- **匯入測試**  [review-scientific.csv](../tests/fixtures/review-scientific.csv) · [review-columns.csv](../tests/fixtures/review-columns.csv) · [review-repeated.csv](../tests/fixtures/review-repeated.csv) · [review-conflict.csv](../tests/fixtures/review-conflict.csv) · [review-quote.csv](../tests/fixtures/review-quote.csv) · [review-formats.csv](../tests/fixtures/review-formats.csv) · [review-errors.csv](../tests/fixtures/review-errors.csv) · [review-tiny.csv](../tests/fixtures/review-tiny.csv) · [review-multiline.csv](../tests/fixtures/review-multiline.csv)
- **Excel 相容性對照**  [review-sep.csv](../tests/fixtures/review-sep.csv) · [review-sep-wide.csv](../tests/fixtures/review-sep-wide.csv) · [review-sep-mixed.csv](../tests/fixtures/review-sep-mixed.csv) · [review-sep-upper.csv](../tests/fixtures/review-sep-upper.csv) · [review-sep-case.csv](../tests/fixtures/review-sep-case.csv) · [review-sep-equals.csv](../tests/fixtures/review-sep-equals.csv) · [review-sep-letters.csv](../tests/fixtures/review-sep-letters.csv) · [review-sep-symbol.csv](../tests/fixtures/review-sep-symbol.csv) · [review-sep-none-semi.csv](../tests/fixtures/review-sep-none-semi.csv) · [review-sep-lower.csv](../tests/fixtures/review-sep-lower.csv)

简体中文 → CNY · 繁體中文 → TWD / HKD / MOP · English → USD / GBP / CAD / AUD / EUR / HKD / NZD / SGD / INR · 日本語 → JPY · 한국어 → KRW · Français → EUR / CAD / CHF · Deutsch → EUR / CHF · Español → EUR / MXN · Русский → RUB

原幣別也可選 HKD、GBP、CAD、AUD、CHF 和 MXN。換算時先向 [ExchangeRate-API](https://www.exchangerate-api.com/docs/free) 取得每日匯率。連線失敗、逾時或資料無效時，自動透過中國大陸的 [npmmirror](https://npmmirror.com/) 鏡像取得 [Currency API](https://github.com/fawazahmed0/exchange-api) 匯率。每次最多等候 8 秒。背景 HTTPS 請求不開啟瀏覽器，也不傳送檔案路徑或內容。

離線或兩個來源皆失敗時優先使用快取，若無快取則使用涵蓋 17 種幣別的 **2026-12-25 內建參考匯率**。下方顯示來源與日期。內建匯率不寫入快取，恢復連線後自動重試。

## CSV 格式與限制

無標題時每列兩欄，里程須大於零，金額不得為負。可省略標題列 `里程,金額`。分隔符號可選逗號、分號、定位字元、全形逗號或全形分號，整份檔案須一致。支援 UTF-8、含 BOM 的 UTF-16 和 GBK。

檔案上限 64 MB，最多 10 萬 筆有效資料。可輸入算式、分數及科學記號。加總計算的精度上限為 4096 位。格式錯誤、標為無效或備註不明確的列會略過並列出行號。匯入失敗時保留先前資料。參閱[詳細規則](README.en.md#csv-reference)與[範例](../test.csv)。

## 建置與測試

使用 Visual Studio 開啟 [fuel-calc.sln](../fuel-calc.sln)。請安裝 C++ 桌面開發工具、MSVC v145 和含 C++/WinRT 的 Windows SDK。在存放庫根目錄使用 Visual Studio 開發人員命令提示字元執行以下命令。

```cmd
msbuild fuel-calc.sln /p:Configuration=Release /p:Platform=x64
x64\Release\fuel-calc.exe
fuel-calc\Release\CsvTests\csv_import_tests.exe
```

支援 Debug、Release 及 x86、x64。測試失敗時傳回非零結束代碼。

## 後續改進方向（尚未實作）

- 依檔案或車隊分別儲存別名，避免同名車輛誤合併。
- 提供僅含月度彙總的隱私匯出，移除逐筆時間與列號。
- 支援原生 `.xlsx` 匯出，區分數值與長編號，減少地區格式差異造成的誤讀。
- 起訖時間齊全時，允許按小時或分鐘分攤。
- 支援還原預設值及匯入、匯出個人偏好。

## 授權

可依需求使用、修改和散布本程式。
