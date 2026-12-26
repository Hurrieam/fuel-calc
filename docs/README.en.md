# Fuel Consumption Calculator

[简体中文](../readme.md) · [繁體中文](README.zh-TW.md) · **English** · [日本語](README.ja.md) · [한국어](README.ko.md) · [Français](README.fr.md) · [Deutsch](README.de.md) · [Español](README.es.md) · [Русский](README.ru.md)

A Windows desktop app that computes **fuel cost per mile or kilometre** from a CSV. The average is total cost divided by total distance. Each trip contributes in proportion to its distance.

## Quick start

1. Each import checks the currency code or name in the amount heading first. For example, `Mileage,Amount (EUR)` means euros. Otherwise the header language sets the source currency. Without a header, the app uses the Windows display language. Override the currency for the current file in the bottom-left **CSV** menu after import. Changing the UI language keeps your choice.
2. Choose **Import CSV**. The table shows each trip. The summary shows cost per mile or kilometre, total distance, total cost and the number of records.
3. Use **Open folder** to locate the source file. Drag the header divider to resize the columns. Each keeps at least 25% of the width.

```csv
Mileage,Amount
120.5,80.00
95.3,65.50
```

With English and the US region, this header means miles and USD. The two rows give **215.8 mi**, **145.50 USD** and **0.67 USD/mi**. For distances recorded in kilometres, use `Mileage (km),Amount` or choose **Kilometres (km)** in the CSV menu. The same values then display as **134.092 mi** and **1.09 USD/mi**.

**Skip markers** — `inaccurate` · `void` · `error` · `invalid`

All nine header and note languages work with any UI language. Put notes in parentheses after either number. A skip marker overrides an informational note. The test file has seven data rows. Two are imported, four are marked invalid and one has an unclear note. [Test CSV](../tests/fixtures/annotations-en.csv)

## Display and rounding

| Value | Display rule | Example |
| --- | --- | --- |
| Row cost, total cost and cost per distance unit | Round half up to whole JPY or KRW, or to two decimal places for the other supported currencies. No significant-digit limit applies to money. | `123456.785` → `123,456.79 CNY`, `12.5` → `13 JPY` |
| Trip or total distance below 100,000 displayed units | For unchanged units, preserve the numeric value and omit redundant trailing zeros. Recurring decimals use exact fractions. Conversions from km to miles normally use up to three decimals. | `99999.98765` → `99,999.98765`, `=1/3` → `1/3` |
| Trip or total distance of 100,000 displayed units or more | Scientific notation with four significant digits. Compare the unrounded distance with the threshold. | `100000` → `1.000×10⁵`, `123456` → `1.235×10⁵` |

Conversion and aggregation use unrounded values. Two costs of `0.005` CNY each display as `0.01` but together total `0.01`, since the app adds the original values first. English normally groups digits in threes. In India, the rightmost three digits form a group followed by pairs to the left, as in `12,34,567.89`. From one million after conversion, amounts use M, B or T with up to two decimals. `≈` marks rounding, as in `123456789.12 → ≈123.46M`. Larger values beyond these units use scientific notation. Formatting leaves stored values and files unchanged.

Skip words in notes ignore case and character width. Both `ＩＮＶＡＬＩＤ` and `ＩnＶＡＬＩＤ` skip the row.

[amounts-compact.csv](../tests/fixtures/amounts-compact.csv) · [annotations-width.csv](../tests/fixtures/annotations-width.csv)

## Language, currency and appearance

The top-right language menu follows Windows by default and falls back to English. **Use local distance units** and **Use local currency** are independently checked by default. Uncheck either to retain the CSV distance unit or currency. Non-English languages use kilometres. Trips, totals and cost per unit use 1 mi = 1.609344 km.

**Source distance** uses the unit in the distance column heading when specified. `mileage(km),amount(cny)` means kilometres and CNY. `里程（英里）,金额` means miles and CNY. Unit names, `km` and `mi` accept mixed case and character widths. Missing units follow the header language and region. Without a header, the Windows display language decides. Override the source unit and currency separately in the bottom-left **CSV** menu. Language changes keep the overrides. Each import detects them anew without editing the file.

