# 燃料費計算機

[简体中文](../readme.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · **日本語** · [한국어](README.ko.md) · [Français](README.fr.md) · [Deutsch](README.de.md) · [Español](README.es.md) · [Русский](README.ru.md)

Windows で CSV を読み込み、**燃料費の合計 ÷ 総走行距離** で 1 km あたりの平均費用を求めます。

## 使い方

1. 読み込みのたびに金額欄の通貨コードや通貨名を優先します。例えば `走行距離,金額 (USD)` は米ドルです。指定がなければ見出しの言語、見出しがなければ Windows の表示言語に従います。読み込み後は左下の **CSV** で変更できます。画面の言語を変えてもそのファイルの設定は維持されます。
2. **CSV 読込** でファイルを開くと、各行の値、平均費用、合計、件数が表示されます。**フォルダー** から元のファイルを確認できます。
3. 見出しの境界線をドラッグすると列幅を変更できます。各列の最小幅は全体の 25% です。

```csv
走行距離,金額
120.5,80.00
95.3,65.50
```

入力と表示がどちらも CNY の場合、合計は **215.8 km、145.50 CNY**、平均は **0.67 CNY/km** です。

**除外する注記** — `不正確` · `無効` · `誤り` · `取消`

画面の言語に関係なく、9 言語の見出しと注記を認識します。走行距離または金額の後に括弧で注記を付けます。補足情報と除外語が混在する場合は除外を優先します。テスト用の 7 行のうち、2 行を読み込み、4 行は無効、1 行は注記が不明確と判定します。 [テスト用 CSV](../tests/fixtures/annotations-ja.csv)

## 金額と有効数字

- 各行の金額、合計金額、1 km あたりの費用は表示通貨に応じて四捨五入します。日本円と韓国ウォンは整数（例：`12.5 → 13`）、その他の対応通貨は小数点以下 2 桁です。金額に有効数字の制限はありません。
- 各行と合計の走行距離は 100,000 km 未満なら余分な末尾のゼロを省き、元の値を保ちます。循環小数は分数で表示します。
- 100,000 km 以上の距離は有効数字 4 桁の科学表記になります。`100000 → 1.000×10⁵`、`123456 → 1.235×10⁵`。

換算と集計には丸める前の値を使います。数字は `12,345.67` のように区切ります。換算後の金額が 100 万以上なら万・億・兆で小数第 2 位まで表示し、丸めた場合は `≈1.23億` のように示します。範囲を超えると指数表記になります。元の値や CSV は変更しません。

注記内の除外語は全角・半角や大文字・小文字を区別しません。`ＩＮＶＡＬＩＤ` と `ＩnＶＡＬＩＤ` はどちらも行を除外します。

[amounts-compact.csv](../tests/fixtures/amounts-compact.csv) · [annotations-width.csv](../tests/fixtures/annotations-width.csv)

## 言語・通貨・テーマ

右上の言語は Windows に従い、未対応の場合は英語になります。距離と通貨の自動選択は既定で有効です。個別にチェックを外すと CSV の元の単位や通貨を維持します。英語以外では km で表示し、合計と単位当たりの費用も換算します（1 mi = 1.609344 km）。

**入力距離の単位**は `走行距離（マイル）,金額` などの距離列の見出しの指定を優先します。単位名、`mi`、`km` は大文字・小文字と全角・半角を区別しません。指定がない場合は見出しの言語と地域、見出しなしなら Windows の表示言語で判定します。左下の **CSV** メニューで元の単位と通貨を個別に変更できます。言語変更後も保持し、読み込みのたびに再判定します。元のファイルは変更しません。

英語の画面、英語の見出し、英語環境での見出しなしのファイルでは、Windows の国または地域に合わせます。明示した単位と通貨がそれぞれ優先されます。

NZ → NZD · km / SG → SGD · km / IN → INR · km / GB → GBP · mi / CA → CAD · km / AU → AUD · km / IE → EUR · km / HK → HKD · km / US & その他 → USD · mi

fr-CA → CAD · fr-CH / de-CH → CHF · es-MX → MXN · zh-HK → HKD · zh-MO → MOP（km）

[distance-miles-zh.csv](../tests/fixtures/distance-miles-zh.csv) · [distance-km-en.csv](../tests/fixtures/distance-km-en.csv) · [distance-implicit-en.csv](../tests/fixtures/distance-implicit-en.csv) · [distance-no-header.csv](../tests/fixtures/distance-no-header.csv) · [`mileage(km),amount(cny)`](../tests/fixtures/distance-km-cny.csv)

### ドラッグ＆ドロップと数値の確認

CSV を 1 ファイルずつウィンドウへドロップできます。`Mileage(km),金额` など異なる言語の見出しも使えます。未対応または矛盾する単位・通貨は読み込みを中止し、前のデータを保持します。セルや集計欄にカーソルを合わせると表示単位で丸める前の値を確認できます。循環小数は分数で表示します。

通常の数値には全角・半角の点やコンマ、空白、アポストロフィ、3 桁・4 桁・インド式の区切りを使えます。数式では桁区切りなしの点を使います。フィールド内に区切り文字がある場合は `"1,234.56","78,90"` と引用するか `123,45;67,89` とします。

`1,234` のような値は、後続行を含む同じ列の有効な値、もう一方の列、見出しの言語と地域の順に判定します。見出しだけなら米国英語では `1234`、フランス語では `1.234` です。

4 桁区切りの `1，2345.00` は `12345` です。小数点が点、列区切りがコンマの Excel では、この表記も `"1,2345.00"` も `12345.00` も数値として読み込めました。共有には区切りなしの `12345.00` を推奨します。

- [numbers-four-digit.csv](../tests/fixtures/numbers-four-digit.csv) · [numbers-header-en.csv](../tests/fixtures/numbers-header-en.csv) · [numbers-header-fr.csv](../tests/fixtures/numbers-header-fr.csv)
- [numbers-later.csv](../tests/fixtures/numbers-later.csv) · [numbers-columns.csv](../tests/fixtures/numbers-columns.csv) · [numbers-conflict.csv](../tests/fixtures/numbers-conflict.csv) · [numbers-unknown.csv](../tests/fixtures/numbers-unknown.csv)

Excel は地域設定に従います。全角コンマや設定と異なる小数点は文字列になることがあります。列がずれた場合は「データ → テキストまたは CSV から」で区切り文字とロケールを指定します。

**サンプルとエラー例**

- [regional-excel.csv](../tests/fixtures/regional-excel.csv) · [regional-de.csv](../tests/fixtures/regional-de.csv) · [regional-fr.csv](../tests/fixtures/regional-fr.csv) · [regional-fullwidth.csv](../tests/fixtures/regional-fullwidth.csv)
- [regional-groups.csv](../tests/fixtures/regional-groups.csv) · [regional-ambiguous.csv](../tests/fixtures/regional-ambiguous.csv) · [regional-mixed.csv](../tests/fixtures/regional-mixed.csv) · [regional-macao.csv](../tests/fixtures/regional-macao.csv)
- [hover-exact.csv](../tests/fixtures/hover-exact.csv) · [invalid-unit.csv](../tests/fixtures/invalid-unit.csv) · [invalid-currency.csv](../tests/fixtures/invalid-currency.csv) · [conflict-units.csv](../tests/fixtures/conflict-units.csv)

右下のアイコンでシステム、ライト、ダークを順に切り替えます。言語、外観、単位設定は保存されます。

### 期間・車両の別名・出力

左下の CSV メニューからプレビューを開きます。警告距離は正の整数で、初期値は 2,000 km です。通常は欠落区間を含めます。再開を選ぶと除外後の車両別の最初の有効値を起点とし、費用は含めません。欠落位置が不明な場合は中止します。

確定すると、警告値、欠落時の処理、平文の別名を Windows ユーザーごとに他のファイルでも使用します。別名を空にして確定すると削除できます。別名=統一名は全角・半角や大文字・小文字を区別せず、重複判定と計算の前に適用します。複数車両と両端を含む期間を選び、適用後にプレビューを確認します。空欄は全期間です。ファイルを替えると絞り込みが解除されます。

`2025` · `2025-Q1` · `2025-03` · `2025-03-01` · `2025-03-01..2025-03-15`

`🚗🟰CarA；ＡＢＣ－１２３＝CarA`

通常は終了日に全額を計上します。日割り推計では前回の検針日または開始日（📅▶）の翌日から終了日まで、距離と費用を配分します。同日または開始日不明の場合は終了日に全量を計上し、過去の為替レートと配分後の距離の警告には終了日を使います。

BOM 付き UTF-8 CSV には元の行、換算、レートの出典、警告、合計が含まれます。プライバシーモードではナンバー、車名、別名、元のメモと行を除きますが、日時と行番号は残ります。併用できる数値モードは対象明細のみで、単位・通貨は別列、小数点はピリオド、循環小数は有効数字約 15 桁です。

#### [年をまたぐ計算例](../tests/fixtures/share-days.csv) · km / CNY

積算モードで `2025-01` を指定します。積算値が 100 km から 500 km に増えた区間は 400 km、200 CNY です。同日にさらに 20 km、10 CNY が加わります。終了日基準では 1 月は 420 km、210 CNY です。日割りでは最初の区間の 4 分の 3 と次の区間の全量を計上し、合計は **320 km、160 CNY** です。

読み込み後に **CSV → 計算結果をCSV出力** を開きます。元の行の確認には通常版、表計算には数値版を選び、必要に応じてプライバシーモードを併用します。元の列には積算値と全額が残るため、日割りの合計には計算後の列を使います。

[days](../tests/fixtures/share-days.csv) · [filter](../tests/fixtures/share-filter.csv) · [languages](../tests/fixtures/share-languages.csv) · [leap](../tests/fixtures/share-leap.csv) · [numbers](../tests/fixtures/share-numbers.csv) · [prefs](../tests/fixtures/share-prefs.csv) · [privacy](../tests/fixtures/share-privacy.csv)

[aliases](../tests/fixtures/view-aliases.csv) · [export](../tests/fixtures/view-export.csv) · [gap](../tests/fixtures/view-gap.csv) · [languages](../tests/fixtures/view-languages.csv) · [limits](../tests/fixtures/view-limits.csv) · [period](../tests/fixtures/view-period.csv)

### 日時と単位の混在

`日時,車両,走行距離,単位,金額,通貨` · `📅🕒,🚙,🛣️,📏,💰,💱`

 `2025-01-01 08:30:00` · `2025-01-01T08:30:00+08:00` · `2025-01-01 08:30 PM`

AM/PM と午前・午後に対応します。時差付きは実際の時刻順で処理し、換算には現地の日付を使用します。積算値で時差の有無を混在させないでください。車両ごとに1日の距離が設定値以上（日付なしは行ごと）または積算値の除外時に警告します。有効な行は保持します。

km または mi と ISO 通貨コードを使います。混在時は km に統一し、同じ車両の単位を変更するときはリセットします。異なる通貨は換算後のみ合計します。左下の CSV メニューでキャッシュの日付とバイト数を確認し、更新または確認後に消去できます。更新失敗時は既存値を維持し、消去すると現在のレートに戻ります。

[cache](../tests/fixtures/time-cache.csv) · [far](../tests/fixtures/time-far.csv) · [gap](../tests/fixtures/time-gap.csv) · [iso](../tests/fixtures/time-iso.csv) · [languages](../tests/fixtures/time-languages.csv) · [swap](../tests/fixtures/time-swap.csv) · [twelve](../tests/fixtures/time-twelve.csv) · [units](../tests/fixtures/time-units.csv)

### 日付・車両・備考

`日付,時刻,車両,走行距離,金額,リセット,備考` · `📅,🕒,🚙,🛣️,💰,🔄,📝`

見出しは9言語、大小文字、全半角、一般的なアイコンに対応します。YYYY-MM-DD と HH:MM または HH:MM:SS を使います。日付が曖昧な場合は日と月の順序を選択します。積算値は車両別に日時順で処理します。はい、1、🔄 は費用を除外して新しい起点にします。車両、日時、距離、金額、リセットで重複を判定します。備考に除外語または ❌、🚫、❎ があれば行を除外します。

左下の CSV メニューで車両別の件数、距離、総額、単価を確認できます。通常は現在のレートを使います。取引日モードでは Currency API の日付、レート、取得元を Windows ユーザー別に保存し、再起動後もオフラインで利用できます。換算後は行番号、レート、取得元を確認できます。日付やレートが不足すれば全件を元通貨で表示します。再度有効にすると再試行します。

[archive](../tests/fixtures/log-archive.csv) · [clock](../tests/fixtures/log-clock.csv) · [dates](../tests/fixtures/log-dates.csv) · [fleet](../tests/fixtures/log-fleet.csv) · [invalid](../tests/fixtures/log-invalid.csv) · [languages](../tests/fixtures/log-languages.csv) · [reset](../tests/fixtures/log-reset.csv)

[fleet](../tests/fixtures/trip-fleet.csv) · [history](../tests/fixtures/trip-history.csv) · [invalid](../tests/fixtures/trip-invalid.csv) · [match](../tests/fixtures/trip-match.csv) · [mixed](../tests/fixtures/trip-mixed.csv) · [notes](../tests/fixtures/trip-notes.csv)

### 列の対応と積算走行距離

9 言語の距離と金額の見出しは順不同で、大文字・小文字、全角・半角、一般的なアイコンに対応します。認識できない追加列は無視します。見出しがなければ距離、金額の順に 2 列で入力します。複数の sep 指定は統一してください。通貨記号が曖昧な場合は確認が必要です。

左下の CSV メニューで読み込み前にプレビューし、文字コードを自動判定または選択できます。大きなファイルはバックグラウンドで処理し、キャンセルできます。距離と金額が同じ行はすべて残すか最初の行のみ残せます。

通常は区間距離を使います。積算モードでは最初の有効な値を起点として費用を除外し、以降は直前の有効値との差にその行の金額を対応させます。値は毎回増加する必要があります。

UTF-8 · UTF-16 BOM · GBK · Big5 · Shift-JIS · CP949 · Windows-1252 · Windows-1251

 `💰ＡｍＯＵＮＴ（ＣＮＹ），🚗ＭiＬＥＡＧＥ（Ｋｍ）`

[dollar](../tests/fixtures/smart-dollar.csv) · [duplicate-header](../tests/fixtures/smart-duplicate-header.csv) · [duplicates](../tests/fixtures/smart-duplicates.csv) · [extras](../tests/fixtures/smart-extras.csv) · [joined](../tests/fixtures/smart-joined.csv) · [languages](../tests/fixtures/smart-languages.csv) · [legacy-fr](../tests/fixtures/smart-legacy-fr.csv) · [legacy-ja](../tests/fixtures/smart-legacy-ja.csv) · [legacy-ko](../tests/fixtures/smart-legacy-ko.csv) · [legacy-ru](../tests/fixtures/smart-legacy-ru.csv) · [legacy-zh](../tests/fixtures/smart-legacy-zh.csv) · [odometer](../tests/fixtures/smart-odometer.csv) · [progress](../tests/fixtures/smart-progress.csv) · [reverse](../tests/fixtures/smart-reverse.csv) · [rollback](../tests/fixtures/smart-rollback.csv) · [sep-conflict](../tests/fixtures/smart-sep-conflict.csv) · [symbol](../tests/fixtures/smart-symbol.csv)

### CSV の区切りとプレビュー

最初の空行以外の行に `sep=;` を指定できます。英字の大小と英字・等号の全角半角は問いません。区切り文字自体は一致させてください。省略時は自動判定します。プレビューで「?」が付いた項目を確認してください。左下の CSV メニューでは列ごとに小数点と桁区切りを選び、元のテキストを再解析できます。キャンセルすると以前のデータが残ります。

同じ見出しは読み飛ばします。見出しの区切り文字、単位、通貨が異なる場合は読み込みを中止します。複数行のフィールドは除外し、引用符が閉じていない場合は後続行の復旧を試みます。エラーの行番号、原文、理由を 50 件ずつ表示します。

仮数に桁区切りは使いません。`1.234e3` と `1,234×10³` は 1234、`=1.234` は 1.234 です。丸めるとゼロになる正の金額は元の値を保ったまま `<0.01` または `<1` と表示します。

宣言と数式では `=`、`＝`、`﹦`、`🟰` が使えます。手元の Excel では `sep🟰;` がデータ行として扱われました。 [review-sep-emoji.csv](../tests/fixtures/review-sep-emoji.csv)

手元の Excel 16 では `sep=;`、`SEP=;`、`SeP=;` で列が分かれましたが、中国語が文字化けしました。全角文字を使うと認識に失敗する場合があります。リスト区切りがコンマの環境では宣言を省き、BOM 付き UTF-8 と半角コンマを推奨します。

- **Excel 用の例**  [review-sep-none.csv](../tests/fixtures/review-sep-none.csv)
- **読み込みテスト**  [review-scientific.csv](../tests/fixtures/review-scientific.csv) · [review-columns.csv](../tests/fixtures/review-columns.csv) · [review-repeated.csv](../tests/fixtures/review-repeated.csv) · [review-conflict.csv](../tests/fixtures/review-conflict.csv) · [review-quote.csv](../tests/fixtures/review-quote.csv) · [review-formats.csv](../tests/fixtures/review-formats.csv) · [review-errors.csv](../tests/fixtures/review-errors.csv) · [review-tiny.csv](../tests/fixtures/review-tiny.csv) · [review-multiline.csv](../tests/fixtures/review-multiline.csv)
- **Excel 互換性の比較**  [review-sep.csv](../tests/fixtures/review-sep.csv) · [review-sep-wide.csv](../tests/fixtures/review-sep-wide.csv) · [review-sep-mixed.csv](../tests/fixtures/review-sep-mixed.csv) · [review-sep-upper.csv](../tests/fixtures/review-sep-upper.csv) · [review-sep-case.csv](../tests/fixtures/review-sep-case.csv) · [review-sep-equals.csv](../tests/fixtures/review-sep-equals.csv) · [review-sep-letters.csv](../tests/fixtures/review-sep-letters.csv) · [review-sep-symbol.csv](../tests/fixtures/review-sep-symbol.csv) · [review-sep-none-semi.csv](../tests/fixtures/review-sep-none-semi.csv) · [review-sep-lower.csv](../tests/fixtures/review-sep-lower.csv)

简体中文 → CNY · 繁體中文 → TWD / HKD / MOP · English → USD / GBP / CAD / AUD / EUR / HKD / NZD / SGD / INR · 日本語 → JPY · 한국어 → KRW · Français → EUR / CAD / CHF · Deutsch → EUR / CHF · Español → EUR / MXN · Русский → RUB

入力通貨には HKD、GBP、CAD、AUD、CHF、MXN も選べます。[ExchangeRate-API](https://www.exchangerate-api.com/docs/free) の取得に失敗した場合、タイムアウト時、またはデータが無効な場合、中国本土の [npmmirror](https://npmmirror.com/) ミラーから [Currency API](https://github.com/fawazahmed0/exchange-api) のレートを取得します。各リクエストは最長 8 秒です。バックグラウンドの HTTPS 通信でブラウザーを開いたり、ファイル内容やパスを送信したりすることはありません。

オフライン時や両方の取得に失敗した場合はキャッシュを優先し、なければ 17 通貨の **2026-12-25 時点の内蔵参考レート**を使用します。下部に出典と日付を表示します。内蔵値はキャッシュに保存せず、再接続時に自動で再試行します。

## CSV の形式

1 行に走行距離（正の値）と金額（0 以上）を記載します。見出し `走行距離,金額` は省略できます。区切り文字はコンマ、セミコロン、タブ、全角コンマ、全角セミコロンのいずれかに統一します。UTF-8、BOM 付き UTF-16、GBK に対応しています。

上限は 64 MB、有効なデータ 100,000 件です。数式、分数、指数表記を使用できます。集計の精度は最大 4,096 桁です。無効な行や注記が不明確な行は飛ばして行番号を表示し、読み込みに失敗した場合は以前のデータを保持します。[詳細仕様](README.en.md#csv-reference) · [サンプル](../test.csv)

## ビルドとテスト

Visual Studio で [fuel-calc.sln](../fuel-calc.sln) を開きます。C++ デスクトップ開発、MSVC v145、C++/WinRT を含む Windows SDK が必要です。リポジトリのルートから開発者コマンドプロンプトで実行します。

```cmd
msbuild fuel-calc.sln /p:Configuration=Release /p:Platform=x64
x64\Release\fuel-calc.exe
fuel-calc\Release\CsvTests\csv_import_tests.exe
```

Debug と Release、x86 と x64 に対応しています。テスト失敗時の終了コードは 0 以外です。

## 今後の改善案（未実装）

- 同名車両の誤統合を防ぐためファイルや車両グループ別に別名を管理する。
- 個別の日時や行番号を除き、月別合計のみを出力する。
- 数値と長い識別子を別のセル型で保存できる `.xlsx` 出力に対応する。
- 開始・終了時刻がそろう場合に時間単位や分単位で配分する。
- 個人設定の初期化、読み込み、書き出しに対応する。

## ライセンス

必要に応じて自由に使用、変更、再配布できます。
