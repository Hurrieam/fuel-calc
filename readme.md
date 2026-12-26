# 油费计算器

**简体中文** · [繁體中文](docs/README.zh-TW.md) · [English](docs/README.en.md) · [日本語](docs/README.ja.md) · [한국어](docs/README.ko.md) · [Français](docs/README.fr.md) · [Deutsch](docs/README.de.md) · [Español](docs/README.es.md) · [Русский](docs/README.ru.md)

从 CSV 导入行驶里程和费用，按 **总费用 ÷ 总里程** 计算每公里平均费用。默认填写本次行驶距离，也可选择累计里程表模式。

## 快速开始

1. 每次成功导入时，程序优先识别金额列表头中的币种代码或名称。例如 `里程,金额（USD）` 和 `里程,金额（美元）` 均表示美元。未标注时按表头语言判断，例如 `里程,金额` 对应人民币。没有表头时按 Windows 显示语言判断。导入后可在左下角 **CSV** 菜单手动修改当前文件的原币种，切换界面语言不会覆盖此选择。
2. 点击 **导入 CSV** 选择文件。下方显示平均费用、总里程、总费用和记录数。点击 **打开文件夹** 可定位源文件。
3. 拖动表头中线调整列宽。每栏至少占 25%，缩放窗口会保留比例。

```csv
里程,金额
120.5,80.00
95.3,65.50
```

如果原币种和显示币种都是人民币，这两笔记录合计 **215.8 公里、145.50 元**，平均费用为 **0.67 元/公里**。

**跳过词** — `不准` · `作废` · `错误` · `无效`

任意界面语言都可以导入这九种语言的表头和备注。把备注放在里程或金额后的括号内。说明性备注和跳过词同时出现时，跳过词优先。下方测试文件含 7 条数据，应导入 2 条，标记无效 4 条，备注不明 1 条。 [测试文件](tests/fixtures/annotations-zh-CN.csv)

## 金额与有效数字

| 项目 | 显示规则 | 示例 |
| --- | --- | --- |
| 单笔金额、总费用、每公里平均费用 | 按显示币种四舍五入。日元和韩元取整，其余支持的币种保留两位小数。金额不受四位有效数字限制 | 人民币 `123456.785 → 12,3456.79`，日元 `12.5 → 13` |
| 单笔或总里程小于 10 万（按显示单位） | 公里保留原值，去掉多余的末尾零。无限循环小数以精确分数显示。英里通常最多显示三位小数，不足 0.001 英里时保留精确值 | `99999.98765 → 9,9999.98765`，`=1/3 → 1/3` |
| 单笔或总里程达到 10 万（按显示单位） | 按舍入前的数值判断，使用科学记数法，保留四位有效数字 | `100000 → 1.000×10⁵`，`123456 → 1.235×10⁵` |

换算和汇总使用未舍入的数值。两笔 0.005 元分别显示为 0.01 元，原值相加后总费用为 0.01 元。简繁中文每四位一组。换算后达到 100 万的金额使用万、亿、万亿等单位，缩写最多保留两位小数，有舍入时标 `≈`，例如 `123456789.12 → ≈1.23亿`。超过最大单位的显示范围时使用科学记数法。分组和缩写只用于显示，不改变内存原值或 CSV。

备注中的跳过词不区分全半角和大小写，`ＩＮＶＡＬＩＤ` 和 `ＩnＶＡＬＩＤ` 都会跳过整行。

[amounts-compact.csv](tests/fixtures/amounts-compact.csv) · [annotations-width.csv](tests/fixtures/annotations-width.csv)

## 语言、汇率与外观

右上角语言菜单默认跟随 Windows，未支持的语言回退到英语。**里程使用语言惯用单位**和**金额使用语言惯用币种**默认勾选。取消勾选后分别保留 CSV 的原里程单位和原币种。其他语言默认显示公里。1 英里等于 1.609344 公里，单笔、总里程和单位费用同步换算。