For the English UI, English headers and headerless files on English systems, Windows Country or region sets the defaults below. Explicit units and currencies independently override these defaults.

NZ → NZD · km / SG → SGD · km / IN → INR · km / GB → GBP · mi / CA → CAD · km / AU → AUD · km / IE → EUR · km / HK → HKD · km / US & other regions → USD · mi

fr-CA → CAD · fr-CH / de-CH → CHF · es-MX → MXN · zh-HK → HKD · zh-MO → MOP（km）

[distance-miles-zh.csv](../tests/fixtures/distance-miles-zh.csv) · [distance-km-en.csv](../tests/fixtures/distance-km-en.csv) · [distance-implicit-en.csv](../tests/fixtures/distance-implicit-en.csv) · [distance-no-header.csv](../tests/fixtures/distance-no-header.csv) · [`mileage(km),amount(cny)`](../tests/fixtures/distance-km-cny.csv)

### Drag and drop, numbers and exact values

Drop one CSV file onto the window. The two headings may use different languages, as in `Mileage(km),金额`. Unknown or conflicting units or currencies stop the import and preserve existing data. Hover over a cell or the summary for unrounded values in the selected units. Recurring decimals appear as exact fractions.

Plain numbers accept decimal points or commas in either character width, spaces, apostrophes, three- or four-digit groups and Indian grouping. Use ungrouped decimal points in expressions. Quote fields containing the delimiter, as in `"1,234.56","78,90"`, or use `123,45;67,89`.

For ambiguous values like `1,234`, the app checks all valid rows in the same column, then the other column, then the header language and region. Later rows count and skipped rows do not. With only the header as evidence, US English gives `1234` and French gives `1.234`.

Four-digit grouping `1，2345.00` reads as `12345`. In Excel with a decimal point and comma list separator, that form, `"1,2345.00"` and `12345.00` all opened as numbers in our test. Prefer ungrouped `12345.00` for interchange.

- [numbers-four-digit.csv](../tests/fixtures/numbers-four-digit.csv) · [numbers-header-en.csv](../tests/fixtures/numbers-header-en.csv) · [numbers-header-fr.csv](../tests/fixtures/numbers-header-fr.csv)
- [numbers-later.csv](../tests/fixtures/numbers-later.csv) · [numbers-columns.csv](../tests/fixtures/numbers-columns.csv) · [numbers-conflict.csv](../tests/fixtures/numbers-conflict.csv) · [numbers-unknown.csv](../tests/fixtures/numbers-unknown.csv)

Excel uses regional settings when opening CSV files. For a decimal point and comma list separator, use `123.45,67.89` with UTF-8 BOM. Full-width commas and quoted decimal commas may produce text. If columns split incorrectly, use Data → From Text/CSV and specify the delimiter and locale.

**Examples and rejection tests**

- [regional-excel.csv](../tests/fixtures/regional-excel.csv) · [regional-de.csv](../tests/fixtures/regional-de.csv) · [regional-fr.csv](../tests/fixtures/regional-fr.csv) · [regional-fullwidth.csv](../tests/fixtures/regional-fullwidth.csv)
- [regional-groups.csv](../tests/fixtures/regional-groups.csv) · [regional-ambiguous.csv](../tests/fixtures/regional-ambiguous.csv) · [regional-mixed.csv](../tests/fixtures/regional-mixed.csv) · [regional-macao.csv](../tests/fixtures/regional-macao.csv)
- [hover-exact.csv](../tests/fixtures/hover-exact.csv) · [invalid-unit.csv](../tests/fixtures/invalid-unit.csv) · [invalid-currency.csv](../tests/fixtures/invalid-currency.csv) · [conflict-units.csv](../tests/fixtures/conflict-units.csv)

Click the bottom-right icon to cycle through system, light and dark modes. Language, theme and both unit settings are saved.

### Periods, vehicle aliases and export

Open CSV formats and preview at bottom left. Set a positive whole-number alert threshold in km, default 2,000. Odometer mode bridges gaps by default. Restarting uses each vehicle’s first valid reading after a skipped row as a new baseline without its cost. Unlocatable gaps stop import.

