# Fuel Consumption Calculator

A simple Windows desktop application for calculating average fuel cost (Yuan/km) based on imported CSV data. Built with Win32 API and C.

## Features

- Import CSV files containing mileage and fuel cost records
- Display imported data in a list view
- Calculate average cost per kilometer
- Support for UTF‑8 encoded CSV files with BOM

## Requirements

- Windows OS (Windows 7 or later)
- No additional runtime dependencies

## Build Instructions

You can compile the program using **Visual Studio** or **MinGW‑w64**.

### Using Visual Studio (Command Line)

```cmd
cl /EHsc /utf-8 /Fe:FuelCalculator.exe main.cpp fuel.cpp /link /SUBSYSTEM:WINDOWS user32.lib comctl32.lib comdlg32.lib shell32.lib
```

### Using MinGW‑w64

```bash
g++ -mwindows -o FuelCalculator.exe main.cpp fuel.cpp -lcomctl32 -lcomdlg32 -lshell32
```

## How to Use

1. Launch `FuelCalculator.exe` and resize the window as needed; the path controls, data list, columns, and result area adapt to the available space
2. Click **Import CSV** and select a CSV file with the following format. After a successful import, click **Open CSV Folder** to open the selected file's containing folder:
   - Two columns: `mileage (km)`, `amount (Yuan)`
   - Columns separated by commas
   - Example:
     ```
     120.5,80.0
     95.3,65.5
     ```
3. The imported records will appear in the table, and the average cost per kilometer will be calculated automatically.

## CSV Format Rules

- Each data row must contain two columns: mileage and amount; an optional header is skipped
- Mileage must evaluate to greater than zero; amount must evaluate to zero or greater
- Comma, semicolon, tab, full-width comma, and full-width semicolon separators are detected from the file; do not mix separators within a file
- Numeric expressions use arbitrary-precision decimal arithmetic without configured digit or exponent caps; `+`, `-`, `*`, and `/` are exact, with recurring division results stored as exact rational values. Practical limits are available memory and addressable input size
- To keep summary calculations responsive, totals/averages are limited to 4,096 digits (including decimal scale and intermediate alignment); exceeding the limit displays a clear precision warning. CSV parsing and exact expression arithmetic remain unlimited by this calculation limit
- Scientific notation accepts forms such as `3.0*10^50`, `3.0×10^50`, full-width digits/operators/caret, emoji multiplication (`3.0✖️10^50`), and superscript exponents such as `3.0×10⁵⁰` or `3.0×10⁻⁵⁰`
- Recognized emoji arithmetic includes keycap digits (`1️⃣` through `9️⃣`, `0️⃣`, and `🔟`), `➕`, `➖`, `✖`/`✖️`/`✕`, `➗`, and `🟰` as a leading formula marker. Ambiguous emoji are not guessed as numeric punctuation.
- Circled numbers (`⑩⑨`), circled digits mixed with Chinese/ideographic zero (`①零⑨`, `①〇⑨`), and Roman numeral glyphs mixed with zero (`Ⅰ零Ⅸ`) normalize to decimal digits; canonical Roman numeral strings such as `CIX` are evaluated as their numeric value. Noncanonical Roman-like strings such as `IOIIX` are rejected.
- Full-width digits, decimal point, signs, operators, and parentheses plus Unicode minus/multiplication/division signs are normalized; division by zero and calculations that exhaust available system resources are rejected
- Parenthetical notes such as `100（高速实测）,60（备注）` are accepted when recognized as informational; notes marked invalid (for example `不准`, `作废`, `错误`) or notes with unclear meaning are skipped and reported
- Standard quoted CSV fields and escaped quotes are supported; each record must be on one line
- Empty lines are ignored; malformed rows are skipped and reported with line numbers
- Supports UTF‑8 (with or without BOM), UTF‑16 (with BOM), and Chinese GBK/code page 936; malformed UTF-16 surrogate pairs are rejected. Test CSV fixtures are saved as UTF‑8 with BOM so Excel recognizes full-width text correctly
- Decimal separator must be a dot (`.`); files over 64 MB or imports requiring more than 100,000 valid records are rejected while preserving existing data

## Interface Overview

| Component         | Description                            |
| ----------------- | -------------------------------------- |
| CSV File Path     | Displays the selected file path        |
| Import CSV        | Opens file dialog and loads data       |
| Open CSV Folder   | Opens the selected CSV's containing folder and highlights the file after import |
| List View         | Resizes with the window; its two columns expand evenly and show values to four significant digits |
| Result Label      | Automatically shows the calculated average and totals to four significant digits; expands with the window |

## Notes

- Failed imports and files with no valid rows leave the previously imported data unchanged.
- The calculation is skipped if total mileage is zero; arithmetic is exact internally, while all displayed values are rounded to four significant digits.
- To prevent Excel from interpreting a division expression such as `1/3` as a date, the example fixture writes it as `=1/3`; the importer accepts this leading equals sign and evaluates the expression.
- Data is kept in memory until a new file is imported or the program exits.

## Limitations

- Multi-line quoted cells are not imported; their continuation lines are skipped so they cannot be misread as separate records
- Annotations are imported only when they match the known informational terms; unclear or disqualifying notes are skipped for review
- Manual fixtures: `test.csv` exercises malformed and annotated rows; `test-big-numbers.csv` includes full-width notation, fractional values, caret/superscript scientific notation, exact recurring division, and magnitudes beyond prior precision/exponent limits; semicolon/full-width samples each import 3, tab imports 2, and `test-large-numbers.csv` exercises very large positive and negative exponents
- Build `fuel-calc/csv_import_tests.vcxproj` and run `fuel-calc\<Configuration>\CsvTests\csv_import_tests.exe`; it exits nonzero if a regression check fails

## License

Feel free to use, modify, and distribute this program as needed.