**原里程单位**优先读取里程列的表头，例如 `里程（英里）,金额` 按英里和人民币读取，`mileage(km),amount(cny)` 按公里和人民币读取。支持 `km`、`mi`、各语言的单位名称、大小写和全半角混排。未写单位时按表头语言及地区判断。无表头时按 Windows 显示语言判断。左下角 **CSV** 菜单可分别修改当前文件的原里程单位和原币种。切换界面语言不会重置选择，重新导入时会重新识别，不修改原文件。

英语界面和英文表头默认使用 Windows「国家或地区」对应的币种和里程单位。无表头且系统语言为英语时也适用。英国用英镑和英里，加拿大用加元和公里，澳大利亚用澳元和公里。明确标注的单位和币种分别优先。

NZ → NZD · km / SG → SGD · km / IN → INR · km / GB → GBP · mi / CA → CAD · km / AU → AUD · km / IE → EUR · km / HK → HKD · km / US & 其他地区 → USD · mi

加拿大法语使用加元，瑞士法语和德语使用瑞士法郎，墨西哥西语使用墨西哥比索。繁体中文在香港使用港币，在澳门使用澳门元。这些地区的里程都用公里。

同一个数在瑞士德语中显示为 `1’234’567.89`，在墨西哥西语中显示为 `1,234,567.89`，在印度英语中显示为 `12,34,567.89`。

[distance-miles-zh.csv](tests/fixtures/distance-miles-zh.csv) · [distance-km-en.csv](tests/fixtures/distance-km-en.csv) · [distance-implicit-en.csv](tests/fixtures/distance-implicit-en.csv) · [distance-no-header.csv](tests/fixtures/distance-no-header.csv) · [`mileage(km),amount(cny)`](tests/fixtures/distance-km-cny.csv)

### 拖放、数字格式与精确值

一次可拖入一个 CSV 文件。表头中的单位和币种可以使用不同语言，例如 `Mileage(km),金额`。不支持或互相冲突的标注会停止导入并保留原数据。将鼠标悬停在里程、金额或汇总上，可查看按当前单位换算、未经显示舍入的值。循环小数以精确分数表示。

普通数字支持半角或全角小数点和逗号，以及空格、撇号、三位或四位分组和印度式分组。算式请用点号小数，不加分组。逗号分列时，数字中的半角逗号必须用双引号包住整个字段，例如 `"1,234.56","78,90"`。也可以用分号分列，例如 `123,45;67,89`。

遇到 `1,234` 这样的歧义值时，优先看同一列所有有效记录，再看另一列，最后参考表头语言和地区。后面的记录也有效，跳过的行不参与。只看表头时，美国英语将它读作 `1234`，法语读作 `1.234`。

四位分组 `1，2345.00` 会读作 `12345`。在小数点为点、列分隔符为半角逗号的 Excel 环境中，实测它和 `"1,2345.00"`、`12345.00` 都能读成数值。跨地区交换文件时，推荐不分组的 `12345.00`。

- [numbers-four-digit.csv](tests/fixtures/numbers-four-digit.csv) · [numbers-header-en.csv](tests/fixtures/numbers-header-en.csv) · [numbers-header-fr.csv](tests/fixtures/numbers-header-fr.csv)
- [numbers-later.csv](tests/fixtures/numbers-later.csv) · [numbers-columns.csv](tests/fixtures/numbers-columns.csv) · [numbers-conflict.csv](tests/fixtures/numbers-conflict.csv) · [numbers-unknown.csv](tests/fixtures/numbers-unknown.csv)

Excel 直接打开时按本机设置解释分隔符。小数点为点、分列符为逗号的环境推荐使用 `123.45,67.89` 和带 BOM 的 UTF-8。全角逗号或带引号的逗号小数可能显示为文本。分号文件若分列错误，请用“数据 → 从文本/CSV”指定分隔符和数字区域。

**示例和反例**

- [regional-excel.csv](tests/fixtures/regional-excel.csv) · [regional-de.csv](tests/fixtures/regional-de.csv) · [regional-fr.csv](tests/fixtures/regional-fr.csv) · [regional-fullwidth.csv](tests/fixtures/regional-fullwidth.csv)
- [regional-groups.csv](tests/fixtures/regional-groups.csv) · [regional-ambiguous.csv](tests/fixtures/regional-ambiguous.csv) · [regional-mixed.csv](tests/fixtures/regional-mixed.csv) · [regional-macao.csv](tests/fixtures/regional-macao.csv)
- [hover-exact.csv](tests/fixtures/hover-exact.csv) · [invalid-unit.csv](tests/fixtures/invalid-unit.csv) · [invalid-currency.csv](tests/fixtures/invalid-currency.csv) · [conflict-units.csv](tests/fixtures/conflict-units.csv)