On confirmation, Windows saves the threshold, gap rule and plain-text aliases for this account across files. Clear the alias field and confirm to remove mappings. Alias=name pairs are applied before deduplication and calculation, ignoring case and character width. Select multiple vehicles and an inclusive period, then apply and check the preview. Blank means all dates. Filters reset on file change.

`2025` · `2025-Q1` · `2025-03` · `2025-03-01` · `2025-03-01..2025-03-15`

`🚗🟰CarA；ＡＢＣ－１２３＝CarA`

By default the end date gets the whole trip. Daily estimates divide distance and cost over the days after the previous reading or Start date (📅▶) through the end date. Same-day trips and missing starts count entirely on the end date. Historical rates use the end date. Warnings group the allocated distances by end date.

CSV exports use UTF-8 with BOM. Standard reports include raw rows, conversions, rate sources, warnings and totals. Privacy mode removes plates, vehicle names, aliases, original notes and raw rows. Dates, times and row numbers remain visible. Numeric mode lists only included records with separate units and currencies, a decimal point and about 15 significant digits for repeating decimals. Both modes can be combined.

#### [Example across two years](../tests/fixtures/share-days.csv) · km / CNY

Choose odometer mode and enter `2025-01`. The reading rises from 100 to 500 km (400 km, 200 CNY). A second trip that day adds 20 km and 10 CNY. The default end-date rule gives January 420 km and 210 CNY. **Estimate by day** counts three quarters of the first trip and all of the second, giving **320 km and 160 CNY**.

After import, open **CSV → Export results as CSV**. Choose the standard report to check original rows or numeric mode for spreadsheets. Add privacy mode before sharing. Sum the calculated columns for allocated totals. The source columns retain the full readings and amounts.

[days](../tests/fixtures/share-days.csv) · [filter](../tests/fixtures/share-filter.csv) · [languages](../tests/fixtures/share-languages.csv) · [leap](../tests/fixtures/share-leap.csv) · [numbers](../tests/fixtures/share-numbers.csv) · [prefs](../tests/fixtures/share-prefs.csv) · [privacy](../tests/fixtures/share-privacy.csv)

[aliases](../tests/fixtures/view-aliases.csv) · [export](../tests/fixtures/view-export.csv) · [gap](../tests/fixtures/view-gap.csv) · [languages](../tests/fixtures/view-languages.csv) · [limits](../tests/fixtures/view-limits.csv) · [period](../tests/fixtures/view-period.csv)

### Combined timestamps and mixed units

`DateTime,Vehicle,Mileage,Unit,Amount,Currency` · `📅🕒,🚙,🛣️,📏,💰,💱`

 `2025-01-01 08:30:00` · `2025-01-01T08:30:00+08:00` · `2025-01-01 08:30 PM`

Use AM/PM or localized equivalents. Zoned readings sort by instant but retain the local transaction date for rates. Do not mix zoned and unzoned odometer readings. Warnings flag distances at or above the configured threshold per vehicle per day (per row without dates) and skipped odometer rows that may omit costs. Valid records are retained.

Use km or mi and ISO currency codes. Mixed distances are normalized to km before display conversion. Reset the odometer when changing a vehicle’s unit. Different currencies are summed only after conversion. The bottom-left CSV menu lists cached dates and data bytes, refreshes rates or clears them after confirmation. Failed updates keep old rates. Clearing switches to current rates.

[cache](../tests/fixtures/time-cache.csv) · [far](../tests/fixtures/time-far.csv) · [gap](../tests/fixtures/time-gap.csv) · [iso](../tests/fixtures/time-iso.csv) · [languages](../tests/fixtures/time-languages.csv) · [swap](../tests/fixtures/time-swap.csv) · [twelve](../tests/fixtures/time-twelve.csv) · [units](../tests/fixtures/time-units.csv)

### Dates, vehicles and notes

`Date,Time,Vehicle,Mileage,Amount,Reset,Notes` · `📅,🕒,🚙,🛣️,💰,🔄,📝`

Headings accept nine languages, mixed case, widths and common icons. Use YYYY-MM-DD and HH:MM or HH:MM:SS. Choose day or month first in preview for ambiguous dates. Odometer readings are ordered by date and time per vehicle. Ties retain file order. Yes, 1 or 🔄 starts a new baseline for that vehicle and excludes that row’s cost. Duplicate checks compare vehicle, date, time, distance, amount and reset flag. Skip words or ❌, 🚫, ❎ in notes exclude a row.

