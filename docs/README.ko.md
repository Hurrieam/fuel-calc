# 연료비 계산기

[简体中文](../readme.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · [日本語](README.ja.md) · **한국어** · [Français](README.fr.md) · [Deutsch](README.de.md) · [Español](README.es.md) · [Русский](README.ru.md)

Windows에서 CSV를 가져와 **총비용 ÷ 총 주행 거리**로 1km당 평균 연료비를 계산합니다.

## 사용 방법

1. 파일을 가져올 때마다 금액 열의 통화 코드나 이름을 먼저 확인합니다. 예를 들어 `주행 거리,금액 (USD)`는 미국 달러입니다. 통화 표시가 없으면 머리글 언어, 머리글이 없으면 Windows 표시 언어를 따릅니다. 가져온 후 왼쪽 아래 **CSV** 메뉴에서 현재 파일의 통화를 바꿀 수 있습니다. 화면 언어를 바꿔도 이 선택은 유지됩니다.
2. **가져오기**로 파일을 선택하면 각 행의 값과 평균 비용, 합계, 건수가 표시됩니다. **폴더 열기**로 원본 파일을 찾을 수 있습니다.
3. 표 머리글의 구분선을 끌어 열 너비를 조정하세요. 각 열은 전체 너비의 25% 이상을 차지합니다.

```csv
주행 거리,금액
120.5,80.00
95.3,65.50
```

입력 통화와 표시 통화가 모두 CNY이면 합계는 **215.8km, 145.50 CNY**이고 평균은 **0.67 CNY/km**입니다.

**제외 표시** — `부정확` · `무효` · `오류` · `취소`

화면 언어와 관계없이 9개 언어의 머리글과 메모를 인식합니다. 주행 거리 또는 금액 뒤에 괄호로 메모를 추가하세요. 설명과 제외 표시가 함께 있으면 해당 행을 제외합니다. 테스트 파일의 7개 행 중 2개는 가져오고 4개는 무효, 1개는 메모 불명확으로 분류합니다. [테스트 CSV](../tests/fixtures/annotations-ko.csv)

## 금액과 유효 숫자

- 개별 금액, 총비용, km당 평균 비용은 표시 통화에 따라 반올림합니다. 한국 원과 일본 엔은 정수로 표시하고(`12.5 → 13`), 나머지 지원 통화는 소수점 둘째 자리까지 표시합니다. 금액에는 유효 숫자 제한이 없습니다.
- 개별 거리와 총거리가 100,000km 미만이면 불필요한 끝자리 0을 빼고 원래 값을 표시합니다. 순환소수는 분수로 표시합니다.
- 100,000km 이상인 거리는 유효 숫자 네 자리의 과학적 표기법으로 표시합니다. `100000 → 1.000×10⁵`, `123456 → 1.235×10⁵`.

환산과 합산에는 반올림 전 값을 사용합니다. 숫자는 `12,345.67`처럼 표시합니다. 환산 후 100만 이상인 금액은 만·억·조 단위로 소수 둘째 자리까지 표시하며 반올림하면 `≈1.23억`처럼 표시합니다. 범위를 넘으면 과학적 표기법을 씁니다. 원본 값과 CSV는 바뀌지 않습니다.

메모의 제외 단어는 전각과 반각, 대소문자를 구분하지 않습니다. `ＩＮＶＡＬＩＤ`와 `ＩnＶＡＬＩＤ` 모두 해당 행을 건너뜁니다.

[amounts-compact.csv](../tests/fixtures/amounts-compact.csv) · [annotations-width.csv](../tests/fixtures/annotations-width.csv)

## 언어, 환율 및 테마

오른쪽 위 메뉴는 Windows 언어를 따르며 미지원 언어는 영어로 표시합니다. 거리와 통화 설정은 기본으로 켜져 있습니다. 각각 해제하면 CSV의 원래 거리 단위나 통화를 유지합니다. 영어 이외의 언어는 km로 표시하며 총거리와 단위당 비용도 환산합니다(1 mi = 1.609344 km).

**원본 거리 단위**는 거리 열 머리글의 표기(예: `주행 거리(마일),금액`)가 우선입니다. 단위 이름과 `mi`, `km`는 전각과 반각, 대소문자를 구분하지 않습니다. 단위가 없으면 머리글 언어와 지역을 따릅니다. 머리글이 없으면 Windows 표시 언어를 따릅니다. 왼쪽 아래 **CSV** 메뉴에서 원래 단위와 통화를 따로 변경할 수 있습니다. 언어를 바꿔도 유지되고 가져올 때마다 다시 감지하며 원본 파일은 바뀌지 않습니다.

영어 화면과 영어 머리글, 영어 시스템에서 머리글이 없는 파일에는 Windows 국가 또는 지역을 적용합니다. 명시한 단위와 통화가 각각 우선합니다.

NZ → NZD · km / SG → SGD · km / IN → INR · km / GB → GBP · mi / CA → CAD · km / AU → AUD · km / IE → EUR · km / HK → HKD · km / US & 기타 지역 → USD · mi

fr-CA → CAD · fr-CH / de-CH → CHF · es-MX → MXN · zh-HK → HKD · zh-MO → MOP（km）

[distance-miles-zh.csv](../tests/fixtures/distance-miles-zh.csv) · [distance-km-en.csv](../tests/fixtures/distance-km-en.csv) · [distance-implicit-en.csv](../tests/fixtures/distance-implicit-en.csv) · [distance-no-header.csv](../tests/fixtures/distance-no-header.csv) · [`mileage(km),amount(cny)`](../tests/fixtures/distance-km-cny.csv)

### 끌어놓기와 정확한 값 확인

CSV 파일을 한 번에 하나씩 창에 놓으세요. `Mileage(km),金额`처럼 언어를 섞어도 됩니다. 단위나 통화가 지원되지 않거나 충돌하면 가져오기를 중단하고 기존 데이터를 유지합니다. 셀이나 요약 위에 마우스를 올리면 현재 단위로 환산한 반올림 전 값이 표시됩니다. 순환소수는 분수로 표시합니다.

일반 숫자는 전각과 반각 점·쉼표, 공백, 아포스트로피, 세 자리·네 자리·인도식 그룹을 지원합니다. 수식에는 자릿수 구분 없이 소수점으로 점을 사용하세요. 구분자가 포함된 필드는 `"1,234.56","78,90"`처럼 따옴표로 묶거나 `123,45;67,89`를 사용합니다.

`1,234`처럼 모호한 숫자는 뒤쪽 행까지 포함한 같은 열의 유효한 값, 다른 열, 머리글의 언어와 지역 순으로 판단합니다. 머리글만 있으면 미국 영어는 `1234`, 프랑스어는 `1.234`로 읽습니다.

네 자리씩 구분한 `1，2345.00`은 `12345`입니다. 소수점이 점이고 열 구분자가 쉼표인 Excel에서 이 표기와 `"1,2345.00"`, `12345.00` 모두 숫자로 읽혔습니다. 공유할 때는 구분 없는 `12345.00`을 권장합니다.

- [numbers-four-digit.csv](../tests/fixtures/numbers-four-digit.csv) · [numbers-header-en.csv](../tests/fixtures/numbers-header-en.csv) · [numbers-header-fr.csv](../tests/fixtures/numbers-header-fr.csv)
- [numbers-later.csv](../tests/fixtures/numbers-later.csv) · [numbers-columns.csv](../tests/fixtures/numbers-columns.csv) · [numbers-conflict.csv](../tests/fixtures/numbers-conflict.csv) · [numbers-unknown.csv](../tests/fixtures/numbers-unknown.csv)

Excel은 지역 설정을 따릅니다. 전각 쉼표나 설정과 다른 소수점은 텍스트가 될 수 있습니다. 열이 어긋나면 데이터 → 텍스트/CSV에서 구분자와 지역을 지정하세요.

**예제 및 오류 사례**

- [regional-excel.csv](../tests/fixtures/regional-excel.csv) · [regional-de.csv](../tests/fixtures/regional-de.csv) · [regional-fr.csv](../tests/fixtures/regional-fr.csv) · [regional-fullwidth.csv](../tests/fixtures/regional-fullwidth.csv)
- [regional-groups.csv](../tests/fixtures/regional-groups.csv) · [regional-ambiguous.csv](../tests/fixtures/regional-ambiguous.csv) · [regional-mixed.csv](../tests/fixtures/regional-mixed.csv) · [regional-macao.csv](../tests/fixtures/regional-macao.csv)
- [hover-exact.csv](../tests/fixtures/hover-exact.csv) · [invalid-unit.csv](../tests/fixtures/invalid-unit.csv) · [invalid-currency.csv](../tests/fixtures/invalid-currency.csv) · [conflict-units.csv](../tests/fixtures/conflict-units.csv)

오른쪽 아래 아이콘을 누르면 시스템 설정, 라이트, 다크 순으로 바뀝니다. 언어, 테마와 두 단위 설정을 저장합니다.

### 기간, 차량 별칭 및 내보내기

왼쪽 아래 CSV 메뉴에서 미리 보기를 엽니다. 경고 기준은 양의 정수이며 기본값은 2,000 km입니다. 기본적으로 누락 구간을 포함합니다. 다시 시작하면 차량별로 누락 후 첫 유효 값을 시작점으로 삼고 비용은 제외합니다. 누락 위치가 불분명하면 가져오기를 중단합니다.

확정하면 Windows 계정에 경고 기준, 누락 처리 방식과 평문 별칭이 저장되어 다른 파일에도 적용됩니다. 별칭을 비우고 확정하면 삭제됩니다. 별칭=통합 이름은 전각·반각과 대소문자를 구분하지 않고 중복 검사와 계산 전에 적용됩니다. 여러 차량과 양 끝을 포함한 기간을 선택하고 적용한 뒤 미리 보기를 확인하세요. 빈칸은 전체 기간이며 파일 변경 시 필터가 초기화됩니다.

`2025` · `2025-Q1` · `2025-03` · `2025-03-01` · `2025-03-01..2025-03-15`

`🚗🟰CarA；ＡＢＣ－１２３＝CarA`

기본값은 종료일에 전부 반영합니다. 일할 추정은 이전 계기판 기록일 또는 시작일(📅▶) 다음 날부터 종료일까지 거리와 비용을 나눕니다. 시작일이 없거나 같은 날이면 종료일에 모두 반영합니다. 과거 환율과 배분된 거리 경고는 종료일 기준입니다.

BOM이 있는 UTF-8 CSV에는 원본 행, 환산값, 환율 출처, 경고와 합계가 들어갑니다. 개인정보 보호 모드는 차량 번호, 이름, 별칭, 원본 메모와 행을 제외하며 날짜, 시간과 행 번호는 유지합니다. 함께 쓸 수 있는 숫자 모드는 반영된 내역만 출력하고 단위와 통화를 분리하며 소수점은 점으로, 순환소수는 유효 숫자 약 15자리로 표시합니다.

#### [연도를 넘는 예시](../tests/fixtures/share-days.csv) · km / CNY

누적 주행거리 모드에서 `2025-01`을 입력합니다. 계기판이 100 km에서 500 km로 늘어난 구간은 400 km, 200 CNY입니다. 같은 날 20 km, 10 CNY가 추가됩니다. 종료일 기준 1월 합계는 420 km, 210 CNY입니다. 일별 안분 시 첫 구간의 4분의 3과 두 번째 구간 전체를 반영해 **320 km, 160 CNY**가 됩니다.

가져온 뒤 **CSV → 결과 CSV 내보내기**를 엽니다. 원본 확인에는 일반 보고서를, 스프레드시트 계산에는 숫자 모드를 선택합니다. 개인정보 보호 모드도 함께 쓸 수 있습니다. 원본 열은 전체 계기판 수치와 금액을 유지하므로 안분 합계는 계산된 열로 구하세요.

[days](../tests/fixtures/share-days.csv) · [filter](../tests/fixtures/share-filter.csv) · [languages](../tests/fixtures/share-languages.csv) · [leap](../tests/fixtures/share-leap.csv) · [numbers](../tests/fixtures/share-numbers.csv) · [prefs](../tests/fixtures/share-prefs.csv) · [privacy](../tests/fixtures/share-privacy.csv)

[aliases](../tests/fixtures/view-aliases.csv) · [export](../tests/fixtures/view-export.csv) · [gap](../tests/fixtures/view-gap.csv) · [languages](../tests/fixtures/view-languages.csv) · [limits](../tests/fixtures/view-limits.csv) · [period](../tests/fixtures/view-period.csv)

### 날짜와 시간 통합 및 혼합 단위

`일시,차량,주행 거리,단위,금액,통화` · `📅🕒,🚙,🛣️,📏,💰,💱`

 `2025-01-01 08:30:00` · `2025-01-01T08:30:00+08:00` · `2025-01-01 08:30 PM`

AM/PM과 오전·오후를 지원합니다. 시간대가 있으면 실제 시각순으로 정렬하고 현지 거래일 환율을 씁니다. 누적값은 시간대 유무를 통일하세요. 차량별 하루 거리가 설정값 이상(날짜가 없으면 행별)이거나 누적값을 건너뛰면 경고하며 유효한 행은 유지합니다.

km 또는 mi와 ISO 통화 코드를 쓰세요. 혼합 거리는 km로 통일하며 같은 차량에서 단위 변경 시 초기화해야 합니다. 다른 통화는 환산 후에만 합산합니다. 왼쪽 아래 CSV 메뉴에서 캐시 날짜와 바이트 수를 보고 갱신하거나 확인 후 삭제할 수 있습니다. 갱신 실패 시 기존 값을 유지하고 삭제 시 현재 환율로 돌아갑니다.

[cache](../tests/fixtures/time-cache.csv) · [far](../tests/fixtures/time-far.csv) · [gap](../tests/fixtures/time-gap.csv) · [iso](../tests/fixtures/time-iso.csv) · [languages](../tests/fixtures/time-languages.csv) · [swap](../tests/fixtures/time-swap.csv) · [twelve](../tests/fixtures/time-twelve.csv) · [units](../tests/fixtures/time-units.csv)

### 날짜, 차량 및 비고

`날짜,시간,차량,주행 거리,금액,초기화,비고` · `📅,🕒,🚙,🛣️,💰,🔄,📝`

머리글은 9개 언어, 대소문자, 전각과 반각 및 일반 아이콘을 지원합니다. YYYY-MM-DD와 HH:MM 또는 HH:MM:SS를 사용하세요. 모호한 날짜는 일과 월 순서를 선택합니다. 차량별 시간순으로 누적값을 계산합니다. 예, 1 또는 🔄는 비용을 제외하고 새 시작점을 설정합니다. 차량, 날짜, 시간, 거리, 금액, 초기화로 중복을 판단합니다. 비고에 제외 단어나 ❌, 🚫, ❎가 있으면 행을 건너뜁니다.

왼쪽 아래 CSV 메뉴에서 차량별 건수, 거리, 총비용, 단가를 봅니다. 기본값은 현재 환율입니다. 거래일 모드는 Currency API의 날짜, 환율, 출처를 Windows 사용자별로 저장해 재시작 후에도 오프라인에서 사용합니다. 환산 후 행 번호, 환율과 출처를 확인하세요. 날짜나 환율이 없으면 전체를 원 통화로 표시합니다. 다시 켜면 재시도합니다.

[archive](../tests/fixtures/log-archive.csv) · [clock](../tests/fixtures/log-clock.csv) · [dates](../tests/fixtures/log-dates.csv) · [fleet](../tests/fixtures/log-fleet.csv) · [invalid](../tests/fixtures/log-invalid.csv) · [languages](../tests/fixtures/log-languages.csv) · [reset](../tests/fixtures/log-reset.csv)

[fleet](../tests/fixtures/trip-fleet.csv) · [history](../tests/fixtures/trip-history.csv) · [invalid](../tests/fixtures/trip-invalid.csv) · [match](../tests/fixtures/trip-match.csv) · [mixed](../tests/fixtures/trip-mixed.csv) · [notes](../tests/fixtures/trip-notes.csv)

### 열 매핑과 누적 주행 거리

9개 언어의 거리와 금액 머리글은 순서, 대소문자, 전각과 반각, 일반 아이콘을 인식합니다. 인식되지 않은 추가 열은 무시합니다. 머리글이 없으면 거리, 금액 순서로 두 열만 입력하세요. 반복된 sep 선언은 같아야 합니다. 통화 기호가 모호하면 확인하세요.

왼쪽 아래 CSV 메뉴에서 가져오기 전에 미리 보고 인코딩을 자동 감지하거나 선택합니다. 큰 파일은 백그라운드에서 처리하며 취소할 수 있습니다. 거리와 금액이 같으면 모두 유지하거나 첫 행만 유지합니다.

기본값은 구간 거리입니다. 누적 모드에서는 첫 유효 값을 시작점으로 삼아 해당 비용을 제외합니다. 이후 각 금액은 직전 유효 값과의 차이에 적용합니다. 값은 계속 증가해야 합니다.

UTF-8 · UTF-16 BOM · GBK · Big5 · Shift-JIS · CP949 · Windows-1252 · Windows-1251

 `💰ＡｍＯＵＮＴ（ＣＮＹ），🚗ＭiＬＥＡＧＥ（Ｋｍ）`

[dollar](../tests/fixtures/smart-dollar.csv) · [duplicate-header](../tests/fixtures/smart-duplicate-header.csv) · [duplicates](../tests/fixtures/smart-duplicates.csv) · [extras](../tests/fixtures/smart-extras.csv) · [joined](../tests/fixtures/smart-joined.csv) · [languages](../tests/fixtures/smart-languages.csv) · [legacy-fr](../tests/fixtures/smart-legacy-fr.csv) · [legacy-ja](../tests/fixtures/smart-legacy-ja.csv) · [legacy-ko](../tests/fixtures/smart-legacy-ko.csv) · [legacy-ru](../tests/fixtures/smart-legacy-ru.csv) · [legacy-zh](../tests/fixtures/smart-legacy-zh.csv) · [odometer](../tests/fixtures/smart-odometer.csv) · [progress](../tests/fixtures/smart-progress.csv) · [reverse](../tests/fixtures/smart-reverse.csv) · [rollback](../tests/fixtures/smart-rollback.csv) · [sep-conflict](../tests/fixtures/smart-sep-conflict.csv) · [symbol](../tests/fixtures/smart-symbol.csv)

### CSV 구분 기호와 미리 보기

첫 번째 비어 있지 않은 줄에 `sep=;`를 쓸 수 있습니다. 영문 대소문자와 영문 및 등호의 전각·반각을 구분하지 않습니다. 구분 기호 자체는 정확히 일치해야 합니다. 선언이 없으면 자동 감지합니다. 미리 보기에서 ? 표시를 확인하세요. 왼쪽 아래 CSV 메뉴에서 열마다 소수점과 자릿수 구분 방식을 선택해 원문을 다시 읽을 수 있습니다. 취소하면 이전 데이터를 유지합니다.

같은 머리글은 건너뜁니다. 머리글의 구분 기호나 단위, 통화가 다르면 가져오기를 중단합니다. 여러 줄 필드는 건너뛰고 닫히지 않은 따옴표 뒤의 행은 복구를 시도합니다. 오류에는 줄 번호와 원문, 사유가 페이지당 50개씩 표시됩니다.

가수는 자릿수를 구분하지 않습니다. `1.234e3`과 `1,234×10³`은 1234이고 `=1.234`는 1.234입니다. 반올림하면 0이 되는 양수 금액은 원래 값을 유지하며 `<0.01` 또는 `<1`로 표시합니다.

선언과 수식에 `=`, `＝`, `﹦`, `🟰`를 쓸 수 있습니다. 로컬 Excel은 `sep🟰;`를 데이터 행으로 읽었습니다. [review-sep-emoji.csv](../tests/fixtures/review-sep-emoji.csv)

로컬 Excel 16에서 `sep=;`, `SEP=;`, `SeP=;`는 열을 나눴지만 중국어가 깨졌습니다. 전각 문자는 인식되지 않을 수 있습니다. 목록 구분 기호가 쉼표인 환경에서는 선언 없이 BOM이 있는 UTF-8과 반각 쉼표를 권장합니다.

- **Excel 예제**  [review-sep-none.csv](../tests/fixtures/review-sep-none.csv)
- **가져오기 테스트**  [review-scientific.csv](../tests/fixtures/review-scientific.csv) · [review-columns.csv](../tests/fixtures/review-columns.csv) · [review-repeated.csv](../tests/fixtures/review-repeated.csv) · [review-conflict.csv](../tests/fixtures/review-conflict.csv) · [review-quote.csv](../tests/fixtures/review-quote.csv) · [review-formats.csv](../tests/fixtures/review-formats.csv) · [review-errors.csv](../tests/fixtures/review-errors.csv) · [review-tiny.csv](../tests/fixtures/review-tiny.csv) · [review-multiline.csv](../tests/fixtures/review-multiline.csv)
- **Excel 호환성 비교**  [review-sep.csv](../tests/fixtures/review-sep.csv) · [review-sep-wide.csv](../tests/fixtures/review-sep-wide.csv) · [review-sep-mixed.csv](../tests/fixtures/review-sep-mixed.csv) · [review-sep-upper.csv](../tests/fixtures/review-sep-upper.csv) · [review-sep-case.csv](../tests/fixtures/review-sep-case.csv) · [review-sep-equals.csv](../tests/fixtures/review-sep-equals.csv) · [review-sep-letters.csv](../tests/fixtures/review-sep-letters.csv) · [review-sep-symbol.csv](../tests/fixtures/review-sep-symbol.csv) · [review-sep-none-semi.csv](../tests/fixtures/review-sep-none-semi.csv) · [review-sep-lower.csv](../tests/fixtures/review-sep-lower.csv)

简体中文 → CNY · 繁體中文 → TWD / HKD / MOP · English → USD / GBP / CAD / AUD / EUR / HKD / NZD / SGD / INR · 日本語 → JPY · 한국어 → KRW · Français → EUR / CAD / CHF · Deutsch → EUR / CHF · Español → EUR / MXN · Русский → RUB

입력 통화로 HKD, GBP, CAD, AUD, CHF, MXN도 선택할 수 있습니다. [ExchangeRate-API](https://www.exchangerate-api.com/docs/free) 요청이 실패하거나 시간이 초과되거나 응답이 잘못되면 중국 본토의 [npmmirror](https://npmmirror.com/) 미러에서 [Currency API](https://github.com/fawazahmed0/exchange-api) 환율을 가져옵니다. 요청당 제한 시간은 8초입니다. 백그라운드 HTTPS 요청은 브라우저를 열거나 파일 내용과 경로를 전송하지 않습니다.

오프라인이거나 두 요청이 모두 실패하면 캐시를 우선 사용합니다. 캐시가 없으면 17개 통화의 **2026-12-25 내장 참고 환율**을 사용합니다. 하단에 출처와 날짜를 표시하며 내장값은 캐시에 쓰지 않습니다. 다시 연결되면 자동으로 재시도합니다.

## CSV 형식

행마다 양수인 주행 거리와 0 이상인 금액을 입력하세요. `주행 거리,금액` 머리글은 생략할 수 있습니다. 구분자는 쉼표, 세미콜론, 탭, 전각 쉼표 또는 전각 세미콜론 중 하나로 통일하세요. UTF-8, BOM이 있는 UTF-16, GBK를 지원합니다.

파일 크기는 최대 64MB, 유효한 데이터는 최대 100,000건입니다. 수식, 분수, 지수 표기를 쓸 수 있습니다. 합계 계산은 최대 4,096자리까지 지원합니다. 잘못된 행이나 메모가 불분명한 행은 건너뛰고 행 번호를 표시합니다. 가져오기에 실패하면 기존 자료를 유지합니다. [세부 규칙](README.en.md#csv-reference) · [예제](../test.csv)

## 빌드 및 테스트

Visual Studio에서 [fuel-calc.sln](../fuel-calc.sln)을 엽니다. C++ 데스크톱 개발 도구, MSVC v145, C++/WinRT가 포함된 Windows SDK가 필요합니다. 저장소 루트에서 개발자 명령 프롬프트로 실행하세요.

```cmd
msbuild fuel-calc.sln /p:Configuration=Release /p:Platform=x64
x64\Release\fuel-calc.exe
fuel-calc\Release\CsvTests\csv_import_tests.exe
```

Debug, Release 및 x86, x64를 지원합니다. 테스트에 실패하면 0이 아닌 종료 코드를 반환합니다.

## 향후 개선 아이디어(미구현)

- 같은 이름의 차량이 합쳐지지 않도록 파일이나 차량 그룹별로 별칭 관리.
- 개별 시각과 행 번호 없이 월별 합계만 내보내기.
- 숫자와 긴 식별자에 서로 다른 셀 형식을 지정하는 `.xlsx` 내보내기.
- 시작과 종료 시각이 모두 있으면 시간 또는 분 단위로 안분.
- 개인 설정 초기화 및 가져오기와 내보내기.

## 라이선스

필요에 따라 자유롭게 사용, 수정 및 배포할 수 있습니다.