点击右下角图标依次切换跟随系统、日间、夜间。程序记住外观、语言和两项单位偏好。

### 统计时段、车辆别名与导出

从左下角 CSV 菜单打开格式与预览。提醒阈值以公里计，默认 2,000，请输入正整数。累计模式默认跨过断点。选择重新起算后，每辆车在跳过记录后的第一条有效读数只作起点，不计费用。无法定位断点时停止导入。

确认导入后，当前 Windows 用户会跨文件保留阈值、断点策略和明文别名。清空别名并确认可删除映射。用分号分隔「别名=统一名称」，支持全半角、大小写和 🟰。先合并别名再去重、计算。勾选多辆车并填写时段，应用后核对预览。时段含首尾，留空不限，换文件时筛选重置。

`2025` · `2025-Q1` · `2025-03` · `2025-03-01` · `2025-03-01..2025-03-15`

`🚗🟰CarA；ＡＢＣ－１２３＝CarA`

默认按结束日计入整笔。按天估算时，累计读数用上次读数日期，单次里程用「开始日期」或 📅▶。不计起始日，计结束日，里程和费用按重叠天数分摊，历史汇率仍按结束日。提醒按结束日汇总本期分摊的里程。同日或缺少起始日时整笔计入结束日。

CSV 菜单导出带 BOM 的 UTF-8。普通报告含原始行、换算、汇率来源、提醒和汇总。隐私模式移除车牌、车辆名、别名、原始备注及原始行，仍保留日期、时间和行号。数值模式仅列计入的明细，单位和币种分列，小数用点，循环小数约取 15 位有效数字。两种模式可叠加。

#### [跨年分摊示例](tests/fixtures/share-days.csv) · km / CNY

选择累计里程模式，统计时段填 `2025-01`。读数从 100 增至 500 公里，跨年行程共 400 公里、200 CNY。另有同日行程 20 公里、10 CNY。默认按结束日统计，1 月合计 420 公里、210 CNY。勾选「按天估算分摊」后，首段只计 3/4，同日行程全计，合计 **320 公里、160 CNY**。

导入后打开 **CSV → 导出计算结果 CSV**。核对原始行用普通报告，做表格计算用纯数值模式，分享前可再选隐私模式。汇总分摊结果时请用计算后的里程和金额列，原始列仍是完整读数和金额。

[days](tests/fixtures/share-days.csv) · [filter](tests/fixtures/share-filter.csv) · [languages](tests/fixtures/share-languages.csv) · [leap](tests/fixtures/share-leap.csv) · [numbers](tests/fixtures/share-numbers.csv) · [prefs](tests/fixtures/share-prefs.csv) · [privacy](tests/fixtures/share-privacy.csv)

[aliases](tests/fixtures/view-aliases.csv) · [export](tests/fixtures/view-export.csv) · [gap](tests/fixtures/view-gap.csv) · [languages](tests/fixtures/view-languages.csv) · [limits](tests/fixtures/view-limits.csv) · [period](tests/fixtures/view-period.csv)

### 合并日期时间与混合单位

`日期时间,车辆,里程,单位,金额,币种` · `📅🕒,🚙,🛣️,📏,💰,💱`

 `2025-01-01 08:30:00` · `2025-01-01T08:30:00+08:00` · `2025-01-01 08:30 PM`

时间支持 AM/PM、上午/下午等本地写法。带时区时按实际时间排序，交易日仍取原日期。累计模式不要混用带时区和不带时区的记录。每辆车每日达到设定阈值时提醒，无日期则逐条判断。跳过累计读数时会提醒可能漏计费用。提醒不会删除有效记录。