The bottom-left CSV menu shows count, distance, total cost and cost per unit by vehicle. Current rates are the default. Transaction-date mode requests daily Currency API tables and stores the date, rates and source per Windows user for offline reuse after restart. After conversion, inspect each rate, original line and source. Missing dates or rates keep the whole table in its original currency. Toggle the option to retry.

[archive](../tests/fixtures/log-archive.csv) · [clock](../tests/fixtures/log-clock.csv) · [dates](../tests/fixtures/log-dates.csv) · [fleet](../tests/fixtures/log-fleet.csv) · [invalid](../tests/fixtures/log-invalid.csv) · [languages](../tests/fixtures/log-languages.csv) · [reset](../tests/fixtures/log-reset.csv)

[fleet](../tests/fixtures/trip-fleet.csv) · [history](../tests/fixtures/trip-history.csv) · [invalid](../tests/fixtures/trip-invalid.csv) · [match](../tests/fixtures/trip-match.csv) · [mixed](../tests/fixtures/trip-mixed.csv) · [notes](../tests/fixtures/trip-notes.csv)

### Column mapping and odometer readings

Distance and cost headings in all nine languages can appear in either order, with mixed case, character widths and common icons. Unrecognized extra columns are ignored. Without a header, supply exactly two columns in distance, cost order. Repeated sep declarations must agree. Confirm ambiguous currency symbols in preview.

Open the bottom-left CSV menu to preview before importing and detect or select the encoding. Large files run in the background with a cancel button. Matching distance and cost pairs show their line numbers. Keep all or only the first per pair.

Trip distance is the default. In odometer mode the first valid reading sets the baseline and its cost is excluded. Each later cost applies to the increase since the previous valid reading. Readings must strictly increase. Check skipped rows for missing costs.

UTF-8 · UTF-16 BOM · GBK · Big5 · Shift-JIS · CP949 · Windows-1252 · Windows-1251

 `💰ＡｍＯＵＮＴ（ＣＮＹ），🚗ＭiＬＥＡＧＥ（Ｋｍ）`

[dollar](../tests/fixtures/smart-dollar.csv) · [duplicate-header](../tests/fixtures/smart-duplicate-header.csv) · [duplicates](../tests/fixtures/smart-duplicates.csv) · [extras](../tests/fixtures/smart-extras.csv) · [joined](../tests/fixtures/smart-joined.csv) · [languages](../tests/fixtures/smart-languages.csv) · [legacy-fr](../tests/fixtures/smart-legacy-fr.csv) · [legacy-ja](../tests/fixtures/smart-legacy-ja.csv) · [legacy-ko](../tests/fixtures/smart-legacy-ko.csv) · [legacy-ru](../tests/fixtures/smart-legacy-ru.csv) · [legacy-zh](../tests/fixtures/smart-legacy-zh.csv) · [odometer](../tests/fixtures/smart-odometer.csv) · [progress](../tests/fixtures/smart-progress.csv) · [reverse](../tests/fixtures/smart-reverse.csv) · [rollback](../tests/fixtures/smart-rollback.csv) · [sep-conflict](../tests/fixtures/smart-sep-conflict.csv) · [symbol](../tests/fixtures/smart-symbol.csv)

### CSV delimiters and preview

The first nonblank line may contain `sep=;`. Case and character width can vary for the letters and equals sign. The delimiter itself must match exactly. Omit the line for automatic detection. If the split or numbers are ambiguous, review the fields marked with a question mark. The bottom-left CSV menu reparses the original text with separate decimal and grouping settings for each column. Cancel keeps the previous data.

Matching headers are skipped. A conflicting header delimiter, unit or currency stops the import. Multiline fields are skipped. After an unmatched quote the app tries to recover subsequent rows. Error details show original line numbers, text and reasons, 50 per page.

Scientific mantissas have no grouping. Both `1.234e3` and `1,234×10³` mean 1234. `=1.234` always means 1.234. Positive amounts rounding to zero display as `<0.01` or `<1` without changing the value.

The app accepts `=`, `＝`, `﹦` and `🟰` in declarations and formulas. Local Excel treated `sep🟰;` as a data row. [review-sep-emoji.csv](../tests/fixtures/review-sep-emoji.csv)

