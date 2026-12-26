# Calculadora de gastos de combustible

[简体中文](../readme.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [Français](README.fr.md) · [Deutsch](README.de.md) · **Español** · [Русский](README.ru.md)

Esta aplicación para Windows divide el **coste total entre la distancia total** para obtener el coste medio por kilómetro.

## Primeros pasos

1. En cada importación tiene prioridad el código o nombre de la moneda en la cabecera del importe. Por ejemplo, `Distancia,Importe (USD)` indica dólares estadounidenses. En su defecto se usa el idioma de la cabecera y, si falta, el de Windows. Tras importar, puede cambiar la moneda del archivo en **CSV**, abajo a la izquierda. Cambiar de idioma conserva la selección.
2. Pulse **Importar** para abrir el archivo. La tabla muestra los trayectos y el resumen incluye la media, los totales y el número de registros. Pulse **Carpeta** para localizar el archivo.
3. Arrastre el separador de la cabecera para ajustar las columnas. Cada una ocupa al menos el 25 % del ancho disponible.

```csv
Distancia,Importe
120.5,80.00
95.3,65.50
```

Si la moneda de origen y la de visualización son el euro, el total es **215,8 km y 145,50 EUR**, con una media de **0,67 EUR/km**.

**Marcas de exclusión** — `inexacto` · `anulado` · `error` · `inválido`

Los encabezados y las notas de los nueve idiomas se reconocen independientemente del idioma de la interfaz. Añada la nota entre paréntesis tras la distancia o el importe. Una marca de exclusión tiene prioridad sobre una nota informativa. De las siete filas de prueba, se importan dos, se marcan cuatro como no válidas y una tiene una nota ambigua. [CSV de prueba](../tests/fixtures/annotations-es.csv)

## Redondeo y cifras significativas

- Los importes individuales, el total y el coste por kilómetro se redondean a unidades enteras para JPY y KRW y a dos decimales para las demás monedas admitidas. Los empates se redondean hacia arriba. Los importes no tienen límite de cifras significativas. Ejemplo en EUR: `123456.785 → 123.456,79`.
- Por debajo de 100 000 km, cada distancia y la distancia total conservan su valor exacto. Se omiten los ceros finales innecesarios y los decimales periódicos se muestran como fracciones.
- A partir de 100 000 km se usa notación científica con cuatro cifras significativas. Ejemplos: `100000 → 1,000×10⁵` y `123456 → 1,235×10⁵`.

La conversión y la suma usan valores sin redondear. A partir de un millón tras la conversión, los importes se abrevian con dos decimales como máximo. `≈` indica redondeo, por ejemplo `≈123,46 M`. Las cantidades que superan las unidades disponibles usan notación científica. Solo cambia la visualización.

Las palabras de exclusión se reconocen sin distinguir mayúsculas, minúsculas ni ancho de los caracteres. Tanto `ＩＮＶＡＬＩＤ` como `ＩnＶＡＬＩＤ` excluyen la fila.

[amounts-compact.csv](../tests/fixtures/amounts-compact.csv) · [annotations-width.csv](../tests/fixtures/annotations-width.csv)

## Idioma, moneda y tema

El menú superior derecho sigue el idioma de Windows y usa inglés si no hay traducción. Ambas opciones están activadas por defecto. Desmárcalas por separado para mantener la unidad o la moneda del CSV. Las interfaces en otros idiomas usan kilómetros. El total y el coste por unidad se ajustan a la selección (1 mi = 1,609344 km).

**Unidad de origen**. Tiene prioridad el encabezado de la columna de distancia, por ejemplo `Distancia (millas),Importe`. Se reconocen nombres, `mi` y `km` sin distinguir mayúsculas ni ancho de caracteres. Si falta la unidad, se usa el idioma de la cabecera y la región. Sin cabecera se usa el idioma de Windows. El menú **CSV** inferior izquierdo permite corregir por separado la unidad y la moneda. La selección se mantiene al cambiar el idioma y se detecta de nuevo en cada importación sin modificar el archivo.

La región de Windows determina los valores predeterminados de la interfaz inglesa, las cabeceras en inglés y los archivos sin cabecera en sistemas en inglés. La unidad y la moneda explícitas tienen prioridad por separado.

NZ → NZD · km / SG → SGD · km / IN → INR · km / GB → GBP · mi / CA → CAD · km / AU → AUD · km / IE → EUR · km / HK → HKD · km / US & otras regiones → USD · mi

fr-CA → CAD · fr-CH / de-CH → CHF · es-MX → MXN · zh-HK → HKD · zh-MO → MOP（km）

[distance-miles-zh.csv](../tests/fixtures/distance-miles-zh.csv) · [distance-km-en.csv](../tests/fixtures/distance-km-en.csv) · [distance-implicit-en.csv](../tests/fixtures/distance-implicit-en.csv) · [distance-no-header.csv](../tests/fixtures/distance-no-header.csv) · [`mileage(km),amount(cny)`](../tests/fixtures/distance-km-cny.csv)

### Arrastrar archivos, números y valores exactos

Arrastra un CSV a la ventana. Se admiten cabeceras mixtas como `Mileage(km),金额`. Si la unidad o la moneda es desconocida o contradictoria, se cancela la importación y se conservan los datos. Pasa el cursor sobre una celda o el resumen para ver valores sin redondear en las unidades elegidas. Los decimales periódicos se muestran como fracciones.

Se aceptan punto y coma decimales de ambos anchos, agrupaciones con espacios o apóstrofos, grupos de tres o cuatro cifras y el formato indio. En las fórmulas usa punto sin agrupación. Entrecomilla los campos con el delimitador, por ejemplo `"1.234,56","78,90"`, o usa `123,45;67,89`.

Para interpretar `1,234`, se revisan todas las filas válidas de la misma columna, después la otra columna y finalmente el idioma y la región de la cabecera. También cuentan las filas posteriores. Sin más indicios, el inglés de EE. UU. da `1234` y el francés `1.234`.

`1，2345.00` equivale a `12345`. En la prueba con Excel configurado con punto decimal y coma entre columnas, tanto esa forma como `"1,2345.00"` y `12345.00` se leyeron como números. Para compartir archivos se recomienda `12345.00` sin agrupación.

- [numbers-four-digit.csv](../tests/fixtures/numbers-four-digit.csv) · [numbers-header-en.csv](../tests/fixtures/numbers-header-en.csv) · [numbers-header-fr.csv](../tests/fixtures/numbers-header-fr.csv)
- [numbers-later.csv](../tests/fixtures/numbers-later.csv) · [numbers-columns.csv](../tests/fixtures/numbers-columns.csv) · [numbers-conflict.csv](../tests/fixtures/numbers-conflict.csv) · [numbers-unknown.csv](../tests/fixtures/numbers-unknown.csv)

Excel sigue la configuración regional. La coma de ancho completo o un separador distinto puede dar texto. Si las columnas se separan mal, elige el delimitador y la configuración regional en Datos → Desde texto/CSV.

**Ejemplos y casos rechazados**

- [regional-excel.csv](../tests/fixtures/regional-excel.csv) · [regional-de.csv](../tests/fixtures/regional-de.csv) · [regional-fr.csv](../tests/fixtures/regional-fr.csv) · [regional-fullwidth.csv](../tests/fixtures/regional-fullwidth.csv)
- [regional-groups.csv](../tests/fixtures/regional-groups.csv) · [regional-ambiguous.csv](../tests/fixtures/regional-ambiguous.csv) · [regional-mixed.csv](../tests/fixtures/regional-mixed.csv) · [regional-macao.csv](../tests/fixtures/regional-macao.csv)
- [hover-exact.csv](../tests/fixtures/hover-exact.csv) · [invalid-unit.csv](../tests/fixtures/invalid-unit.csv) · [invalid-currency.csv](../tests/fixtures/invalid-currency.csv) · [conflict-units.csv](../tests/fixtures/conflict-units.csv)

El icono inferior derecho alterna entre sistema, claro y oscuro. Se guardan el idioma, el tema y ambas preferencias.

### Periodos, alias y exportación

Abra la vista previa CSV abajo a la izquierda. Introduzca un umbral entero positivo en km, por defecto 2000. El odómetro une los intervalos de forma predeterminada. Al reiniciar tras una omisión, la siguiente lectura válida del vehículo sirve de base sin coste. Si no se puede ubicar la omisión, se detiene la importación.

Al confirmar, la cuenta de Windows conserva el umbral, la regla de interrupciones y los alias en texto claro entre archivos. Vacíe los alias y confirme para borrarlos. Alias=nombre se aplica antes de eliminar duplicados y calcular, sin distinguir mayúsculas ni ancho de caracteres. Seleccione varios vehículos y un periodo inclusivo, aplique y revise la vista previa. En blanco se incluyen todas las fechas. Los filtros se reinician al cambiar de archivo.

`2025` · `2025-Q1` · `2025-03` · `2025-03-01` · `2025-03-01..2025-03-15`

`🚗🟰CarA；ＡＢＣ－１２３＝CarA`

Por defecto se usa la fecha final. La estimación diaria reparte distancia y coste desde el día siguiente a la lectura anterior o Fecha de inicio (📅▶) hasta la fecha final incluida. Si falta el inicio o coincide con el fin, todo se asigna al último día. El tipo histórico y los avisos por distancia asignada se basan en la fecha final.

El CSV UTF-8 con BOM incluye filas originales, conversiones, fuentes de cambio, avisos y totales. El modo privado omite matrículas, nombres, alias, notas originales y filas originales. Conserva fechas, horas y números de fila. El modo numérico combinable incluye solo registros contabilizados con unidades y monedas separadas, punto decimal y unas 15 cifras significativas para decimales periódicos.

#### [Ejemplo de cambio de año](../tests/fixtures/share-days.csv) · km / CNY

Elija el modo de odómetro y `2025-01`. La lectura pasa de 100 a 500 km (400 km y 200 CNY). Otro viaje del mismo día añade 20 km y 10 CNY. Por fecha final, enero suma 420 km y 210 CNY. La estimación diaria cuenta tres cuartas partes del primer viaje y todo el segundo, en total **320 km y 160 CNY**.

Tras importar, abra **CSV → Exportar CSV**. Use el informe normal para revisar filas originales o el modo numérico para hojas de cálculo. Puede activar también la privacidad. Sume las columnas calculadas, ya que las originales conservan lecturas e importes completos.

[days](../tests/fixtures/share-days.csv) · [filter](../tests/fixtures/share-filter.csv) · [languages](../tests/fixtures/share-languages.csv) · [leap](../tests/fixtures/share-leap.csv) · [numbers](../tests/fixtures/share-numbers.csv) · [prefs](../tests/fixtures/share-prefs.csv) · [privacy](../tests/fixtures/share-privacy.csv)

[aliases](../tests/fixtures/view-aliases.csv) · [export](../tests/fixtures/view-export.csv) · [gap](../tests/fixtures/view-gap.csv) · [languages](../tests/fixtures/view-languages.csv) · [limits](../tests/fixtures/view-limits.csv) · [period](../tests/fixtures/view-period.csv)

### Fecha y hora combinadas y unidades mixtas

`Fecha y hora,Vehículo,Distancia,Unidad,Importe,Moneda` · `📅🕒,🚙,🛣️,📏,💰,💱`

 `2025-01-01 08:30:00` · `2025-01-01T08:30:00+08:00` · `2025-01-01 08:30 PM`

Se admite AM/PM y a. m. o p. m. Con zona horaria se ordena por instante y se conserva la fecha local para el cambio. No mezcle lecturas con y sin zona. Se avisa al alcanzar el umbral configurado por vehículo y día (por fila sin fecha) y al omitir lecturas del odómetro. Se conservan las filas válidas.

Indique km o mi y códigos ISO de moneda. Las distancias mixtas se normalizan a km. Reinicie el odómetro si cambia la unidad del vehículo. Las monedas distintas solo se suman tras la conversión. El menú CSV inferior izquierdo muestra fechas y bytes de caché y permite actualizar o borrar con confirmación. Si falla la actualización se mantienen los datos. Al borrar se vuelve al cambio actual.

[cache](../tests/fixtures/time-cache.csv) · [far](../tests/fixtures/time-far.csv) · [gap](../tests/fixtures/time-gap.csv) · [iso](../tests/fixtures/time-iso.csv) · [languages](../tests/fixtures/time-languages.csv) · [swap](../tests/fixtures/time-swap.csv) · [twelve](../tests/fixtures/time-twelve.csv) · [units](../tests/fixtures/time-units.csv)

### Fechas, vehículos y notas

`Fecha,Hora,Vehículo,Distancia,Importe,Reinicio,Nota` · `📅,🕒,🚙,🛣️,💰,🔄,📝`

Se admiten nueve idiomas, mayúsculas, anchos mixtos e iconos comunes. Use YYYY-MM-DD y HH:MM o HH:MM:SS. Si hay ambigüedad, elija día o mes primero. El odómetro se ordena por fecha y hora para cada vehículo. Sí, 1 o 🔄 marca un nuevo inicio sin coste. Se comparan vehículo, fecha, hora, distancia, importe y reinicio para detectar duplicados. Las palabras de exclusión o ❌, 🚫, ❎ en notas omiten la fila.

El menú CSV inferior izquierdo muestra recuento, distancia, coste total y unitario por vehículo. Se usa el cambio actual por defecto. El modo histórico guarda fecha, tipos de Currency API y fuente por usuario de Windows para uso sin conexión tras reiniciar. Consulte cada fila, tipo y fuente tras la conversión. Si falta una fecha o un tipo, todo queda en moneda original. Reactive para reintentar.

[archive](../tests/fixtures/log-archive.csv) · [clock](../tests/fixtures/log-clock.csv) · [dates](../tests/fixtures/log-dates.csv) · [fleet](../tests/fixtures/log-fleet.csv) · [invalid](../tests/fixtures/log-invalid.csv) · [languages](../tests/fixtures/log-languages.csv) · [reset](../tests/fixtures/log-reset.csv)

[fleet](../tests/fixtures/trip-fleet.csv) · [history](../tests/fixtures/trip-history.csv) · [invalid](../tests/fixtures/trip-invalid.csv) · [match](../tests/fixtures/trip-match.csv) · [mixed](../tests/fixtures/trip-mixed.csv) · [notes](../tests/fixtures/trip-notes.csv)

### Columnas y odómetro

Se reconocen distancia e importe en nueve idiomas en cualquier orden, con mayúsculas, anchos mixtos e iconos comunes. Se ignoran las columnas adicionales no reconocidas. Sin cabecera se exigen dos columnas en ese orden. Las declaraciones sep deben coincidir. Confirme los símbolos monetarios ambiguos.

El menú CSV inferior izquierdo permite previsualizar y detectar o elegir la codificación. Los archivos grandes se procesan en segundo plano y se pueden cancelar. Si coinciden distancia e importe, conserve todas las filas o solo la primera.

Por defecto se usa la distancia por trayecto. En modo odómetro, la primera lectura válida sirve de base sin coste. Cada importe posterior corresponde al incremento desde la lectura válida anterior. Las lecturas deben aumentar.

UTF-8 · UTF-16 BOM · GBK · Big5 · Shift-JIS · CP949 · Windows-1252 · Windows-1251

 `💰ＡｍＯＵＮＴ（ＣＮＹ），🚗ＭiＬＥＡＧＥ（Ｋｍ）`

[dollar](../tests/fixtures/smart-dollar.csv) · [duplicate-header](../tests/fixtures/smart-duplicate-header.csv) · [duplicates](../tests/fixtures/smart-duplicates.csv) · [extras](../tests/fixtures/smart-extras.csv) · [joined](../tests/fixtures/smart-joined.csv) · [languages](../tests/fixtures/smart-languages.csv) · [legacy-fr](../tests/fixtures/smart-legacy-fr.csv) · [legacy-ja](../tests/fixtures/smart-legacy-ja.csv) · [legacy-ko](../tests/fixtures/smart-legacy-ko.csv) · [legacy-ru](../tests/fixtures/smart-legacy-ru.csv) · [legacy-zh](../tests/fixtures/smart-legacy-zh.csv) · [odometer](../tests/fixtures/smart-odometer.csv) · [progress](../tests/fixtures/smart-progress.csv) · [reverse](../tests/fixtures/smart-reverse.csv) · [rollback](../tests/fixtures/smart-rollback.csv) · [sep-conflict](../tests/fixtures/smart-sep-conflict.csv) · [symbol](../tests/fixtures/smart-symbol.csv)

### Separadores y vista previa de CSV

La primera línea no vacía admite `sep=;`. Las letras y el signo igual admiten ambos anchos y cualquier combinación de mayúsculas. El separador debe coincidir exactamente. Si se omite la línea, se detecta automáticamente. Revise los campos marcados con ? en la vista previa. El menú CSV inferior izquierdo permite volver a interpretar el original con decimales y agrupaciones por columna. Cancelar conserva los datos anteriores.

Se omiten las cabeceras equivalentes. Si cambia el separador de la cabecera, la unidad o la moneda, se detiene la importación. Se omiten los campos multilínea y se intenta recuperar las líneas posteriores a una comilla sin cerrar. Los errores muestran número de línea, texto original y motivo, 50 por página.

La mantisa no lleva agrupación. `1.234e3` y `1,234×10³` valen 1234 y `=1.234` vale 1,234. Los importes positivos que se redondean a cero se muestran como `<0,01` o `<1` sin alterar el valor.

La aplicación admite `=`, `＝`, `﹦` y `🟰` en declaraciones y fórmulas. En la prueba local Excel leyó `sep🟰;` como datos. [review-sep-emoji.csv](../tests/fixtures/review-sep-emoji.csv)

En una prueba local con Excel 16, `sep=;`, `SEP=;` y `SeP=;` separaron las columnas pero dañaron los caracteres chinos. Los caracteres de ancho completo pueden impedir la detección. Si el separador local es la coma, use UTF-8 con BOM y comas ASCII sin declaración.

- **Ejemplo para Excel**  [review-sep-none.csv](../tests/fixtures/review-sep-none.csv)
- **Pruebas de importación**  [review-scientific.csv](../tests/fixtures/review-scientific.csv) · [review-columns.csv](../tests/fixtures/review-columns.csv) · [review-repeated.csv](../tests/fixtures/review-repeated.csv) · [review-conflict.csv](../tests/fixtures/review-conflict.csv) · [review-quote.csv](../tests/fixtures/review-quote.csv) · [review-formats.csv](../tests/fixtures/review-formats.csv) · [review-errors.csv](../tests/fixtures/review-errors.csv) · [review-tiny.csv](../tests/fixtures/review-tiny.csv) · [review-multiline.csv](../tests/fixtures/review-multiline.csv)
- **Compatibilidad con Excel**  [review-sep.csv](../tests/fixtures/review-sep.csv) · [review-sep-wide.csv](../tests/fixtures/review-sep-wide.csv) · [review-sep-mixed.csv](../tests/fixtures/review-sep-mixed.csv) · [review-sep-upper.csv](../tests/fixtures/review-sep-upper.csv) · [review-sep-case.csv](../tests/fixtures/review-sep-case.csv) · [review-sep-equals.csv](../tests/fixtures/review-sep-equals.csv) · [review-sep-letters.csv](../tests/fixtures/review-sep-letters.csv) · [review-sep-symbol.csv](../tests/fixtures/review-sep-symbol.csv) · [review-sep-none-semi.csv](../tests/fixtures/review-sep-none-semi.csv) · [review-sep-lower.csv](../tests/fixtures/review-sep-lower.csv)

简体中文 → CNY · 繁體中文 → TWD / HKD / MOP · English → USD / GBP / CAD / AUD / EUR / HKD / NZD / SGD / INR · 日本語 → JPY · 한국어 → KRW · Français → EUR / CAD / CHF · Deutsch → EUR / CHF · Español → EUR / MXN · Русский → RUB

También se admiten HKD, GBP, CAD, AUD, CHF y MXN como monedas de origen. Si [ExchangeRate-API](https://www.exchangerate-api.com/docs/free) falla, agota el tiempo o devuelve datos inválidos, se consulta [Currency API](https://github.com/fawazahmed0/exchange-api) mediante el servidor espejo [npmmirror](https://npmmirror.com/) en China continental. Cada solicitud HTTPS en segundo plano tiene un límite de 8 segundos. No se abre el navegador ni se envían el contenido o la ruta del archivo.

Sin conexión o si fallan ambas fuentes, se usa la caché. Si está vacía, se usan los **tipos orientativos integrados del 2026-12-25** para las 17 monedas sin modificar la caché. Al pie figuran la fuente y la fecha. La actualización se reanuda al reconectar.

## Formato CSV

Cada fila incluye una distancia positiva en km o millas y un importe mayor o igual a cero. La cabecera `Distancia,Importe` es opcional. Use un mismo separador para todo el archivo. Se admiten coma, punto y coma, tabulador y los caracteres de ancho completo `，` y `；`.

Se admiten UTF-8, UTF-16 con BOM y GBK. El límite es de 64 MB y 100 000 registros válidos. Se aceptan expresiones, fracciones y exponentes. La precisión del resumen está limitada a 4096 dígitos. Las filas incorrectas o ambiguas se omiten y se indican sus números. Si la importación falla, se conservan los datos anteriores. [Reglas detalladas](README.en.md#csv-reference) · [Ejemplo](../test.csv)

## Compilación y pruebas

Abra [fuel-calc.sln](../fuel-calc.sln) en Visual Studio con las herramientas de escritorio de C++, MSVC v145 y el SDK de Windows con C++/WinRT. Ejecute estos comandos desde la raíz del repositorio en la consola para desarrolladores.

```cmd
msbuild fuel-calc.sln /p:Configuration=Release /p:Platform=x64
x64\Release\fuel-calc.exe
fuel-calc\Release\CsvTests\csv_import_tests.exe
```

Debug y Release admiten x86 y x64. Las pruebas devuelven un código distinto de cero si hay errores.

## Posibles mejoras (aún no disponibles)

- Separar los alias por archivo o flota para evitar confusiones.
- Exportar solo totales mensuales sin horas individuales ni números de fila.
- Exportar en `.xlsx` con tipos de celda distintos para números e identificadores largos.
- Repartir por horas o minutos si se conocen ambas horas.
- Restablecer, importar y exportar preferencias personales.

## Licencia

Puede usar, modificar y distribuir este programa libremente.