单位列填 km 或 mi，币种列建议填 ISO 代码。混合里程统一为公里后再按偏好显示。同车累计单位改变时必须重置。混合币种先换算再合计，保留原币或缺历史汇率时不跨币种求和。左下角 CSV 菜单可查看历史汇率缓存的日期和数据字节数、刷新或确认清空。刷新失败保留旧值，清空后恢复当前汇率模式。

[cache](tests/fixtures/time-cache.csv) · [far](tests/fixtures/time-far.csv) · [gap](tests/fixtures/time-gap.csv) · [iso](tests/fixtures/time-iso.csv) · [languages](tests/fixtures/time-languages.csv) · [swap](tests/fixtures/time-swap.csv) · [twelve](tests/fixtures/time-twelve.csv) · [units](tests/fixtures/time-units.csv)

### 日期、车辆与备注

`日期,时间,车辆,里程,金额,重置,备注` · `📅,🕒,🚙,🛣️,💰,🔄,📝`

支持九种语言、大小写、全半角和常见图标。推荐 YYYY-MM-DD 和 24 小时制 HH:MM 或 HH:MM:SS。日期有歧义时在预览中选择日/月/年或月/日/年。累计模式按车辆、日期和时间计算，同一时刻按原顺序。重置列填是、1 或 🔄 时，本行只为该车建立起点，不计费用。去重比较车辆、日期、时间、里程、金额和重置标记。备注含跳过词或 ❌、🚫、❎ 时跳过整行。

左下角 CSV 菜单可查看各车记录数、里程、总费用和单位费用。默认用当前汇率。启用交易日汇率后按日期向 Currency API 请求数据，按 Windows 用户保存日期、汇率表和来源，重启后可离线复用。成功换算后可查看逐笔历史汇率、原行号和来源。缺日期或汇率时整表保留原币，重新勾选可重试。

[archive](tests/fixtures/log-archive.csv) · [clock](tests/fixtures/log-clock.csv) · [dates](tests/fixtures/log-dates.csv) · [fleet](tests/fixtures/log-fleet.csv) · [invalid](tests/fixtures/log-invalid.csv) · [languages](tests/fixtures/log-languages.csv) · [reset](tests/fixtures/log-reset.csv)

[fleet](tests/fixtures/trip-fleet.csv) · [history](tests/fixtures/trip-history.csv) · [invalid](tests/fixtures/trip-invalid.csv) · [match](tests/fixtures/trip-match.csv) · [mixed](tests/fixtures/trip-mixed.csv) · [notes](tests/fixtures/trip-notes.csv)

### 按表头导入与累计里程

九种语言的里程和金额列可交换顺序，可混用大小写、全半角和常见图标。未识别的附加列不参与计算。无表头时固定为里程、金额两列。重复的 sep 声明必须一致。币种符号有歧义时请确认原币种。

左下角 CSV 菜单可在导入前打开预览，自动检测或手选编码。大文件在后台解析，进度窗口可取消。相同里程和金额会列出行号，可全部保留或每组只留首条。

默认按单次里程计算。勾选累计里程表后，首条有效读数仅作起点，不计其费用。后续费用对应相邻有效读数之差，读数必须严格递增。请检查跳过的记录，避免漏计费用。

UTF-8 · UTF-16 BOM · GBK · Big5 · Shift-JIS · CP949 · Windows-1252 · Windows-1251

 `💰ＡｍＯＵＮＴ（ＣＮＹ），🚗ＭiＬＥＡＧＥ（Ｋｍ）`

[dollar](tests/fixtures/smart-dollar.csv) · [duplicate-header](tests/fixtures/smart-duplicate-header.csv) · [duplicates](tests/fixtures/smart-duplicates.csv) · [extras](tests/fixtures/smart-extras.csv) · [joined](tests/fixtures/smart-joined.csv) · [languages](tests/fixtures/smart-languages.csv) · [legacy-fr](tests/fixtures/smart-legacy-fr.csv) · [legacy-ja](tests/fixtures/smart-legacy-ja.csv) · [legacy-ko](tests/fixtures/smart-legacy-ko.csv) · [legacy-ru](tests/fixtures/smart-legacy-ru.csv) · [legacy-zh](tests/fixtures/smart-legacy-zh.csv) · [odometer](tests/fixtures/smart-odometer.csv) · [progress](tests/fixtures/smart-progress.csv) · [reverse](tests/fixtures/smart-reverse.csv) · [rollback](tests/fixtures/smart-rollback.csv) · [sep-conflict](tests/fixtures/smart-sep-conflict.csv) · [symbol](tests/fixtures/smart-symbol.csv)