In a local Excel 16 test, `sep=;`, `SEP=;` and `SeP=;` split columns but corrupted Chinese headers. Fullwidth letters, equals signs or delimiters can prevent recognition. With a comma list separator, use UTF-8 with BOM and ASCII commas without a declaration.

- **Excel example**  [review-sep-none.csv](../tests/fixtures/review-sep-none.csv)
- **Import tests**  [review-scientific.csv](../tests/fixtures/review-scientific.csv) · [review-columns.csv](../tests/fixtures/review-columns.csv) · [review-repeated.csv](../tests/fixtures/review-repeated.csv) · [review-conflict.csv](../tests/fixtures/review-conflict.csv) · [review-quote.csv](../tests/fixtures/review-quote.csv) · [review-formats.csv](../tests/fixtures/review-formats.csv) · [review-errors.csv](../tests/fixtures/review-errors.csv) · [review-tiny.csv](../tests/fixtures/review-tiny.csv) · [review-multiline.csv](../tests/fixtures/review-multiline.csv)
- **Excel compatibility cases**  [review-sep.csv](../tests/fixtures/review-sep.csv) · [review-sep-wide.csv](../tests/fixtures/review-sep-wide.csv) · [review-sep-mixed.csv](../tests/fixtures/review-sep-mixed.csv) · [review-sep-upper.csv](../tests/fixtures/review-sep-upper.csv) · [review-sep-case.csv](../tests/fixtures/review-sep-case.csv) · [review-sep-equals.csv](../tests/fixtures/review-sep-equals.csv) · [review-sep-letters.csv](../tests/fixtures/review-sep-letters.csv) · [review-sep-symbol.csv](../tests/fixtures/review-sep-symbol.csv) · [review-sep-none-semi.csv](../tests/fixtures/review-sep-none-semi.csv) · [review-sep-lower.csv](../tests/fixtures/review-sep-lower.csv)

| UI language | Display currency |
| --- | --- |
| 简体中文 | CNY |
| 繁體中文 | TWD / HKD / MOP |
| English | USD / GBP / CAD / AUD / EUR / HKD / NZD / SGD / INR |
| 日本語 / 한국어 | JPY / KRW |
| Français | EUR / CAD / CHF |
| Deutsch | EUR / CHF |
| Español | EUR / MXN |
| Русский | RUB |

Changing the CSV currency reinterprets the original amounts without editing the file.

