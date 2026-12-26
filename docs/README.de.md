# Kraftstoffkostenrechner

[简体中文](../readme.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [Français](README.fr.md) · **Deutsch** · [Español](README.es.md) · [Русский](README.ru.md)

Diese Windows-Anwendung berechnet die **durchschnittlichen Kosten pro Kilometer** aus den Gesamtkosten geteilt durch die Gesamtstrecke.

## Erste Schritte

1. Bei jedem Import hat der Währungscode oder -name in der Kostenspalte Vorrang. Zum Beispiel steht `Strecke,Kosten (USD)` für US-Dollar. Sonst gilt die Sprache der Kopfzeile, ohne Kopfzeile die Windows-Anzeigesprache. Nach dem Import können Sie die Währung der Datei unten links unter **CSV** ändern. Ein Sprachwechsel behält diese Auswahl bei.
2. Öffnen Sie die Datei über **Importieren**. Unter der Tabelle stehen Durchschnitt, Summen und Anzahl der Einträge. **Ordner** zeigt die Quelldatei im Explorer.
3. Ziehen Sie die Trennlinie im Tabellenkopf, um die Spaltenbreite zu ändern. Jede Spalte behält mindestens 25 % der Gesamtbreite.

```csv
Strecke,Kosten
120.5,80.00
95.3,65.50
```

Sind Eingabe und Anzeige in Euro, ergeben sich **215,8 km und 145,50 EUR**, also **0,67 EUR/km**.

**Ausschlussvermerke** — `ungenau` · `storniert` · `Fehler` · `ungültig`

Die Anwendung erkennt Kopfzeilen und Anmerkungen in allen neun Sprachen unabhängig von der Oberflächensprache. Setzen Sie Anmerkungen in Klammern hinter Strecke oder Kosten. Ein Ausschlussvermerk hat Vorrang vor einem Hinweis. Von sieben Testzeilen werden zwei importiert, vier als ungültig markiert und eine wegen einer unklaren Anmerkung übersprungen. [Testdatei](../tests/fixtures/annotations-de.csv)

## Rundung und signifikante Stellen

- Einzelbeträge, Gesamtkosten und Kosten pro Kilometer werden bei JPY und KRW auf ganze Einheiten gerundet, bei den übrigen unterstützten Währungen auf zwei Nachkommastellen. Ab einer halben Einheit wird aufgerundet. Geldbeträge haben keine Begrenzung auf vier signifikante Stellen. Beispiel für EUR: `123456.785 → 123.456,79`.
- Unter 100.000 km bleibt der genaue Wert der einzelnen Strecke und der Gesamtstrecke erhalten. Überflüssige Nachkommastellen mit dem Wert null entfallen. Periodische Dezimalzahlen erscheinen als Bruch.
- Ab 100.000 km gilt die wissenschaftliche Schreibweise mit vier signifikanten Stellen. Beispiele sind `100000 → 1,000×10⁵` und `123456 → 1,235×10⁵`.

Die Umrechnung und die Summenbildung verwenden ungerundete Werte. Ab einer Million nach der Umrechnung erscheinen Beträge mit höchstens zwei Nachkommastellen in Kurzform. `≈` kennzeichnet Rundungen wie `≈123,46 Mio.`. Darüber hinaus wird bei Bedarf die wissenschaftliche Schreibweise verwendet. Nur die Anzeige ändert sich.

Bei Ausschlusswörtern spielen Groß- und Kleinschreibung sowie Zeichenbreite keine Rolle. `ＩＮＶＡＬＩＤ` und `ＩnＶＡＬＩＤ` schließen die Zeile aus.

[amounts-compact.csv](../tests/fixtures/amounts-compact.csv) · [annotations-width.csv](../tests/fixtures/annotations-width.csv)

## Sprache, Wechselkurse und Design

Die Sprache folgt Windows, ersatzweise gilt Englisch. Im Sprachmenü oben rechts sind beide Optionen aktiviert. Entfernen Sie die Häkchen einzeln, um die ursprüngliche Einheit oder Währung der CSV beizubehalten. Andere Sprachen als Englisch verwenden Kilometer. Gesamtstrecke und Kosten je Einheit werden entsprechend umgerechnet (1 mi = 1,609344 km).

**Ausgangseinheit**. Die Überschrift der Streckenspalte hat Vorrang, etwa `Strecke (Meilen),Kosten`. Namen, `mi` und `km` werden unabhängig von Großschreibung und Zeichenbreite erkannt. Fehlt die Einheit, gelten Sprache und Region. Fehlt die Kopfzeile, entscheidet die Windows-Anzeigesprache. Im Menü **CSV** unten links lassen sich Einheit und Währung getrennt ändern. Die Auswahl bleibt beim Sprachwechsel erhalten. Jeder Import erkennt beides neu, ohne die Datei zu ändern.

Für die englische Oberfläche, englische Kopfzeilen und Dateien ohne Kopfzeile auf englischen Systemen gelten die folgenden Windows-Regionseinstellungen. Explizite Einheiten und Währungen haben jeweils Vorrang.

NZ → NZD · km / SG → SGD · km / IN → INR · km / GB → GBP · mi / CA → CAD · km / AU → AUD · km / IE → EUR · km / HK → HKD · km / US & andere Regionen → USD · mi

fr-CA → CAD · fr-CH / de-CH → CHF · es-MX → MXN · zh-HK → HKD · zh-MO → MOP（km）

[distance-miles-zh.csv](../tests/fixtures/distance-miles-zh.csv) · [distance-km-en.csv](../tests/fixtures/distance-km-en.csv) · [distance-implicit-en.csv](../tests/fixtures/distance-implicit-en.csv) · [distance-no-header.csv](../tests/fixtures/distance-no-header.csv) · [`mileage(km),amount(cny)`](../tests/fixtures/distance-km-cny.csv)

### Drag-and-drop, Zahlen und genaue Werte

Ziehen Sie jeweils eine CSV-Datei ins Fenster. Gemischte Überschriften wie `Mileage(km),金额` sind zulässig. Unbekannte oder widersprüchliche Einheiten und Währungen stoppen den Import, die bisherigen Daten bleiben erhalten. Zeigen Sie auf eine Zelle oder die Zusammenfassung, um ungerundete Werte in den Anzeigeeinheiten zu sehen. Periodische Werte erscheinen als Bruch.

Zahlen erlauben Punkt und Komma in beiden Zeichenbreiten sowie Gruppierung mit Leerzeichen, Apostroph, Dreier-, Vierer- oder indischen Gruppen. Für Formeln gilt der Dezimalpunkt ohne Gruppierung. Bei Komma als Feldtrenner Zahlen mit Komma in Anführungszeichen setzen, etwa `"1.234,56","78,90"`. Alternativ `123,45;67,89` verwenden.

Bei `1,234` prüft die App zuerst alle gültigen Werte derselben Spalte, dann die andere Spalte und zuletzt Sprache und Region der Kopfzeile. Auch spätere Zeilen zählen. Ohne weitere Hinweise bedeutet der Wert in US-Englisch `1234` und auf Französisch `1.234`.

`1，2345.00` ergibt `12345`. Im Excel-Test mit Dezimalpunkt und Komma als Feldtrenner waren auch `"1,2345.00"` und `12345.00` Zahlen. Für den Austausch empfiehlt sich `12345.00` ohne Gruppierung.

- [numbers-four-digit.csv](../tests/fixtures/numbers-four-digit.csv) · [numbers-header-en.csv](../tests/fixtures/numbers-header-en.csv) · [numbers-header-fr.csv](../tests/fixtures/numbers-header-fr.csv)
- [numbers-later.csv](../tests/fixtures/numbers-later.csv) · [numbers-columns.csv](../tests/fixtures/numbers-columns.csv) · [numbers-conflict.csv](../tests/fixtures/numbers-conflict.csv) · [numbers-unknown.csv](../tests/fixtures/numbers-unknown.csv)

Excel richtet sich nach den Regionseinstellungen. Kommas voller Breite oder abweichende Dezimalzeichen können zu Text führen. Bei falscher Spaltenaufteilung unter Daten → Aus Text/CSV das Trennzeichen und Gebietsschema wählen.

**Beispiele und Fehlerfälle**

- [regional-excel.csv](../tests/fixtures/regional-excel.csv) · [regional-de.csv](../tests/fixtures/regional-de.csv) · [regional-fr.csv](../tests/fixtures/regional-fr.csv) · [regional-fullwidth.csv](../tests/fixtures/regional-fullwidth.csv)
- [regional-groups.csv](../tests/fixtures/regional-groups.csv) · [regional-ambiguous.csv](../tests/fixtures/regional-ambiguous.csv) · [regional-mixed.csv](../tests/fixtures/regional-mixed.csv) · [regional-macao.csv](../tests/fixtures/regional-macao.csv)
- [hover-exact.csv](../tests/fixtures/hover-exact.csv) · [invalid-unit.csv](../tests/fixtures/invalid-unit.csv) · [invalid-currency.csv](../tests/fixtures/invalid-currency.csv) · [conflict-units.csv](../tests/fixtures/conflict-units.csv)

Das Symbol unten rechts wechselt zwischen System, Hell und Dunkel. Sprache, Design und beide Einstellungen werden gespeichert.

### Zeitraum, Fahrzeugnamen und Export

Öffnen Sie die CSV-Vorschau unten links. Die Warnschwelle in km ist eine positive Ganzzahl, standardmäßig 2.000. Zählerlücken werden zunächst überbrückt. Beim Neustart nach einer Lücke dient der nächste gültige Stand des Fahrzeugs als Basis ohne Kosten. Unklare Lücken stoppen den Import.

Nach der Bestätigung bleiben Schwelle, Lückenregel und Aliasse im Klartext für das Windows-Konto dateiübergreifend gespeichert. Zum Löschen das Aliasfeld leeren und bestätigen. Alias=Name gilt vor Dublettenprüfung und Berechnung, unabhängig von Zeichenbreite und Großschreibung. Mehrere Fahrzeuge und einen Zeitraum einschließlich beider Grenzen wählen und die Vorschau aktualisieren. Leer bedeutet alle Daten. Filter werden bei Dateiwechsel zurückgesetzt.

`2025` · `2025-Q1` · `2025-03` · `2025-03-01` · `2025-03-01..2025-03-15`

`🚗🟰CarA；ＡＢＣ－１２３＝CarA`

Standardmäßig zählt der Endtag. Die Tagesschätzung verteilt Strecke und Kosten vom Tag nach dem letzten Zählerstand oder Startdatum (📅▶) bis einschließlich Endtag. Bei gleichem oder fehlendem Starttag zählt alles am Endtag. Historische Kurse und die Warnprüfung für den anteiligen Weg beziehen sich auf den Endtag.

CSV in UTF-8 mit BOM enthält Originalzeilen, Umrechnungen, Kursquellen, Hinweise und Summen. Der Datenschutzmodus entfernt Kennzeichen, Fahrzeugnamen, Aliasse, Originalnotizen und Rohzeilen. Datum, Uhrzeit und Zeilennummer bleiben sichtbar. Der kombinierbare Zahlenmodus enthält nur berücksichtigte Details mit separaten Einheiten und Währungen, Dezimalpunkt und rund 15 signifikanten Stellen bei periodischen Brüchen.

#### [Beispiel zum Jahreswechsel](../tests/fixtures/share-days.csv) · km / CNY

Wählen Sie den Zählerstandmodus und `2025-01`. Der Stand steigt von 100 auf 500 km (400 km, 200 CNY). Am selben Tag kommen 20 km und 10 CNY hinzu. Nach Enddatum sind es im Januar 420 km und 210 CNY. Die Tagesschätzung zählt drei Viertel der ersten Strecke und die gesamte zweite, also **320 km und 160 CNY**.

Öffnen Sie nach dem Import **CSV → CSV exportieren**. Der Standardbericht dient zur Prüfung der Originalzeilen. Für Tabellen wählen Sie den Zahlenmodus, bei Bedarf mit Datenschutz. Summieren Sie die berechneten Spalten, da die Ausgangsspalten vollständige Stände und Beträge enthalten.

[days](../tests/fixtures/share-days.csv) · [filter](../tests/fixtures/share-filter.csv) · [languages](../tests/fixtures/share-languages.csv) · [leap](../tests/fixtures/share-leap.csv) · [numbers](../tests/fixtures/share-numbers.csv) · [prefs](../tests/fixtures/share-prefs.csv) · [privacy](../tests/fixtures/share-privacy.csv)

[aliases](../tests/fixtures/view-aliases.csv) · [export](../tests/fixtures/view-export.csv) · [gap](../tests/fixtures/view-gap.csv) · [languages](../tests/fixtures/view-languages.csv) · [limits](../tests/fixtures/view-limits.csv) · [period](../tests/fixtures/view-period.csv)

### Zeitstempel und gemischte Einheiten

`Datum und Uhrzeit,Fahrzeug,Strecke,Einheit,Kosten,Währung` · `📅🕒,🚙,🛣️,📏,💰,💱`

 `2025-01-01 08:30:00` · `2025-01-01T08:30:00+08:00` · `2025-01-01 08:30 PM`

AM/PM und lokale Angaben wie vormittags und nachmittags sind möglich. Zeitstempel mit Zone werden nach Zeitpunkt sortiert. Für den Kurs gilt das lokale Datum. Keine Zonenangaben mit zonenlosen Zählerständen mischen. Ab dem eingestellten Schwellenwert je Fahrzeug und Tag, ohne Datum je Zeile, und bei ausgelassenen Zählerständen erscheint ein Hinweis. Gültige Zeilen bleiben erhalten.

Verwenden Sie km oder mi und ISO-Währungscodes. Gemischte Strecken werden zunächst in km umgerechnet. Beim Einheitenwechsel am selben Zähler ist ein Reset nötig. Verschiedene Währungen werden nur nach Umrechnung summiert. Im CSV-Menü unten links lassen sich Datumsangaben und Bytezahl prüfen, Kurse aktualisieren oder nach Bestätigung löschen. Fehler behalten alte Kurse. Löschen aktiviert den aktuellen Kurs.

[cache](../tests/fixtures/time-cache.csv) · [far](../tests/fixtures/time-far.csv) · [gap](../tests/fixtures/time-gap.csv) · [iso](../tests/fixtures/time-iso.csv) · [languages](../tests/fixtures/time-languages.csv) · [swap](../tests/fixtures/time-swap.csv) · [twelve](../tests/fixtures/time-twelve.csv) · [units](../tests/fixtures/time-units.csv)

### Datum, Fahrzeug und Notizen

`Datum,Uhrzeit,Fahrzeug,Strecke,Kosten,Zurücksetzen,Notiz` · `📅,🕒,🚙,🛣️,💰,🔄,📝`

Neun Sprachen, gemischte Schreibweisen, Zeichenbreiten und Symbole sind möglich. Nutzen Sie YYYY-MM-DD und HH:MM oder HH:MM:SS. Bei Mehrdeutigkeit in der Vorschau Tag oder Monat zuerst wählen. Zählerstände werden je Fahrzeug nach Datum und Uhrzeit sortiert. Ja, 1 oder 🔄 setzt einen neuen Startwert ohne Kosten. Duplikate berücksichtigen Fahrzeug, Datum, Zeit, Strecke, Betrag und Reset. Sperrwörter oder ❌, 🚫, ❎ in Notizen schließen die Zeile aus.

Das CSV-Menü unten links zeigt Anzahl, Strecke, Kosten und Kosten pro Einheit je Fahrzeug. Standard ist der aktuelle Kurs. Tageskurse von Currency API werden je Windows-Benutzer mit Datum und Quelle für den Offlinezugriff gespeichert. Nach der Umrechnung sind Kurs, Zeile und Quelle einsehbar. Fehlt ein Datum oder Kurs, bleibt alles in Originalwährung. Erneut aktivieren zum Wiederholen.

[archive](../tests/fixtures/log-archive.csv) · [clock](../tests/fixtures/log-clock.csv) · [dates](../tests/fixtures/log-dates.csv) · [fleet](../tests/fixtures/log-fleet.csv) · [invalid](../tests/fixtures/log-invalid.csv) · [languages](../tests/fixtures/log-languages.csv) · [reset](../tests/fixtures/log-reset.csv)

[fleet](../tests/fixtures/trip-fleet.csv) · [history](../tests/fixtures/trip-history.csv) · [invalid](../tests/fixtures/trip-invalid.csv) · [match](../tests/fixtures/trip-match.csv) · [mixed](../tests/fixtures/trip-mixed.csv) · [notes](../tests/fixtures/trip-notes.csv)

### Spalten und Kilometerzähler

Die App erkennt Strecke und Betrag in neun Sprachen unabhängig von Reihenfolge, Großschreibung, Zeichenbreite und gängigen Symbolen. Nicht erkannte Zusatzspalten bleiben unberücksichtigt. Ohne Kopfzeile gelten genau zwei Spalten in dieser Reihenfolge. Wiederholte sep-Angaben müssen übereinstimmen. Uneindeutige Währungssymbole bitte bestätigen.

Das CSV-Menü unten links öffnet die Vorschau mit automatischer oder manueller Zeichensatzauswahl. Große Dateien werden im Hintergrund verarbeitet. Der Vorgang kann abgebrochen werden. Bei gleicher Strecke und gleichem Betrag alle Zeilen oder nur die erste behalten.

Standard ist die Einzelstrecke. Beim Kilometerzähler ist der erste gültige Stand der Startwert ohne Kosten. Danach zählt jeweils die Differenz zum vorherigen gültigen Stand mit den Kosten der aktuellen Zeile. Die Werte müssen steigen.

UTF-8 · UTF-16 BOM · GBK · Big5 · Shift-JIS · CP949 · Windows-1252 · Windows-1251

 `💰ＡｍＯＵＮＴ（ＣＮＹ），🚗ＭiＬＥＡＧＥ（Ｋｍ）`

[dollar](../tests/fixtures/smart-dollar.csv) · [duplicate-header](../tests/fixtures/smart-duplicate-header.csv) · [duplicates](../tests/fixtures/smart-duplicates.csv) · [extras](../tests/fixtures/smart-extras.csv) · [joined](../tests/fixtures/smart-joined.csv) · [languages](../tests/fixtures/smart-languages.csv) · [legacy-fr](../tests/fixtures/smart-legacy-fr.csv) · [legacy-ja](../tests/fixtures/smart-legacy-ja.csv) · [legacy-ko](../tests/fixtures/smart-legacy-ko.csv) · [legacy-ru](../tests/fixtures/smart-legacy-ru.csv) · [legacy-zh](../tests/fixtures/smart-legacy-zh.csv) · [odometer](../tests/fixtures/smart-odometer.csv) · [progress](../tests/fixtures/smart-progress.csv) · [reverse](../tests/fixtures/smart-reverse.csv) · [rollback](../tests/fixtures/smart-rollback.csv) · [sep-conflict](../tests/fixtures/smart-sep-conflict.csv) · [symbol](../tests/fixtures/smart-symbol.csv)

### CSV-Trennung und Vorschau

Die erste nicht leere Zeile darf `sep=;` enthalten. Für Buchstaben und Gleichheitszeichen sind beide Zeichenbreiten und jede Großschreibung zulässig. Das Trennzeichen muss exakt übereinstimmen. Ohne Angabe erfolgt die Erkennung automatisch. Bei Mehrdeutigkeit die mit ? markierten Felder prüfen. Im CSV-Menü unten links lassen sich Dezimalzeichen und Gruppierung je Spalte ändern und die Originaldaten neu einlesen. Abbrechen erhält die alten Daten.

Gleiche Kopfzeilen werden übersprungen. Abweichende Trennzeichen in der Kopfzeile, Einheiten oder Währungen stoppen den Import. Mehrzeilige Felder werden übersprungen. Bei offenen Anführungszeichen versucht die App, die nächsten Zeilen zu retten. Die Fehleransicht zeigt Zeilennummer, Original und Grund für je 50 Einträge.

Mantissen haben keine Gruppierung. `1.234e3` und `1,234×10³` ergeben 1234, `=1.234` ergibt 1,234. Positive Beträge, die auf null gerundet werden, erscheinen als `<0,01` oder `<1`. Der Wert bleibt erhalten.

Die App akzeptiert `=`, `＝`, `﹦` und `🟰` in Deklarationen und Formeln. Im lokalen Excel-Test erschien `sep🟰;` als Datenzeile. [review-sep-emoji.csv](../tests/fixtures/review-sep-emoji.csv)

Im lokalen Test mit Excel 16 funktionierten `sep=;`, `SEP=;` und `SeP=;`, aber chinesische Überschriften waren verfälscht. Zeichen voller Breite können die Erkennung verhindern. Bei Komma als Listentrennzeichen empfiehlt sich UTF-8 mit BOM und ASCII-Komma ohne Deklaration.

- **Excel-Beispiel**  [review-sep-none.csv](../tests/fixtures/review-sep-none.csv)
- **Importtests**  [review-scientific.csv](../tests/fixtures/review-scientific.csv) · [review-columns.csv](../tests/fixtures/review-columns.csv) · [review-repeated.csv](../tests/fixtures/review-repeated.csv) · [review-conflict.csv](../tests/fixtures/review-conflict.csv) · [review-quote.csv](../tests/fixtures/review-quote.csv) · [review-formats.csv](../tests/fixtures/review-formats.csv) · [review-errors.csv](../tests/fixtures/review-errors.csv) · [review-tiny.csv](../tests/fixtures/review-tiny.csv) · [review-multiline.csv](../tests/fixtures/review-multiline.csv)
- **Excel-Vergleich**  [review-sep.csv](../tests/fixtures/review-sep.csv) · [review-sep-wide.csv](../tests/fixtures/review-sep-wide.csv) · [review-sep-mixed.csv](../tests/fixtures/review-sep-mixed.csv) · [review-sep-upper.csv](../tests/fixtures/review-sep-upper.csv) · [review-sep-case.csv](../tests/fixtures/review-sep-case.csv) · [review-sep-equals.csv](../tests/fixtures/review-sep-equals.csv) · [review-sep-letters.csv](../tests/fixtures/review-sep-letters.csv) · [review-sep-symbol.csv](../tests/fixtures/review-sep-symbol.csv) · [review-sep-none-semi.csv](../tests/fixtures/review-sep-none-semi.csv) · [review-sep-lower.csv](../tests/fixtures/review-sep-lower.csv)

简体中文 → CNY · 繁體中文 → TWD / HKD / MOP · English → USD / GBP / CAD / AUD / EUR / HKD / NZD / SGD / INR · 日本語 → JPY · 한국어 → KRW · Français → EUR / CAD / CHF · Deutsch → EUR / CHF · Español → EUR / MXN · Русский → RUB

Zusätzliche Ausgangswährungen sind HKD, GBP, CAD, AUD, CHF und MXN. Bei Fehlern, Zeitüberschreitung oder ungültigen Daten von [ExchangeRate-API](https://www.exchangerate-api.com/docs/free) ruft die App [Currency API](https://github.com/fawazahmed0/exchange-api) über den Spiegelserver [npmmirror](https://npmmirror.com/) in Festlandchina ab. Jede HTTPS-Anfrage im Hintergrund dauert höchstens 8 Sekunden. Der Browser bleibt geschlossen, Dateipfad und Inhalt bleiben lokal.

Offline oder bei Ausfall beider Quellen gilt der Cache. Ohne Cache verwendet die App **integrierte Richtkurse vom 2026-12-25** für alle 17 Währungen, ohne sie im Cache abzulegen. Quelle und Datum stehen unten. Nach erneuter Verbindung startet die Aktualisierung automatisch.

## CSV-Format

Jede Zeile enthält eine positive Strecke in km oder Meilen und einen Betrag ab null. Die Kopfzeile `Strecke,Kosten` ist optional. Verwenden Sie ein einheitliches Feldtrennzeichen. Zulässig sind Komma, Semikolon und Tabulator sowie die vollbreiten Zeichen `，` und `；`.

Unterstützt werden UTF-8, UTF-16 mit BOM und GBK. Maximal 64 MB und 100.000 gültige Einträge. Rechenausdrücke, Brüche und Exponenten sind erlaubt. Die Genauigkeit der Zusammenfassung ist auf 4.096 Stellen begrenzt. Fehlerhafte Zeilen und unklare Anmerkungen werden übersprungen und gemeldet. Bei fehlgeschlagenem Import bleiben die bisherigen Daten erhalten. [Details](README.en.md#csv-reference) · [Beispiel](../test.csv)

## Erstellen und testen

Öffnen Sie [fuel-calc.sln](../fuel-calc.sln) in Visual Studio mit C++-Desktopentwicklung, MSVC v145 und Windows SDK einschließlich C++/WinRT. Führen Sie die Befehle im Stammverzeichnis des Projekts in der Developer-Eingabeaufforderung aus.

```cmd
msbuild fuel-calc.sln /p:Configuration=Release /p:Platform=x64
x64\Release\fuel-calc.exe
fuel-calc\Release\CsvTests\csv_import_tests.exe
```

Debug und Release unterstützen x86 und x64. Bei Testfehlern ist der Rückgabewert ungleich null.

## Mögliche Erweiterungen (noch nicht verfügbar)

- Getrennte Aliasse je Datei oder Fuhrpark gegen Namenskonflikte.
- Privater Export von Monatssummen ohne Einzelzeiten oder Zeilennummern.
- Nativer `.xlsx`-Export mit getrennten Zelltypen für Zahlen und lange Kennungen.
- Aufteilung nach Stunden oder Minuten bei vollständigen Zeitangaben.
- Einstellungen zurücksetzen, importieren und exportieren.

## Lizenz

Sie dürfen dieses Programm frei verwenden, ändern und weitergeben.