### CSV 分列与预览

首个非空行可写 `sep=;`。字母和等号可混用全半角及大小写，分隔符按原字符匹配。省略声明会自动检测。分列或数字有歧义时，预览中带问号的选项需要确认。左下角 CSV 菜单可按列选择小数点和分组格式，重新解析导入时的原文。取消保留旧数据。

相同单位和币种的重复表头会跳过。表头分列符、单位或币种冲突时停止导入。跨行字段跳过，遇到未闭合引号会尝试恢复后续记录。错误详情按原行号列出原文和原因，每页 50 条。

科学记数法的尾数不分组。`1.234e3` 和 `1,234×10³` 均为 1234，`=1.234` 始终为 1.234。非零金额舍入为零时显示 `<0.01` 或 `<1`，原值不变。

本程序的分隔符声明和算式都支持 `=`、`＝`、`﹦`、`🟰`。本机 Excel 会把 `sep🟰;` 当成数据行。 [review-sep-emoji.csv](tests/fixtures/review-sep-emoji.csv)

本机 Excel 16 实测，半角 `sep=;`、`SEP=;`、`SeP=;` 都能分列，但中文表头可能乱码。全角字母、等号或分隔符可能导致声明变成数据或分列失败。当地列表分隔符为逗号时，建议用带 BOM 的 UTF-8、半角逗号且不写声明。

- **Excel 推荐样例**  [review-sep-none.csv](tests/fixtures/review-sep-none.csv)
- **导入测试**  [review-scientific.csv](tests/fixtures/review-scientific.csv) · [review-columns.csv](tests/fixtures/review-columns.csv) · [review-repeated.csv](tests/fixtures/review-repeated.csv) · [review-conflict.csv](tests/fixtures/review-conflict.csv) · [review-quote.csv](tests/fixtures/review-quote.csv) · [review-formats.csv](tests/fixtures/review-formats.csv) · [review-errors.csv](tests/fixtures/review-errors.csv) · [review-tiny.csv](tests/fixtures/review-tiny.csv) · [review-multiline.csv](tests/fixtures/review-multiline.csv)
- **Excel 兼容性对照**  [review-sep.csv](tests/fixtures/review-sep.csv) · [review-sep-wide.csv](tests/fixtures/review-sep-wide.csv) · [review-sep-mixed.csv](tests/fixtures/review-sep-mixed.csv) · [review-sep-upper.csv](tests/fixtures/review-sep-upper.csv) · [review-sep-case.csv](tests/fixtures/review-sep-case.csv) · [review-sep-equals.csv](tests/fixtures/review-sep-equals.csv) · [review-sep-letters.csv](tests/fixtures/review-sep-letters.csv) · [review-sep-symbol.csv](tests/fixtures/review-sep-symbol.csv) · [review-sep-none-semi.csv](tests/fixtures/review-sep-none-semi.csv) · [review-sep-lower.csv](tests/fixtures/review-sep-lower.csv)

简体中文 → CNY · 繁體中文 → TWD / HKD / MOP · English → USD / GBP / CAD / AUD / EUR / HKD / NZD / SGD / INR · 日本語 → JPY · 한국어 → KRW · Français → EUR / CAD / CHF · Deutsch → EUR / CHF · Español → EUR / MXN · Русский → RUB