The CSV menu also accepts HKD, GBP, CAD, AUD, CHF and MXN. Conversion first requests daily CNY rates from [ExchangeRate-API](https://www.exchangerate-api.com/docs/free). On failure, timeout or invalid data, it automatically tries [Currency API](https://github.com/fawazahmed0/exchange-api) through the mainland Chinese mirror [npmmirror](https://npmmirror.com/). Each request has an 8-second timeout. Background HTTPS requests never open a browser or send file paths or contents.

Offline or if both sources fail, the last valid cache takes priority. Without it, the app uses **built-in estimates dated 2026-12-25** for all 17 currencies. The footer shows the source and date. Built-in rates never overwrite the cache. Updates resume after reconnection. Rates are indicative.

## Build and test

Open [fuel-calc.sln](../fuel-calc.sln) in Visual Studio with the C++ desktop workload, MSVC v145 and the Windows SDK including C++/WinRT. The app uses C++20, Win32 and Windows Runtime APIs. Run these commands from a Visual Studio Developer Command Prompt at the repository root.

```cmd
msbuild fuel-calc.sln /p:Configuration=Release /p:Platform=x64
x64\Release\fuel-calc.exe
fuel-calc\Release\CsvTests\csv_import_tests.exe
```

Debug and Release configurations support x64 and x86. For x86 Release, use `Release\fuel-calc.exe` and `fuel-calc\Release\CsvTests\Win32\csv_import_tests.exe`. The regression executable returns a nonzero exit code on failure.

## CSV reference

Header matching ignores letter case and accepts full-width and half-width ASCII characters. The header `ＭＩＬＥＡＧＥ，ＡＭＯＵＮＴ（ＣＮＹ）` selects CNY. Use a three-letter currency code to avoid ambiguous symbols.

The UTF-8 BOM helps Excel recognize the text. For two columns in Excel, use the [comma-separated example](../tests/fixtures/currency-excel.csv). Excel may put each line of the [full-width](../tests/fixtures/currency-fullwidth.csv) and [mixed-width](../tests/fixtures/currency-mixed-width.csv) examples into one cell. The calculator accepts all three files.

- Without a header, each data row must contain two columns, distance in the source unit and cost in the selected source currency. The optional header `Mileage,Amount` is recognized in every UI language
- Mileage must evaluate to greater than zero; amount must evaluate to zero or greater
- Comma, semicolon, tab, full-width comma, and full-width semicolon separators are detected from the file; do not mix separators within a file
- Numeric expressions use arbitrary-precision decimal arithmetic without configured digit or exponent caps; `+`, `-`, `*`, and `/` are exact, with recurring division results stored as exact rational values. Practical limits are available memory and addressable input size
- To keep summary calculations responsive, totals/averages are limited to 4,096 digits (including decimal scale and intermediate alignment); exceeding the limit displays a clear precision warning. CSV parsing and exact expression arithmetic remain unlimited by this calculation limit
- Scientific notation accepts forms such as `3.0*10^50`, `3.0×10^50`, full-width digits/operators/caret, emoji multiplication (`3.0✖️10^50`), and superscript exponents such as `3.0×10⁵⁰` or `3.0×10⁻⁵⁰`
- Recognized emoji arithmetic includes keycap digits (`1️⃣` through `9️⃣`, `0️⃣`, and `🔟`), `➕`, `➖`, `✖`/`✖️`/`✕`, `➗`, and `🟰` as a leading formula marker. Ambiguous emoji are not guessed as numeric punctuation.
- Circled numbers (`⑩⑨`), circled digits mixed with Chinese/ideographic zero (`①零⑨`, `①〇⑨`), and Roman numeral glyphs mixed with zero (`Ⅰ零Ⅸ`) normalize to decimal digits; canonical Roman numeral strings such as `CIX` are evaluated as their numeric value. Noncanonical Roman-like strings such as `IOIIX` are rejected.
- Full-width digits, decimal point, signs, operators, and parentheses plus Unicode minus/multiplication/division signs are normalized; division by zero and calculations that exhaust available system resources are rejected
- Parenthetical notes such as `100(highway),60(note)` are accepted when recognized as informational; notes marked invalid (for example `inaccurate`, `void`, `error`) or notes with unclear meaning are skipped and reported
- Standard quoted CSV fields and escaped quotes are supported; each record must be on one line
- Empty lines are ignored; malformed rows are skipped and reported with line numbers
- Supports UTF‑8 (with or without BOM), UTF‑16 (with BOM), and Chinese GBK/code page 936; malformed UTF-16 surrogate pairs are rejected. Test CSV fixtures are saved as UTF‑8 with BOM so Excel recognizes full-width text correctly
- Files over 64 MB or imports requiring more than 100,000 valid records are rejected while preserving existing data

## Import behavior and examples

- A failed import or a file with no valid rows leaves previously imported data intact. Records stay in memory until a new import or exit.
- Use `=1/3` to avoid spreadsheet software treating a fraction as a date. The importer evaluates the expression after the leading equals sign.
- Quoted fields spanning multiple lines are skipped along with their continuation lines.
- [test.csv](../test.csv) exercises annotations and invalid rows. [test-big-numbers.csv](../test-big-numbers.csv) covers full-width text, fractions and scientific notation. [test-large-numbers.csv](../test-large-numbers.csv) checks extreme exponents. The [semicolon](../test-semicolon.csv) and [full-width](../test-fullwidth.csv) fixtures each import three records, and the [tab](../test-tab.csv) fixture imports two.

## Possible improvements (not yet available)

- Separate alias profiles by file or fleet to prevent accidental merges.
- Export private monthly totals without individual timestamps or row numbers.
- Export native `.xlsx` files with distinct cell types for numbers and long identifiers to reduce locale-related errors.
- Allocate by hour or minute when both timestamps are available.
- Reset, import and export personal preferences.

## License

Feel free to use, modify, and distribute this program as needed.