原币种还可选择 HKD、GBP、CAD、AUD、CHF 和 MXN。换算时先从 [ExchangeRate-API](https://www.exchangerate-api.com/docs/free) 获取每日人民币汇率表。请求失败、超过 8 秒或数据无效时，自动从国内镜像 [npmmirror](https://npmmirror.com/) 获取 [Currency API](https://github.com/fawazahmed0/exchange-api) 的数据。两个接口各最多等待 8 秒。只在后台通过 HTTPS 请求公开汇率，不打开浏览器，也不上传文件路径或内容。

断网或两个接口均失败时优先使用上次成功的缓存。没有缓存时使用 **2026-12-25 的内置参考汇率**，覆盖全部 17 种币种。底部标明来源和数据日期，内置值不写入缓存。恢复联网后自动重试。汇率仅供参考。

## CSV 格式与限制

表头中的英文字母和币种代码不区分大小写、全角或半角。例如 `ＭＩＬＥＡＧＥ，ＡＭＯＵＮＴ（ＣＮＹ）` 会识别为人民币。为避免 `¥` 等符号产生歧义，建议在金额列使用三字母币种代码。

测试文件使用带 BOM 的 UTF-8 编码。用 Excel 双击查看时，推荐[自动分列版](tests/fixtures/currency-excel.csv)，它保留全角文字和数字，使用半角逗号分列。另有[全角逗号版](tests/fixtures/currency-fullwidth.csv)和[全半角混排版](tests/fixtures/currency-mixed-width.csv)，Excel 可能将每行放在同一个单元格内，程序可直接导入这三种文件。

- 无表头时每行两列，里程大于零，金额大于或等于零。可省略表头。所有界面语言均能识别 `里程,金额`。
- 分隔符可选逗号、分号、制表符、全角逗号或全角分号。同一文件请统一分隔符。支持单行带引号的字段。
- 支持 UTF-8、带 BOM 的 UTF-16 和 GBK。文件上限为 64 MB，最多 10 万 条有效记录。
- 可填写算式、分数、科学记数法和全角数字。用 `=1/3` 避免电子表格把分数识别成日期。汇总计算有 4096 位精度限制。
- 格式错误、标为无效或备注不明的行会跳过并提示行号。导入失败或没有有效行时保留原有数据。可用[示例文件](test.csv)试验。

### 数值输入和异常处理

- 支持 `+`、`-`、`*`、`/` 和括号。除法结果可以精确保存为分数。除以零的表达式无效。汇总时，十进制位数、小数位移和中间对齐受 4096 位限制，超限会明确提示。单行表达式解析不受这项汇总限制。
- 支持 `3.0*10^50`、`3.0×10⁵⁰`、`3.0×10⁻⁵⁰`、全角数字和运算符。也支持键帽数字、`🔟`、`➕`、`➖`、`✖️`、`➗` 和开头的 `🟰`。无法明确判断的符号不会被当作数字标点。
- 支持带圈数字和规范罗马数字。例如 `①零⑨`、`Ⅰ零Ⅸ` 和 `CIX` 均表示 109，`IOIIX` 会被拒绝。
- 可识别的说明性备注会保留对应记录，例如 `100（高速实测）,60（备注）`。含「不准」「作废」「错误」等标记的行会被跳过。支持双引号转义，跨行引号字段及其续行会跳过。
- 记录保存在内存中，成功导入新文件时替换，退出后清除。总里程为零时无法计算平均费用。

可使用[大数与分数](test-big-numbers.csv)、[极端指数](test-large-numbers.csv)、[分号](test-semicolon.csv)、[全角字符](test-fullwidth.csv)和[制表符](test-tab.csv)样例检查导入行为。

## 构建和测试

用 Visual Studio 打开 [fuel-calc.sln](fuel-calc.sln)。需要 C++ 桌面开发工作负载、MSVC v145 和包含 C++/WinRT 的 Windows SDK。以下命令在仓库根目录的 Visual Studio 开发人员命令提示符中运行。

```cmd
msbuild fuel-calc.sln /p:Configuration=Release /p:Platform=x64
x64\Release\fuel-calc.exe
fuel-calc\Release\CsvTests\csv_import_tests.exe
```

支持 Debug、Release 和 x86、x64 组合。测试失败时程序返回非零退出码。

## 后续改进方向（尚未实现）

- 按文件或车队分别保存别名，避免同名车辆误合并。
- 提供仅含月度汇总的隐私导出，去掉逐笔时间和行号。
- 支持原生 `.xlsx` 导出，明确区分数值与长编号，减少地区格式差异造成的误读。
- 起止时间齐全时，允许按小时或分钟分摊。
- 支持恢复默认设置及导入、导出个人偏好。

## 许可

可按需使用、修改和分发本程序。
