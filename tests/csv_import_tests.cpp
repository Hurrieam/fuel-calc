#include "../fuel-calc/fuel.cpp"
#include "../fuel-calc/rates.cpp"
#include <iostream>
#include <sstream>
#include <tuple>
#include <shlobj.h>
#include <string>

#include "../fuel-calc/main.cpp"

static int checks = 0;
static int failures = 0;

static void Expect(bool condition, const char* description) {
	++checks;
	if (!condition) {
		++failures;
		std::cerr << "FAIL: " << description << '\n';
	}
}

static bool ParseNumber(const std::wstring& field, BigDecimal& value, AnnotationResult& note) {
	return ParseNumberWithAnnotation(field, value, note);
}

static bool ParseExpression(const wchar_t* expression, BigDecimal& value) {
	ArithmeticParser parser(expression);
	return parser.Parse(value) && *parser.Position() == 0;
}

static void TestNumberParsing() {
	BigDecimal value;
	AnnotationResult note = AnnotationResult::None;
	Expect(ParseNumber(L"=-(2+3)*4/2", value, note) && value.ToString() == L"-10", "expression precedence and unary signs");
	Expect(ParseNumber(L"1.25e2", value, note) && value.ToString() == L"125", "scientific notation");
	Expect(ParseNumber(L"\uFF1D\uFF08\uFF11\uFF10\uFF10\uFF0B\uFF12\uFF10\uFF09\u00D7\uFF13", value, note) && value.ToString() == L"360", "full-width digits, operators, equals, and parentheses");
	Expect(ParseNumber(L"\uFF11\uFF10\uFF10\uFF0E\uFF15\u00F7\uFF12", value, note) && value.ToString() == L"50.25", "full-width decimal and division sign");
	Expect(ParseNumber(L"\uFF11\uFF45\uFF14\uFF10\uFF10", value, note) && value.ToString().find(L"e400") != std::wstring::npos, "full-width exponent marker and digits are normalized");
	Expect(ParseNumber(L"\uFF112\uFF13", value, note) && value.ToString() == L"123", "full-width and half-width digits may alternate within one number");
	Expect(ParseNumber(L"\uFF112\uFF0B3", value, note) && value.ToString() == L"15", "full-width digits and operator may mix with half-width digits in an expression");
	Expect(ParseNumber(L"\uFF08\uFF11+2\uFF09\u00D7\uFF13", value, note) && value.ToString() == L"9", "full-width and half-width parentheses, digits, and operators mix in expressions");
	const std::wstring expectedLargeDecimal = std::wstring(L"3") + std::wstring(50, L'0');
	Expect(ParseNumber(L"3.0*10^50", value, note) && value.ToString() == expectedLargeDecimal, "ASCII multiplication and caret exponent notation");
	Expect(ParseNumber(L"3.0 * 10 ^ 50", value, note) && value.ToString() == expectedLargeDecimal, "spaces around multiplication and caret exponent notation");
	Expect(ParseNumber(L"3.0\u00D710^50", value, note) && value.ToString() == expectedLargeDecimal, "multiplication sign and ASCII caret exponent notation");
	Expect(ParseNumber(L"\uFF13\uFF0E\uFF10\uFF0A\uFF11\uFF10\uFF3E\uFF15\uFF10", value, note) && value.ToString() == expectedLargeDecimal, "full-width digits, multiplication, and caret exponent notation");
	Expect(ParseNumber(L"3.0\u00D710\u2075\u2070", value, note) && value.ToString() == expectedLargeDecimal, "superscript exponent notation");
	Expect(ParseNumber(L"3.0\u00D710\u207B\u2075\u2070", value, note) && value.ToString() == L"3e-50", "negative superscript exponent notation");
	Expect(!ParseNumber(L"3^50", value, note), "caret powers are limited to base ten scientific notation");
	Expect(ParseNumber(L"10^10001", value, note) && value.ToString() == L"1e10001", "caret exponents beyond the former configured bound are accepted");
	Expect(ParseNumber(L"100\u221225", value, note) && value.ToString() == L"75", "Unicode minus sign");
	Expect(ParseNumber(L"1\uFE0F\u20E3\u2795 2\uFE0F\u20E3\u2716\uFE0F 3\uFE0F\u20E3", value, note) && value.ToString() == L"7",
		"emoji keycap digits, plus, and multiplication with variation selectors are evaluated");
	Expect(ParseNumber(L"(10\u2796 3)\u2797 2", value, note) && value.ToString() == L"3.5", "emoji minus and division are evaluated");
	Expect(ParseNumber(L"3.0\u2715\uFE0F10^50", value, note) && value.ToString() == expectedLargeDecimal,
		"emoji multiplication cross is accepted in scientific notation");
	Expect(ParseNumber(L"\U0001F51F\u2795 1", value, note) && value.ToString() == L"11", "keycap ten emoji is evaluated as ten");
	Expect(ParseNumber(L"0\uFE0F\u20E3\u2795\U0001F51F", value, note) && value.ToString() == L"10", "keycap zero and keycap ten are evaluated");
	Expect(ParseNumber(L"\U0001F7F0 1/3", value, note) && value.ToString() == L"1/3@0", "emoji equals sign is accepted as a leading formula marker");
	Expect(!ParseNumber(L"1\U0001F5385", value, note), "ambiguous diamond emoji is not guessed as a decimal separator");
	Expect(ParseNumber(L"100\uFF08\u9AD8\u901F\u5B9E\u6D4B\uFF09", value, note) && note == AnnotationResult::Informational, "full-width informational annotation");
	Expect(!ParseNumber(L"100\uFF08\u9AD8\u901F\u4E0D\u51C6\uFF09", value, note) && note == AnnotationResult::Reject, "reject marker takes precedence over informational text");
	Expect(!ParseNumber(L"100\uFF08\u6765\u6E90\u4E0D\u660E\uFF09", value, note) && note == AnnotationResult::Unclear, "unclear annotation is rejected");
	Expect(!ParseExpression(L"1/0", value), "division by zero is rejected");
	Expect(ParseExpression(L"1e400+2e400", value) && value.ToString().find(L"3") == 0 && value.ToString().back() == L'0', "addition beyond the double exponent range is exact");
	Expect(ParseExpression(L"1.25e400+2.5e400", value) && value.ToString() == L"3.75e400", "fractional large-number addition is exact");
	Expect(ParseNumber(L"\uFF1D\uFF08\uFF11\uFF0E\uFF12\uFF15\uFF45\uFF14\uFF10\uFF10\uFF0B\uFF12\uFF0E\uFF15\uFF45\uFF14\uFF10\uFF10\uFF09", value, note) && value.ToString() == L"3.75e400", "full-width fractional large-number expression is normalized and evaluated");
	Expect(ParseExpression(L"1e400*2", value) && value.ToString().find(L"2") == 0 && value.ToString().find(L"e400") != std::wstring::npos, "multiplication beyond the double exponent range is exact");
	Expect(ParseExpression(L"1e400/2", value) && value.ToString() == L"5e399", "terminating division beyond the double exponent range remains an exact decimal");
	Expect(ParseExpression(L"0.1+0.2", value) && value.ToString() == L"0.3", "decimal addition is exact rather than binary floating point");
	Expect(ParseExpression(L"99999999999999999999*99999999999999999999", value) &&
		value.ToString() == L"9999999999999999999800000000000000000001", "large integer multiplication is exact");
	Expect(ParseExpression(L"(1e400+1)-1e400", value) && value.ToString() == L"1", "large-number cancellation retains the low-order value");
	Expect(ParseExpression(L"1e-400+1e-401", value) && value.ToString() == L"1.1e-400", "small decimal addition below double range is exact");
	Expect(ParseExpression(L"1/3", value) && value.ToString() == L"1/3@0", "non-terminating division is retained as an exact rational");
	BigDecimal storedFraction;
	Expect(BigDecimal::ParseValue(value.ToString(), storedFraction) && storedFraction.ToString() == L"1/3@0", "stored rational values round-trip without loss");
	Expect(ParseExpression(L"1/3*3", value) && value.ToString() == L"1", "exact recurring quotient remains exact in later arithmetic");
	Expect(ParseExpression(L"1/3+1/3+1/3", value) && value.ToString() == L"1", "repeating decimal additions preserve exactness");
	Expect(ParseExpression(L"1/3", value) && value.ToFixed(6) == L"0.333333", "recurring exact values are rounded only for requested display precision");
	Expect(ParseExpression(L"1e10001*1e10001", value) && value.ToString() == L"1e20002", "exponents beyond the former 10,000 limit are accepted exactly");
	const std::wstring longInteger(1500, L'9');
	const std::wstring expectedLongInteger = L"9." + std::wstring(1499, L'9') + L"e1499";
	Expect(ParseNumber(longInteger, value, note) && value.DecimalOrder() == 1499 && value.ToString() == expectedLongInteger,
		"integers beyond the former 1,024-digit precision limit are retained exactly");
	BigDecimal nine, longProduct;
	Expect(BigDecimal::ParseValue(longInteger, value) && BigDecimal::ParseValue(L"9", nine) &&
		BigDecimal::Multiply(value, nine, longProduct) &&
		longProduct.ToFixed(0) == L"8" + std::wstring(1499, L'9') + L"1",
		"multiplication preserves exact precision across 1,500-digit operands");
	Expect(!ParseNumber(L"1+system(1)", value, note), "unsupported expression syntax is rejected");
	Expect(!ParseNumber(L"NaN", value, note), "NaN literal is rejected");
	Expect(!ParseNumber(L"Infinity", value, note), "infinity literal is rejected");
	Expect(!ParseNumber(L"(1+2", value, note), "unbalanced expression is rejected");
	const std::wstring veryLongInteger(5000, L'9');
	const std::wstring expectedVeryLongInteger = L"9." + std::wstring(4999, L'9') + L"e4999";
	Expect(ParseNumber(veryLongInteger, value, note) && value.DecimalOrder() == 4999 && value.ToString() == expectedVeryLongInteger,
		"numeric fields are accepted beyond the former input-length limit");
	Expect(ParseExpression(L"1e100000", value) && value.ToString() == L"1e100000", "very large positive exponents are retained");
	Expect(ParseExpression(L"1e-100000", value) && value.ToString() == L"1e-100000", "very large negative exponents are retained");
	Expect(ParseExpression(L"1e9223372036854775808", value) && value.ToString() == L"1e9223372036854775808",
		"exponents beyond signed 64-bit range remain representable");
	Expect(ParseExpression(L"1e9223372036854775808*1e9223372036854775808", value) &&
		value.ToString() == L"1e18446744073709551616", "arbitrary-length exponents combine exactly during multiplication");
	Expect(!ParseNumber(L"((((((((((((((((((((((((((((((((1))))))))))))))))))))))))))))))))))))", value, note), "excessive parenthesis nesting is rejected");
}

static void TestCsvDelimitersAndQuoting() {
	Expect(DetectCsvDelimiter(L"mileage,amount\n100,50\n") == L',', "comma delimiter detection");
	Expect(DetectCsvDelimiter(L"mileage;amount\n100;50\n") == L';', "semicolon delimiter detection");
	Expect(DetectCsvDelimiter(L"mileage\tamount\n100\t50\n") == L'\t', "tab delimiter detection");
	Expect(DetectCsvDelimiter(L"\u91CC\u7A0B\uFF0C\u91D1\u989D\n\uFF11\uFF10\uFF10\uFF0C\uFF15\uFF10\n") == 0xFF0C, "full-width comma delimiter detection");
	Expect(DetectCsvDelimiter(L"mileage\uFF1Bamount\n100\uFF1B50\n") == 0xFF1B, "full-width semicolon delimiter detection");
	std::wstring prefixedRows;
	for (int i = 0; i < 1001; ++i) prefixedRows += L"invalid preamble\n";
	prefixedRows += L"mileage;amount\n100;50\n";
	Expect(DetectCsvDelimiter(prefixedRows) == L';', "delimiter detection skips bounded malformed preamble rows");

	std::vector<std::wstring> fields;
	BigDecimal value;
	AnnotationResult note = AnnotationResult::None;
	Expect(ParseCsvFields(L"100;\"50\uFF08\u5907\u6CE8,\u5468\u672B\uFF09\"", L';', fields) && fields.size() == 2 && fields[1] == L"50\uFF08\u5907\u6CE8,\u5468\u672B\uFF09", "quoted alternate-delimiter field preserves embedded comma");
	fields.clear();
	Expect(ParseCsvFields(L"100,\"50\uFF08\u5907\u6CE8 \"\"weekend\"\"\uFF09\"", L',', fields) && fields.size() == 2 && fields[1].find(L"\"weekend\"") != std::wstring::npos, "escaped quotes are decoded");
	fields.clear();
	Expect(ParseCsvFields(L"100\t50", L'\t', fields) && fields.size() == 2 && fields[0] == L"100" && fields[1] == L"50", "tab-separated values are not treated as padding");
	fields.clear();
	Expect(!ParseCsvFields(L"100\t\t50", L'\t', fields), "empty tab-separated column is not collapsed");
	fields.clear();
	Expect(!ParseCsvFields(L"100,50,extra", L',', fields), "extra column is rejected");
	fields.clear();
	Expect(!ParseCsvFields(L"\"100,50", L',', fields), "unclosed quoted field is rejected");
	fields.clear();
	Expect(!ParseCsvFields(L"100\"x,50", L',', fields), "quote in unquoted field is rejected");
	bool inQuotes = false;
	UpdateCsvQuoteState(L"\"100,50", inQuotes);
	Expect(inQuotes, "an unmatched quote marks following physical lines as continuations");
	UpdateCsvQuoteState(L"continuation text", inQuotes);
	Expect(inQuotes, "continuation state remains active until a closing quote");
	UpdateCsvQuoteState(L"closing quote\"", inQuotes);
	Expect(!inQuotes, "a closing quote restores normal record parsing");
	fields.clear();
	Expect(ParseCsvFields(L"\uFF11\uFF10\uFF10\uFF0B\uFF12\uFF10\uFF0C\uFF12\uFF10\u00D7\uFF13", 0xFF0C, fields) && fields.size() == 2 &&
		ParseNumber(fields[0], value, note) && value.ToString() == L"120" && ParseNumber(fields[1], value, note) && value.ToString() == L"60",
		"full-width-delimited row and numeric expressions parse together");
	Expect(DetectHeader({ L"里程", L"金额" }, 0x0409).recognized, "localized header is recognized");
}

static void CheckLocalizedFixture(const std::filesystem::path& path, const std::wstring& contents, LPCWSTR currency) {
	const wchar_t delimiter = DetectCsvDelimiter(contents);
	std::wistringstream stream(contents);
	std::wstring line;
	int lineNumber = 0;
	while (std::getline(stream, line)) {
		++lineNumber;
		std::vector<std::wstring> fields;
		if (!ParseCsvFields(line.c_str(), delimiter, fields) || fields.size() != 2) {
			Expect(false, "localized fixture has exactly two fields per line");
			continue;
		}
		if (lineNumber == 1) {
			const auto header = DetectHeader(fields, 0x0409);
			Expect(header.recognized && !wcscmp(header.currency, currency), "CSV language determines currency independently of UI");
			continue;
		}
		FuelRecord record;
		AnnotationResult first = AnnotationResult::None, second = AnnotationResult::None;
		const bool valid = ParseFuelRecord(fields, record, first, second);
		const bool rejected = first == AnnotationResult::Reject || second == AnnotationResult::Reject;
		const bool unclear = first == AnnotationResult::Unclear || second == AnnotationResult::Unclear;
		bool ok = false;
		if (lineNumber == 2) ok = valid && record.mileage == L"100" && record.amount == L"50";
		else if (lineNumber == 3) ok = valid && record.mileage == L"100" && record.amount == L"30" &&
			first == AnnotationResult::Informational && second == AnnotationResult::Informational;
		else if (lineNumber <= 7) ok = !valid && rejected && !unclear;
		else if (lineNumber == 8) ok = !valid && !rejected && unclear;
		if (!ok) std::wcerr << path << L" UI " << static_cast<DWORD>(lang::current) << L" line " << lineNumber << L'\n';
		Expect(ok, "localized markers classify the expected row in either column");
	}
	Expect(lineNumber == 8, "localized fixture has a header and seven records");
}

static void TestLocalizedCsv() {
	// /FC supplies an absolute source path even when the test runs from another directory.
	const auto fixtures = std::filesystem::path(L"" __FILE__).parent_path() / L"fixtures";
	const auto previous = lang::current;
	static constexpr struct { LPCWSTR locale, currency; } cases[] = {
		{L"zh-CN", L"CNY"}, {L"zh-TW", L"TWD"}, {L"en", L"USD"}, {L"ja", L"JPY"}, {L"ko", L"KRW"},
		{L"fr", L"EUR"}, {L"de", L"EUR"}, {L"es", L"EUR"}, {L"ru", L"RUB"}, {L"width", L"CNY"}
	};
	for (const auto& [locale, currency] : cases) {
		const auto path = fixtures / (std::wstring(L"annotations-") + locale + L".csv");
		std::ifstream input(path, std::ios::binary);
		if (!input) {
			std::wcerr << L"Missing fixture " << path << L'\n';
			Expect(false, "localized CSV fixture exists");
			continue;
		}
		const std::string bytes(std::istreambuf_iterator<char>(input), {});
		std::wstring contents;
		Expect(bytes.starts_with("\xEF\xBB\xBF") && DecodeCsvBytes(bytes, contents), "localized fixture has UTF-8 BOM");
		for (DWORD i = 1; i < static_cast<DWORD>(lang::Language::Count); ++i) {
			lang::current = static_cast<lang::Language>(i);
			CheckLocalizedFixture(path, contents, currency);
		}
	}
	lang::current = previous;
	Expect(DetectHeader({ L" DISTANCE (km) ", L"COÛT (EUR)" }, 0x0409).recognized, "Unicode uppercase header with units");
	Expect(DetectHeader({ L"ПРОБЕГ (км)", L"СУММА (RUB)" }, 0x0409).recognized, "uppercase Russian header");
	Expect(DetectHeader({ L"里程（公里）", L"費用（元）" }, 0x0409).recognized, "traditional Chinese cost alias");
	Expect(!DetectHeader({ L"100(里程)", L"50(金额)" }, 0x0409).recognized, "a data row containing heading words is not a header");
	Expect(ClassifyAnnotation(L"note: avoid tolls") == AnnotationResult::Informational, "void does not match avoid");
	Expect(ClassifyAnnotation(L"高速 ERROR") == AnnotationResult::Reject, "mixed-language rejection has priority");
	Expect(ClassifyAnnotation(L"not valid") == AnnotationResult::Reject, "multiword rejection");
	for (const auto* note : {L"ＩＮＶＡＬＩＤ", L"ＩnＶＡＬＩＤ", L"InＶａLｉＤ", L"ＩnＶaＬiＤ", L"ｎＯｔ　ＶaｌｉＤ", L"ＡＮＮＵＬÉ",
		L"ＵＮＧÜＬＴＩＧ", L"ＩＮＶÁＬＩＤＯ", L"ОшиБКа", L"ＮＯＴＥ：ＶｏＩＤ", L"备注：ＷＲＯＮＧ"}) {
		Expect(ClassifyAnnotation(note) == AnnotationResult::Reject, "mixed-width and case reject marker");
	}
	Expect(ClassifyAnnotation(L"ＮｏＴＥ：ＡＶＯＩＤ tolls") == AnnotationResult::Informational,
		"whole-word matching is preserved after folding width and case");
	Expect(ClassifyAnnotation(L"ＩＮＶＡＬＩＤＡＴＥＤ") == AnnotationResult::Unclear,
		"a longer word does not accidentally match invalid");
}

static void TestRegionalImports() {
	using lang::Language;
	const auto originalLanguage = lang::current;
	const auto originalRegion = lang::region;
	for (const auto& [language, region, expected] : std::vector<std::tuple<Language,LPCWSTR,LPCWSTR>>{
		{Language::German,L"CH",L"1’234’567.89"},{Language::Spanish,L"MX",L"1,234,567.89"},
		{Language::English,L"IN",L"12,34,567.89"},{Language::French,L"CA",L"1\u00a0234\u00a0567,89"}}) {
		lang::current = language;
		lang::region = region;
		Expect(lang::FormatNumbers(L"1234567.89") == expected, "regional grouping and decimal marks");
	}
	lang::current = originalLanguage;
	lang::region = originalRegion;
	for (const auto& [language, region, currency] : std::vector<std::tuple<Language, LPCWSTR, LPCWSTR>>{
		{Language::French,L"CA",L"CAD"},{Language::French,L"CH",L"CHF"},{Language::German,L"CH",L"CHF"},
		{Language::Spanish,L"MX",L"MXN"},{Language::Traditional,L"HK",L"HKD"},{Language::Traditional,L"MO",L"MOP"},
		{Language::English,L"NZ",L"NZD"},{Language::English,L"SG",L"SGD"},{Language::English,L"IN",L"INR"}}) {
		const auto units = fx::LocalUnits(language, region);
		Expect(!units.miles && !wcscmp(units.currency, currency), "regional distance and currency defaults");
		const auto index = static_cast<size_t>(language)-1;
		const auto header = DetectHeader({lang::mileage.translations[index],lang::amountLabel.translations[index]},0x0409,region);
		Expect(header.recognized && !wcscmp(header.currency,currency), "regional header inferred independently of UI");
	}
	for (auto bad : {L"Mileage (m)",L"Mileage (km/mi)",L"Mileage (km) [mi]",L"Mileage(ft)",L"m"}) {
		const auto result = DetectHeader({bad,L"Amount(USD)"},0x0409);
		Expect(result.invalid && !result.recognized, "unknown or conflicting distance");
	}
	for (auto bad : {L"金额（XYZ）",L"金额（USD/CNY）",L"Amount USD EUR",L"Amount (XYZ$)",L"Amount (USD) [CNY]"}) {
		Expect(DetectHeader({L"Mileage (km)",bad},0x0409).invalid, "unsupported or conflicting currency");
	}
	const auto mixed = DetectHeader({L"Mileage(km)", L"金额"},0x0409,L"US");
	Expect(mixed.recognized && !mixed.miles && !wcscmp(mixed.currency,L"CNY"), "mixed headings keep explicit unit and infer currency");
	Expect(DetectCsvDelimiter(L"123,45;67\n") == L';', "decimal comma and no header");
	for (auto [raw, expected] : std::vector<std::pair<std::wstring,std::wstring>>{
		{L"1.234,56",L"1234.56"},{L"1,234.56",L"1234.56"},{L"１２３，４５",L"123.45"},
		{L"1\u202f234,56",L"1234.56"},{L"1\u00a0234,56",L"1234.56"},{L"1 234,56",L"1234.56"},
		{L"1’234.56",L"1234.56"},{L"12,34,567.89",L"1234567.89"},{L"1,2345.67",L"12345.67"},
		{L"12,50（备注）",L"12.50（备注）"},{L"0,005",L"0.005"},{L"1.2+3",L"1.2+3"}})
		Expect(NormalizeRegionalField(raw,0) == NumberStatus::Valid && raw == expected, "normalize valid regional literal");
	for (std::wstring malformed : {L"1,2,3",L"1 23.45",L"1..2",L"1,234'567.89",L"1.234,5,6"})
		Expect(NormalizeRegionalField(malformed,0) == NumberStatus::Invalid, "malformed number rejected");
	std::wstring token = L"1,234", copy = token;
	Expect(NormalizeRegionalField(token,0) == NumberStatus::Ambiguous && token == copy, "do not guess grouping");
	Expect(NormalizeRegionalField(token,L'.') == NumberStatus::Valid && token == L"1234" &&
		NormalizeRegionalField(copy,L',') == NumberStatus::Valid && copy == L"1.234", "ambiguous choices");
	Expect(ValidDropPath(L"C:\\数据\\示例.CSV") && !ValidDropPath(L"a.csv.exe") &&
		!ValidDropPath(L"") && !ValidDropPath(std::wstring(MAX_PATH,L'x') + L".csv"), "CSV drop validation");
	const auto folder = std::filesystem::path(L"" __FILE__).parent_path() / L"fixtures";
	for (const auto& [name, count, distance, cost] : std::vector<std::tuple<LPCWSTR,int,LPCWSTR,LPCWSTR>>{
		{L"regional-de",2,L"1234.56",L"78.9"},{L"regional-fr",3,L"1234.56",L"78.9"},
		{L"regional-fullwidth",2,L"123.45",L"67.89"},{L"regional-groups",2,L"1234.56",L"1234567.89"},
		{L"regional-excel",2,L"123.45",L"67.89"},{L"regional-mixed",1,L"123.45",L"67.89"},
		{L"regional-macao",1,L"120",L"80"},{L"hover-exact",2,L"123456.789",L"12345678.901234"},
		{L"invalid-unit",0,L"",L""},{L"invalid-currency",0,L"",L""},{L"conflict-units",0,L"",L""},
		{L"regional-ambiguous",-1,L"",L""}}) {
		const auto file = folder / (std::wstring(name) + L".csv");
		std::ifstream input(file, std::ios::binary);
		const std::string bytes(std::istreambuf_iterator<char>(input), {});
		std::wstring contents;
		Expect(bytes.starts_with("\xEF\xBB\xBF") && DecodeCsvBytes(bytes,contents), "UTF-8 BOM fixture");
		std::wistringstream stream(contents);
		const auto delimiter = DetectCsvDelimiter(contents);
		std::wstring line;
		std::vector<std::wstring> fields;
		std::getline(stream,line);
		Expect(ParseCsvFields(line.c_str(),delimiter,fields), "parse fixture header");
		const auto header = DetectHeader(fields,0x0409,L"US");
		if (!count) { Expect(header.invalid, "fixture stops on invalid header"); continue; }
		Expect(header.recognized, "valid regional fixture heading");
		int rows = 0;
		while (std::getline(stream,line)) {
			fields.clear();
			if (!ParseCsvFields(line.c_str(),delimiter,fields) || fields.size() != 2) { Expect(false,"two fixture columns"); break; }
			if (count < 0) { Expect(NormalizeRegionalField(fields[0],0)==NumberStatus::Ambiguous,"ambiguous literal before header inference"); break; }
			for (auto& field : fields) Expect(NormalizeRegionalField(field,0)==NumberStatus::Valid,"unambiguous CSV field");
			FuelRecord record;
			AnnotationResult a{}, b{};
			Expect(ParseFuelRecord(fields,record,a,b), "regional fixture row");
			if (!rows++) Expect(record.mileage == distance && record.amount == cost,"expected regional numeric values");
		}
		if (count > 0) Expect(rows == count, "all fixture rows imported");
	}
}

static void TestCsvDecimals() {
	const auto folder = std::filesystem::path(L"" __FILE__).parent_path() / L"fixtures";
	auto run = [](const std::wstring& contents, LPCWSTR region, wchar_t answer, int expectedPrompts,
		LPCWSTR mileage, LPCWSTR amount, int count) {
		const auto delimiter = DetectCsvDelimiter(contents);
		std::wistringstream stream(contents);
		std::wstring line;
		std::vector<FuelRecord> records;
		CsvHeader header{};
		CsvDecimals decimals;
		bool first = true;
		while (std::getline(stream,line)) {
			std::vector<std::wstring> fields;
			if (!ParseCsvFields(line.c_str(), delimiter, fields) || fields.size() != 2) continue;
			if (first) {
				first = false;
				header = DetectHeader(fields,0x0409,region);
				if (header.recognized) continue;
			}
			FuelRecord record;
			AnnotationResult a{}, b{};
			if (decimals.Parse(fields,records.size(),record,a,b)) records.push_back(std::move(record));
		}
		int prompts = 0;
		const bool resolved = decimals.Resolve(records,header,[&](int, const std::wstring&) { ++prompts; return answer; });
		Expect(prompts == expectedPrompts, "resolve once per ambiguous column");
		Expect(resolved == (!expectedPrompts || answer != 0), "cancel unresolved import");
		Expect(records.size() == count, "accepted records in decimal fixture");
		if (resolved && !records.empty()) {
			Expect(records.front().mileage == mileage && records.front().amount == amount, "inferred values match exact decimal strings");
		}
		return records;
	};
	auto fixture = [&](LPCWSTR name) {
		std::ifstream input(folder / (std::wstring(name)+L".csv"), std::ios::binary);
		const std::string bytes(std::istreambuf_iterator<char>(input), {});
		std::wstring contents;
		Expect(bytes.starts_with("\xEF\xBB\xBF") && DecodeCsvBytes(bytes, contents), "decimal fixture UTF-8 BOM");
		return contents;
	};
	run(fixture(L"numbers-header-en"),L"US",0,0,L"1234",L"5678",1);
	run(fixture(L"numbers-header-fr"),L"FR",0,0,L"1.234",L"5.678",1);
	run(fixture(L"regional-ambiguous"),L"FR",0,0,L"1.234",L"5.678",1);
	run(fixture(L"numbers-later"),L"US",0,0,L"1.234",L"5.678",3);
	run(fixture(L"numbers-columns"),L"CN",0,0,L"1.234",L"5678",2);
	run(fixture(L"numbers-conflict"),L"US",L',',1,L"1.234",L"10",3);
	const auto unknown = fixture(L"numbers-unknown");
	run(unknown,L"FR",L'.',2,L"1234",L"5678",2);
	run(unknown,L"US",L',',2,L"1.234",L"5.678",2);
	run(unknown,L"US",0,1,L"",L"",2);
	const auto rows = run(fixture(L"numbers-four-digit"),L"CN",0,0,L"12345",L"12345",5);
	if (rows.size()==5) {
		for (size_t i=0; i<4; ++i) Expect(rows[i].mileage == L"12345" && rows[i].amount == L"12345", "four-digit grouping variants");
		Expect(rows[4].mileage == L"123456789.01" && rows[4].amount == L"123456.78", "repeated groups of four");
	}
	run(L"1，2345.00；10",L"CN",0,0,L"12345",L"10",1);
	run(L"1,234;10\n3;1,25",L"US",0,0,L"1.234",L"10",2);
	run(L"1,234;10\n2.5;20\n3,5;9(INVALID)",L"US",0,0,L"1234",L"10",2);
	run(L"Mileage;Amount\n1,234(invalid);10\n2;20",L"US",0,0,L"2",L"20",1);
	run(L"Strecke;Kosten\n1.234;5,678",L"DE",0,0,L"1234",L"5.678",1);
	run(L"Strecke;Kosten\n1.234;5,678",L"CH",0,0,L"1.234",L"5678",1);
	run(L"km;USD\n1,234;5,678",L"US",L',',2,L"1.234",L"5.678",1);
	run(L"Mileage;Coût\n1,234;5,678",L"FR",0,0,L"1234",L"5.678",1);
	run(L"1,234;10\n2,5;20\n3.50;4\n",L"US",L'.',1,L"1234",L"10",3);
}

static void TestCsvReview() {
	const auto folder = std::filesystem::path(L"" __FILE__).parent_path() / L"fixtures";
	auto sample = [&](LPCWSTR name) {
		CsvInput input{L"",0x0409,L"US",{}};
		std::ifstream file(folder / (std::wstring(L"review-")+name+L".csv"),std::ios::binary);
		const std::string bytes(std::istreambuf_iterator<char>(file), {});
		Expect(bytes.starts_with("\xEF\xBB\xBF") && DecodeCsvBytes(bytes,input.text), "review fixture BOM");
		return input;
	};
	for (auto file : {L"sep", L"sep-upper", L"sep-case", L"sep-equals", L"sep-letters", L"sep-symbol",
		L"sep-none", L"sep-none-semi", L"sep-lower", L"sep-wide", L"sep-mixed", L"sep-emoji"}) {
		auto input = sample(file);
		auto result = ParseCsvInput(input);
		Expect(result.Ready() && !result.header.miles && !wcscmp(result.header.currency,L"CNY") &&
			result.records.size()==1 && result.issues.empty(), "sep widths, case and omission preserve actual heading");
	}
	auto run = [](LPCWSTR text) { return ParseCsvInput({text,0x0409,L"US",{}}); };
	Expect(run(L"\n\"SeP=;\"\r\nMileage (km);Amount (CNY)\n1;2").Ready(), "quoted sep directive");
	for (auto sign : {L"🟰", L"🟰\uFE0F", L"🟰\uFE0E", L"﹦", L"＝", L"="}) {
		const auto formula=run((std::wstring(L"Strecke;Kosten\n")+sign+L"1.234;10").c_str());
		Expect(formula.Ready() && formula.records.front().mileage==L"1.234","formula and directive accept the same equals variants");
		const auto result=run((std::wstring(L"ＳeＰ")+sign+L"，\n1,2345，60").c_str());
		Expect(result.delimiter==L'，' && !result.uncertainDelimiter && result.issues.empty() &&
			result.records.size()==1, "equals variants force declared split even when detection would tie");
	}
	Expect(run(L"sep🟰|\n1|2").fatal==&lang::csvSepError,"emoji declaration validates delimiter");
	Expect(run(L"sep🟰\n1;2").fatal==&lang::csvSepError,"emoji declaration requires a delimiter");
	for (auto text : {L"sep≈;\n1;2",L"sep≠;\n1;2"})
		Expect(run(text).issues.size()==1,"other mathematical symbols are not equals signs");
	Expect(run(L"sep=\t\n1\t2").Ready(), "tab declaration");
	Expect(run(L"sep=|\n1|2").fatal==&lang::csvSepError, "unsupported delimiter declaration");
	Expect(run(L"  ＳeＰ＝;  \n1;2").Ready(), "padded sep");
	Expect(run(L"里程,金额\n1;2\n3;4").fatal==&lang::csvHeaderDelimiter,"do not lose heading with mismatched separator");
	auto power = run(L"Strecke;Kosten\n1,234×10³;10");
	Expect(power.Ready() && power.records.front().mileage==L"1234","decimal comma in scientific notation");
	auto scienceInput=sample(L"scientific");
	scienceInput.options.duplicates=1;
	auto science = ParseCsvInput(scienceInput);
	Expect(science.Ready() && science.records.size()==5, "science and expressions do not trigger format prompts");
	if (science.records.size()==5) {
		for (int i : {0,1,4}) Expect(science.records[i].mileage==L"1234", "scientific mantissa is never grouped");
		for (int i : {2,3}) Expect(science.records[i].mileage==L"1.234", "equals expressions are invariant");
	}
	auto split = sample(L"columns");
	auto uncertain = ParseCsvInput(split);
	Expect(uncertain.uncertainDelimiter && !uncertain.Ready(), "tied full and half width columns require preview");
	split.options.delimiter = L'，';
	split.options.format[0] = CsvFormat::Chinese;
	auto chosen = ParseCsvInput(split);
	Expect(chosen.Ready() && chosen.records.size()==2 && chosen.records[0].mileage==L"12345" &&
		chosen.records[0].amount==L"60", "manual delimiter and four-digit groups");
	Expect(CsvPreview(split,chosen).find(L"12345 mi  |  60")!=std::wstring::npos, "preview shows chosen split");
	auto formats = sample(L"formats");
	auto pending = ParseCsvInput(formats);
	Expect(!pending.Ready() && !pending.unresolved[0].empty() && !pending.unresolved[1].empty(), "separate column ambiguity");
	formats.options.format[0]=CsvFormat::Western;
	formats.options.format[1]=CsvFormat::European;
	const auto parsed=ParseCsvInput(formats);
	Expect(parsed.Ready() && parsed.records[0].mileage==L"1234" && parsed.records[0].amount==L"5.678","independent manual formats");
	formats.options.format[0]=CsvFormat::Comma;
	formats.options.format[1]=CsvFormat::Dot;
	const auto reversed=ParseCsvInput(formats);
	Expect(reversed.Ready() && reversed.records[0].mileage==L"1.234" && reversed.records[0].amount==L"5678","reparse from source text");
	for (auto [format,text] : std::vector<std::pair<CsvFormat,std::wstring>>{
		{CsvFormat::Swiss,L"1’234.56"}, {CsvFormat::Space,L"1 234,56"}, {CsvFormat::Indian,L"1,234.56"},
		{CsvFormat::Western,L"1,234.56"}, {CsvFormat::European,L"1.234,56"}})
		Expect(NormalizeRegionalField(text,0,nullptr,format)==NumberStatus::Valid && text==L"1234.56","manual format");
	auto repeated=ParseCsvInput(sample(L"repeated"));
	Expect(repeated.Ready() && repeated.repeated==1 && repeated.records.size()==2 && repeated.issues.empty(),"equivalent repeated headers");
	auto clash=ParseCsvInput(sample(L"conflict"));
	Expect(!clash.Ready() && clash.fatal==&lang::csvConflict && clash.fatalLine==3,"conflicting units prevent commit");
	Expect(run(L"km;CNY\n1;2\nkm;USD\n2;3").fatal==&lang::csvConflict,"currency conflict alone");
	Expect(run(L"km;CNY\n1;2\nmi;CNY\n2;3").fatal==&lang::csvConflict,"distance conflict alone");
	auto quote=ParseCsvInput(sample(L"quote"));
	Expect(quote.Ready() && quote.records.size()==3 && quote.records.back().mileage==L"103" &&
		quote.issues.size()==1 && quote.issues[0].line.number==3,"recover valid records after a broken quote");
	auto multi=ParseCsvInput(sample(L"multiline"));
	Expect(multi.Ready() && multi.records.size()==2 && multi.issues.size()==1 && multi.records.back().mileage==L"40",
		"do not import a numeric continuation inside a complete multiline field");
	auto errors=sample(L"errors");
	auto issues=ParseCsvInput(errors);
	Expect(issues.Ready() && issues.issues.size()==6 && issues.rejected==1 && issues.unclear==1,"all error rows counted");
	const auto details=CsvReview{errors,issues,true}.Details();
	Expect(details.find(L"#3")!=details.npos && details.find(L"30,-1")!=details.npos &&
		details.find(lang::csvBadKm())!=details.npos && details.find(lang::csvRejected())!=details.npos,"error line, text and reason");
	auto tiny=ParseCsvInput(sample(L"tiny"));
	Expect(tiny.Ready() && tiny.records.size()==3, "tiny amounts fixture");
	BigDecimal v;
	for (auto [literal,places,expected] : std::vector<std::tuple<LPCWSTR,int,LPCWSTR>>{
		{L"0",2,L"0.00"},{L"0.001",2,L"<0.01"},{L"0.005",2,L"0.01"},{L"0.1",0,L"<1"},{L"0.5",0,L"1"}})
		Expect(BigDecimal::ParseValue(literal,v) && v.ToMoney(places)==expected, "sub-unit display respects zero and half-up");
}

static void TestSmartImport() {
	const auto folder=std::filesystem::path(L"" __FILE__).parent_path()/L"fixtures";
	auto sample=[&](LPCWSTR name) {
		CsvInput input{L"",0x0409,L"US",{}};
		std::ifstream file(folder/(std::wstring(L"smart-")+name+L".csv"),std::ios::binary);
		input.bytes=std::string(std::istreambuf_iterator<char>(file),{});
		Expect(input.bytes.starts_with("\xEF\xBB\xBF") && DecodeCsvBytes(input.bytes,input.text),"smart CSV fixture BOM");
		return input;
	};
	for (auto name : {L"reverse",L"languages",L"extras",L"joined"}) {
		auto result=ParseCsvInput(sample(name));
		Expect(result.Ready() && result.issues.empty() && result.records.front().mileage==L"120" &&
			result.records.front().amount==L"50" && !wcscmp(result.header.currency,L"CNY") && !result.header.miles,
			"mapped fields after multilingual reorder");
	}
	auto languages=ParseCsvInput(sample(L"languages"));
	Expect(languages.records.size()==9 && languages.repeated==8 && languages.records.back().amount==L"58","all languages in one file");
	auto extras=ParseCsvInput(sample(L"extras"));
	Expect(extras.records.size()==2 && extras.records.back().mileage==L"150","quoted extra columns");
	auto joined=ParseCsvInput(sample(L"joined"));
	Expect(joined.records.size()==2 && joined.records.back().mileage==L"130","repeated directive remaps order");
	auto conflict=ParseCsvInput(sample(L"sep-conflict"));
	Expect(conflict.fatal==&lang::csvHeaderDelimiter && conflict.fatalLine==4,"stop on changed sep");
	Expect(ParseCsvInput(sample(L"duplicate-header")).fatal==&lang::csvMapping,"repeated money column cannot be guessed");
	auto run=[](LPCWSTR text){return ParseCsvInput({text,0x0409,L"US",{}});};
	Expect(run(L"金额,货币,里程,备注\n50,USD,120,金额").Ready(),"extra metadata does not act as a new header");
	auto icons=run(L"💵,🚗(mi)\n10,123");
	Expect(icons.Ready() && icons.header.miles && !wcscmp(icons.header.currency,L"USD") &&
		icons.records[0].amount==L"10","pictogram-only labels");
	Expect(run(L"金额,里程\n50,120\n里程,金额\n150,60").records.size()==2,"change order between blocks");
	Expect(run(L"金额,里程\n50,120\nAmount(USD),Mileage(mi)\n20,30").fatal==&lang::csvConflict,"reverse mixed units");
	Expect(run(L"日期,金额,里程\n2026-01-01,50,120\n2026-01-02,51").issues.size()==1,"missing trailing cell cannot shift columns");
	auto trip=[&](LPCWSTR name,bool odo=false) {
		CsvInput input{L"",0x0409,L"US",{}};
		std::ifstream file(folder/(std::wstring(L"trip-")+name+L".csv"),std::ios::binary);
		const std::string bytes(std::istreambuf_iterator<char>(file),{});
		Expect(bytes.starts_with("\xEF\xBB\xBF") && DecodeCsvBytes(bytes,input.text),"dated fixture BOM");
		input.options.odometer=odo;
		return ParseCsvInput(input);
	};
	auto fleet=trip(L"fleet",true);
	Expect(fleet.Ready() && fleet.records.size()==3 && fleet.records[0].mileage==L"120" &&
		fleet.records[1].mileage==L"100" && fleet.records[2].mileage==L"90" && fleet.records[2].vehicle==L"b","sort and difference per vehicle");
	Expect(trip(L"match").duplicates==1,"vehicle and date duplicate key");
	Expect(trip(L"notes").rejected==3,"standalone notes and emoji");
	Expect(trip(L"invalid").fatal==&lang::csvMeta,"invalid date blocked");
	Expect(trip(L"mixed").rejected==8,"all languages note columns");
	auto logFile=[&](LPCWSTR name) {
		CsvInput input{L"",0x0409,L"US",{}};
		std::ifstream file(folder/(std::wstring(L"log-")+name+L".csv"),std::ios::binary);
		const std::string bytes(std::istreambuf_iterator<char>(file),{});
		Expect(bytes.starts_with("\xEF\xBB\xBF") && DecodeCsvBytes(bytes,input.text),"log fixture BOM");
		return input;
	};
	auto clockFile=logFile(L"clock");clockFile.options.odometer=true;
	auto sorted=ParseCsvInput(clockFile);
	Expect(sorted.Ready() && sorted.records.size()==2 && sorted.records[0].mileage==L"60" &&
		sorted.records[1].mileage==L"90" && sorted.records[1].clock==L"17:30:00","same-day sorted records");
	auto reset=logFile(L"reset");reset.options.odometer=true;
	auto afterReset=ParseCsvInput(reset);
	Expect(afterReset.Ready() && afterReset.records.size()==3 && afterReset.records[1].mileage==L"100" &&
		afterReset.records[2].mileage==L"70","one vehicle resets without affecting others");
	auto multilingual=logFile(L"languages");multilingual.options.odometer=true;
	auto blocks=ParseCsvInput(multilingual);
	Expect(blocks.Ready() && blocks.records.size()==9 && blocks.issues.empty(),"nine-language time and reset");
	auto dates=logFile(L"dates");
	auto uncertainDate=ParseCsvInput(dates);
	Expect(!uncertainDate.Ready() && uncertainDate.NeedsChoice() && CsvPreview(dates,uncertainDate).find(L"2025-04-03")!=std::wstring::npos,"preview ambiguous date");
	for(int order:{1,2}) {
		dates.options.dateOrder=order;
		auto dated=ParseCsvInput(dates);
		Expect(dated.Ready() && dated.records.size()==2 && dated.records.front().date==(order==1?L"2025-04-03":L"2025-03-04") &&
			!dated.duplicates,"manual day order and time-aware duplicates");
	}
	Expect(ParseCsvInput(logFile(L"invalid")).fatal==&lang::metaInvalid,"bad time rejected");
	g_records=ParseCsvInput(logFile(L"fleet")).records;
	SetDisplayRate(nullptr,L"CNY",L"1",L"1");
	const auto totals=FleetReport(false);
	Expect(totals.size()==2 && totals[0].find(L"100.00 CNY")!=std::wstring::npos && totals[1].find(L"0.80 CNY/km")!=std::wstring::npos,"vehicle totals and average");
	auto timed=[&](LPCWSTR name,bool odo=false) {
		CsvInput input{L"",0x0409,L"US",{}};
		std::ifstream file(folder/(std::wstring(L"time-")+name+L".csv"),std::ios::binary);
		const std::string bytes(std::istreambuf_iterator<char>(file),{});
		Expect(bytes.starts_with("\xEF\xBB\xBF") && DecodeCsvBytes(bytes,input.text),"time fixture BOM");
		input.options.odometer=odo;
		return ParseCsvInput(input);
	};
	auto iso=timed(L"iso",true);
	Expect(iso.Ready() && iso.records.size()==2 && iso.records[0].mileage==L"20" && iso.records[1].mileage==L"10" &&
		iso.records[0].date==L"2025-01-02","absolute ISO order preserves local exchange day");
	auto twelve=timed(L"twelve");
	Expect(twelve.Ready() && twelve.records.size()==3 && twelve.records[0].clock==L"00:00:00" &&
		twelve.records[1].clock==L"12:00:00" && twelve.records[2].clock==L"13:30:00","full-width AM PM noon and midnight");
	auto localTime=timed(L"languages");
	Expect(localTime.Ready() && localTime.records.size()==9 &&
		std::all_of(localTime.records.begin(),localTime.records.end(),[](const auto& r){return r.clock==L"13:30:00" && r.explicitUnit && r.currency==L"CNY";}),"nine localized timestamps and units");
	Expect(TripClock(L"13:00 pm").empty() && TripClock(L"00:00 AM").empty(),"invalid AM PM hours");
	auto gap=timed(L"gap",true);
	Expect(gap.Ready() && gap.warnings.size()==1 && gap.warnings[0].reason==&lang::gap &&
		gap.records.front().mileage==L"220","gap warns and retains distance");
	auto longDay=timed(L"far");
	Expect(longDay.Ready() && longDay.records.size()==3 && longDay.warnings.size()==1 && longDay.warnings[0].line.number==4,"per car per date distance warning");
	Expect(timed(L"swap",true).fatal==&lang::csvConflict,"unit changes require baseline");
	auto units=timed(L"units");
	Expect(units.Ready() && units.records.size()==2 && units.records[1].mileage==L"160.9344" &&
		units.records[1].currency==L"USD" && !units.header.miles,"normalize miles and recognize currency emoji");
	const auto originalKey=fx::historyKey;
	const auto testKey=L"Software\\FuelCalcTest-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
	fx::historyKey=testKey.c_str();
	g_records=trip(L"history").records;
	if(g_records.empty()){Expect(false,"missing history");return;}
	Expect(!fx::StoreDay(L"2024-03-07",LR"({"date":"2024-03-06","cny":{"cny":1,"usd":0.1}})"),"wrong day rejected");
	fx::StoreDay(L"2024-03-06",LR"({"date":"2024-03-06","cny":{"cny":1,"usd":0.1}})");
	Expect(!ApplyHistory(L"CNY",L"USD") && g_records.front().historical.empty(),"no partial conversion");
	fx::StoreDay(L"2024-03-07",LR"({"date":"2024-03-07","cny":{"cny":1,"usd":0.2}})");
	Expect(ApplyHistory(L"CNY",L"USD") && g_records.size()==2 && g_records[0].DisplayAmount()==L"5" &&
		g_records[1].DisplayAmount()==L"12" && g_records[1].amount==L"60","separate dated conversions preserve original");
	g_records=ParseCsvInput(logFile(L"archive")).records;
	fx::SaveDay(L"2024-03-06",LR"({"date":"2024-03-06","cny":{"cny":1,"usd":0.1}})",false);
	fx::SaveDay(L"2024-03-07",LR"({"date":"2024-03-07","cny":{"cny":1,"usd":0.2}})",true);
	fx::Close();
	Expect(ApplyHistory(L"CNY",L"USD") && !fx::HistoryBusy(),"persistent offline history after clearing memory");
	const auto audit=FleetReport(true);
	Expect(audit.size()==2 && audit[0].find(L"cdn.jsdelivr.net")!=std::wstring::npos &&
		audit[1].find(L"currency-api.pages.dev")!=std::wstring::npos && audit[1].find(L"60 → 12")!=std::wstring::npos,"cached conversion source by row");
	size_t cacheBytes=0;
	auto days=fx::CachedDays(cacheBytes);
	Expect(days.size()==2 && cacheBytes>0 && days.front()==L"2024-03-06","cache date and size");
	fx::RefreshDays();
	Expect(fx::HistoryBusy() && fx::pending.size()==2,"refresh cache without deleting valid days");
	fx::ResetHistory();
	g_records=timed(L"cache").records;
	Expect(ApplyHistory(L"CNY",L"USD") && !fx::HistoryBusy(),"old cache stays readable while refresh cancelled");
	g_records=units.records;
	Expect(ApplyHistory(L"CNY",L"USD") && g_records.size()==2 && g_records[0].DisplayAmount()==L"5" &&
		g_records[1].DisplayAmount()==L"5","different currencies same day converted independently");
	auto viewInput=[&](LPCWSTR name,LPCWSTR prefix=L"view-") {
		CsvInput input{L"",0x0409,L"US",{}};
		std::ifstream file(folder/(std::wstring(prefix)+name+L".csv"),std::ios::binary);
		const std::string bytes(std::istreambuf_iterator<char>(file),{});
		Expect(bytes.starts_with("\xEF\xBB\xBF") && DecodeCsvBytes(bytes,input.text),"view fixture BOM");
		return input;
	};
	auto lim=viewInput(L"limits");
	lim.options.limit=L"７０";
	auto exceeded=ParseCsvInput(lim);
	Expect(exceeded.Ready() && exceeded.records.size()==3 && exceeded.warnings.size()==1 &&
		exceeded.warnings.front().line.number==3,"custom threshold per vehicle");
	lim.options.limit=L"0";
	Expect(!ParseCsvInput(lim).Ready(),"invalid threshold");
	auto missing=viewInput(L"gap");
	missing.options.odometer=true;
	auto across=ParseCsvInput(missing);
	Expect(across.Ready() && across.records.size()==3,"bridge gap by default");
	missing.options.restart=true;
	auto restarted=ParseCsvInput(missing);
	Expect(restarted.Ready() && restarted.records.size()==2 && restarted.records[0].mileage==L"60" &&
		restarted.records[1].mileage==L"90" && restarted.warnings.front().reason==&lang::rebase,"restart one vehicle in reverse chronological file");
	currentCsv=missing;
	currentReport=restarted;
	g_records=std::move(currentReport.records);
	std::ostringstream gapReport;
	WriteReport(gapReport,L"CNY",L"");
	std::wstring gapText;
	Expect(DecodeCsvBytes(gapReport.str(),gapText) && gapText.find(lang::rebase())!=gapText.npos &&
		gapText.find(L"2025-01-03,A,180,20")!=gapText.npos,"export restart baseline separately from totals");
	auto periodInput=viewInput(L"period");
	periodInput.options.odometer=true;
	for(auto [value,n]:std::vector<std::pair<LPCWSTR,size_t>>{{L"２０２５－ｑ１",2},{L"2025",3},{L"2025-01",1},{L"2025-01-01..2025-03-31",2}}) {
		periodInput.options.period=value;
		auto periodReport=ParseCsvInput(periodInput);
		Expect(periodReport.Ready() && periodReport.records.size()==n && periodReport.records[0].mileage==L"60","period keeps prior odometer reading");
	}
	periodInput.options.period=L"2025-Q5";
	Expect(ParseCsvInput(periodInput).fatal==&lang::badPeriod,"quarter bounds");
	auto aliasInput=viewInput(L"aliases");
	aliasInput.options.odometer=true;
	aliasInput.options.aliases=L"🚗一号🟰abc-123；ＡＢＣ－１２３＝ｃＡｒＡ";
	auto combined=ParseCsvInput(aliasInput);
	Expect(combined.Ready() && combined.records.size()==2 && combined.records[0].vehicle==L"cara" &&
		combined.records[1].mileage==L"90","alias chain before odometer calculation");
	aliasInput.options.aliases=L"A=B;B=A";
	Expect(ParseCsvInput(aliasInput).fatal==&lang::badAlias,"alias loop rejected");
	auto allLabels=viewInput(L"languages");
	allLabels.options.aliases=L"🚙=Car";
	auto normalized=ParseCsvInput(allLabels);
	Expect(normalized.Ready() && normalized.records.size()==9 && std::all_of(normalized.records.begin(),normalized.records.end(),
		[](const auto& r){return r.vehicle==L"car";}),"nine-language alias mapping");
	currentCsv=viewInput(L"export");
	currentReport=ParseCsvInput(currentCsv);
	g_records=std::move(currentReport.records);
	Expect(ApplyHistory(L"CNY",L"USD"),"export currency conversion");
	SetDisplayRate(nullptr,L"USD",L"1",L"1");
	auto savedLanguage=lang::current;
	for(int i=1;i<static_cast<int>(lang::Language::Count);++i) {
		lang::current=static_cast<lang::Language>(i);
		std::ostringstream stream;
		WriteReport(stream,L"CNY",L"");
		auto bytes=stream.str();
		std::wstring decoded;
		Expect(bytes.starts_with("\xEF\xBB\xBF") && DecodeCsvBytes(bytes,decoded) && decoded.find(L"cdn.jsdelivr.net")!=decoded.npos &&
			decoded.find(lang::csvRejected())!=decoded.npos && decoded.find(L"A, \"\"Blue\"\"")!=decoded.npos &&
			decoded.find(L"5 USD")!=decoded.npos,"localized CSV export, escaped quotes, rate and skip reason");
	}
	lang::current=savedLanguage;
	SetDisplayRate(nullptr,L"CNY",L"1",L"1");
	currentCsv={}; currentReport={};
	Expect(ReportLine({L"=1+2",L"@x"})=="\"'=1+2\",\"'@x\"\r\n","export formula markers as inert text");
	auto share=[&](LPCWSTR name){return viewInput(name,L"share-");};
	auto prefs=share(L"prefs");
	prefs.options.limit=L"１００";
	prefs.options.restart=true;
	prefs.options.aliases=L"🚘🟰CarA；ＡＢＣ－１２３＝CarA";
	prefs.options.period=L"2024";
	prefs.options.selected={L"b"};
	prefs.options.prorate=true;
	Expect(SavePreferences(prefs.options,testKey.c_str()),"save preview preferences");
	prefs.options={};
	LoadPreferences(prefs.options,testKey.c_str());
	Expect(prefs.options.limit==L"100" && prefs.options.restart && !prefs.options.prorate &&
		prefs.options.selected.empty() && prefs.options.period.empty(),"only durable choices restored");
	prefs.options.odometer=true;
	auto resumed=ParseCsvInput(prefs);
	Expect(resumed.records.size()==1 && resumed.records.front().mileage==L"140" &&
		resumed.warnings.size()>=2,"restored aliases, threshold and restart");
	auto fleetInput=share(L"filter");
	fleetInput.options.selected={L"a",L"🚘"};
	fleetInput.options.period=L"２０２５－０１";
	auto january=ParseCsvInput(fleetInput);
	Expect(january.vehicles.size()==3 && january.records.size()==2 && january.records.back().vehicle==L"🚘","multi-selection with month");
	auto trips=share(L"days");
	trips.options.odometer=true;
	trips.options.period=L"2025-01";
	auto whole=ParseCsvInput(trips);
	Expect(whole.records.size()==2 && whole.records.front().mileage==L"400","default end date");
	trips.options.prorate=true;
	auto splitJan=ParseCsvInput(trips);
	Expect(splitJan.records.size()==2 && splitJan.records.front().mileage==L"300" &&
		splitJan.records.front().amount==L"150" && splitJan.records.back().amount==L"10","year boundary and same day");
	trips.options.period=L"2024-12";
	auto splitDec=ParseCsvInput(trips);
	Expect(splitDec.records.size()==1 && splitDec.records.front().mileage==L"100" &&
		splitDec.records.front().amount==L"50" && splitDec.records.front().sourceAmount==L"200","complement and original amount");
	auto leap=share(L"leap");
	leap.options.prorate=true;
	leap.options.period=L"2024-02";
	auto feb=ParseCsvInput(leap);
	Expect(feb.records.size()==1 && feb.records[0].amount==L"30" && feb.records[0].totalDays==3,"leap day via emoji start");
	auto labels=share(L"languages");
	labels.options.prorate=true;
	labels.options.period=L"2025-Q1";
	auto quarter=ParseCsvInput(labels);
	Expect(quarter.records.size()==9 && std::all_of(quarter.records.begin(),quarter.records.end(),
		[](const auto& r){return r.mileage==L"300" && r.amount==L"150";}),"localized start dates across nine languages");
	currentCsv=share(L"privacy");
	currentCsv.options.aliases=L"PRIVATE-PLATE=SecretAlias";
	currentReport=ParseCsvInput(currentCsv);
	g_records=currentReport.records;
	Expect(g_records.size()==1 && g_records.front().vehicle==L"secretalias" && currentReport.issues.size()==1,"privacy sample includes private data");
	for(int i=1;i<static_cast<int>(lang::Language::Count);++i) {
		lang::current=static_cast<lang::Language>(i);
		for(bool numeric:{false,true}) {
			std::ostringstream out;
			WriteReport(out,L"CNY",L"",true,numeric);
			std::wstring data;
			Expect(DecodeCsvBytes(out.str(),data) && data.find(L"PLATE")==data.npos && data.find(L"plate")==data.npos &&
				data.find(L"Secret")==data.npos && data.find(L"secret")==data.npos && data.find(L"2025-01-01")!=data.npos &&
				data.find(L"2025-01-02")==data.npos,"private reports exclude vehicle, alias, notes and rejects");
		}
	}
	lang::current=savedLanguage;
	currentCsv=share(L"numbers");
	currentReport=ParseCsvInput(currentCsv);
	g_records=currentReport.records;
	Expect(g_records.size()==2 && ApplyHistory(L"CNY",L"USD"),"numeric sample historical conversion");
	SetDisplayRate(nullptr,L"USD",L"1",L"1");
	std::ostringstream numericReport;
	WriteReport(numericReport,L"CNY",L"",false,true);
	auto exported=numericReport.str();
	Expect(exported.find("\"100\",\"mi\",\"50\",\"CNY\",\"160.9344\",\"km\",\"5\",\"USD\",\"0.1\"")!=exported.npos,"numeric units, rate and money");
	Expect(exported.find("\"0.333333333333333\",\"km\",\"0.001\"")!=exported.npos,"numeric recurring fraction");
	SetDisplayRate(nullptr,L"CNY",L"1",L"1");
	currentCsv={};currentReport={};g_records.clear();
	Expect(fx::ClearDays() && fx::CachedDays(cacheBytes).empty() && cacheBytes==0 && fx::archive.empty(),"clear isolated cache");
	fx::Close(); g_records.clear();
	fx::historyKey=originalKey;
	RegDeleteKeyW(HKEY_CURRENT_USER,testKey.c_str());
	Expect(run(L"金额,日期\n50,2026").fatal==&lang::csvMapping,"incomplete mapping rejected");
	auto odo=sample(L"odometer");
	odo.options.odometer=true;
	auto result=ParseCsvInput(odo);
	Expect(result.Ready() && result.records.size()==2 && result.records[0].mileage==L"100.25" &&
		result.records[1].mileage==L"120.5" && result.records.front().amount==L"20","odometer exact deltas and zero baseline");
	odo.text=L"10,\n12,3";
	result=ParseCsvInput(odo);
	Expect(result.Ready() && result.records.size()==1 && result.records.front().mileage==L"2","blank baseline cost");
	odo=sample(L"rollback");
	odo.options.odometer=true;
	result=ParseCsvInput(odo);
	Expect(!result.Ready() && result.fatalLine==4 && result.fatal==&lang::csvReadingError,"rollback blocks commit");
	auto dup=sample(L"duplicates");
	result=ParseCsvInput(dup);
	Expect(!result.Ready() && result.duplicates==2 && result.matches.size()==2 && result.matches[0].first==4 &&
		result.matches[0].second==2,"duplicate references include original row numbers");
	dup.options.duplicates=1;
	Expect(ParseCsvInput(dup).records.size()==4,"keep repeated records");
	dup.options.duplicates=2;
	result=ParseCsvInput(dup);
	Expect(result.Ready() && result.records.size()==2 && result.records.back().amount==L"60","omit later matches");
	for (auto name : {L"symbol",L"dollar"}) {
		auto input=sample(name);
		result=ParseCsvInput(input);
		Expect(!result.Ready() && result.uncertainCurrency,"ambiguous currency needs confirmation");
		input.options.currency=fx::codes[3];
		result=ParseCsvInput(input);
		Expect(result.Ready() && !wcscmp(result.header.currency,L"JPY"),"confirmed currency");
	}
	Expect(run(L"Amount($),Mileage\n10,20").Ready(),"US dollar in US context");
	for (auto [name,page] : std::vector<std::pair<LPCWSTR,UINT>>{{L"legacy-ja",932},{L"legacy-ko",949},
		{L"legacy-ru",1251},{L"legacy-fr",1252},{L"legacy-zh",950},{L"languages",CP_UTF8}}) {
		auto input=sample(name);
		const auto original=input.text;
		const auto n=WideCharToMultiByte(page,0,original.data(),static_cast<int>(original.size()),nullptr,0,nullptr,nullptr);
		input.bytes.resize(n);
		WideCharToMultiByte(page,0,original.data(),static_cast<int>(original.size()),input.bytes.data(),n,nullptr,nullptr);
		input.text.clear();
		CsvProgress progress;
		Expect(DecodeInput(input,progress) && input.text==original && input.detectedPage==page,"automatic legacy decoding");
		input.options.page=page;
		result=CsvJob{input}.Parse();
		Expect(result.Ready() && result.records.front().amount==L"50","manual code page and reversed header");
		if (page==932 || page==949) Expect(result.rejected==1,"legacy invalid marker still rejected");
	}
	auto big=sample(L"progress");
	CsvProgress progress;
	progress.cancelled=true;
	Expect(!ParseCsvInput(big,&progress).Ready(),"cancelled parse cannot commit");
	CsvJob job{big};
	job.task=std::async(std::launch::async,[&]{return job.Parse();});
	result=job.task.get();
	Expect(result.Ready() && result.records.size()==3200 && job.progress.percent>=99,"background parse progress");
}

static void TestSourceDistance() {
	static constexpr struct { LPCWSTR region, currency; bool miles; } regions[] = {
		{L"GB", L"GBP", true}, {L"CA", L"CAD", false}, {L"AU", L"AUD", false},
		{L"US", L"USD", true}, {L"IE", L"EUR", false}, {L"HK", L"HKD", false}
	};
	for (const auto& test : regions) {
		const auto regional = fx::LocalUnits(lang::Language::English, test.region);
		Expect(regional.miles == test.miles && !wcscmp(regional.currency, test.currency), "English display follows Windows region");
		const auto implicit = DetectHeader({L"mileage",L"amount"}, 0x0804, test.region);
		const auto none = DetectHeader({L"1",L"10"}, 0x0409, test.region);
		Expect(implicit.recognized && implicit.miles == test.miles && !wcscmp(implicit.currency,test.currency), "implicit English header uses region");
		Expect(!none.recognized && none.miles == test.miles && !wcscmp(none.currency,test.currency), "headerless English system uses region");
		const auto km = DetectHeader({L"mileage(km)",L"amount"}, 0x0409, test.region);
		const auto cny = DetectHeader({L"mileage",L"amount(cny)"}, 0x0409, test.region);
		Expect(!km.miles && !wcscmp(km.currency,test.currency) && cny.miles == test.miles && !wcscmp(cny.currency,L"CNY"),
			"only infer the missing unit or currency");
		std::vector<std::wstring> fields;
		Expect(ParseCsvFields(L"mileage(km),amount(cny)", L',', fields), "parse lowercase compact header");
		const auto explicitUnits = DetectHeader(fields, 0x0409, test.region);
		Expect(explicitUnits.recognized && !explicitUnits.miles && !wcscmp(explicitUnits.currency,L"CNY"), "explicit km and CNY override all regions");
	}
	Expect(!wcscmp(DetectHeader({L"Mileage",L"Amount ($)"},0x0409,L"CA").currency,L"CAD") &&
		!wcscmp(DetectHeader({L"Mileage",L"Amount (US$)"},0x0409,L"AU").currency,L"USD"), "regional and explicit dollar signs");
	const auto previous = lang::current;
	const auto fixtures = std::filesystem::path(L"" __FILE__).parent_path() / L"fixtures";
	static constexpr struct { LPCWSTR file; LANGID system; bool header, miles; LPCWSTR currency; } cases[] = {
		{L"distance-miles-zh.csv", 0x0411, true, true, L"CNY"},
		{L"distance-km-en.csv", 0x0409, true, false, L"USD"},
		{L"distance-km-cny.csv", 0x0409, true, false, L"CNY"},
		{L"distance-implicit-en.csv", 0x0804, true, true, L"USD"},
		{L"distance-no-header.csv", 0x0804, false, false, L"CNY"},
		{L"distance-no-header.csv", 0x0409, false, true, L"USD"}
	};
	for (auto test : cases) {
		std::ifstream input(fixtures / test.file, std::ios::binary);
		const std::string bytes(std::istreambuf_iterator<char>(input), {});
		std::wstring contents;
		Expect(bytes.starts_with("\xEF\xBB\xBF") && DecodeCsvBytes(bytes, contents), "distance CSV has UTF-8 BOM");
		std::wistringstream stream(contents);
		std::wstring line;
		std::vector<std::wstring> fields;
		std::getline(stream, line);
		Expect(ParseCsvFields(line.c_str(), DetectCsvDelimiter(contents), fields), "parse distance fixture");
		for (DWORD i = 1; i < static_cast<DWORD>(lang::Language::Count); ++i) {
			lang::current = static_cast<lang::Language>(i);
			const auto result = DetectHeader(fields, test.system);
			Expect(result.recognized == test.header && result.miles == test.miles &&
				!wcscmp(result.currency, test.currency), "distance and currency detection independent of UI");
			const auto local = DetectHeader({lang::mileage(), lang::amountLabel()}, test.system);
			const auto imperial = DetectHeader({lang::mileHeading(), lang::amountLabel()}, test.system);
			Expect(local.recognized && !local.miles && imperial.recognized && imperial.miles,
				"all localized km and mile headings round-trip");
		}
	}
	lang::current = previous;
	for (auto field : {L"里程 [Ｍi]", L"里程（Miles）", L"里程英里", L"里程 / mi", L"mi", L"里程(マイル)",
		L"里程(마일)", L"里程(Meilen)", L"里程(millas)", L"里程(МИЛЬ)"}) {
		const auto result = DetectHeader({field, L"金额"}, 0x0804);
		Expect(result.recognized && result.miles, "explicit miles override Chinese heading");
	}
	for (auto field : {L"Mileage (kilometres)", L"Mileage [公里]", L"Mileage / KM", L"km", L"Mileage(км)"}) {
		const auto result = DetectHeader({field,L"Amount"}, 0x0409);
		Expect(result.recognized && !result.miles, "explicit km override English heading");
	}
	Expect(!DetectHeader({L"1(mi)", L"10"}, 0x0804).recognized, "annotated data is not a header");
}

static void TestSourceCurrency() {
	const auto previous = lang::current;
	lang::current = lang::Language::Russian;
	const auto fixtures = std::filesystem::path(L"" __FILE__).parent_path() / L"fixtures";
	static constexpr struct { LPCWSTR filename, currency; wchar_t delimiter; } files[] = {
		{L"currency-fullwidth.csv", L"CNY", L'，'},
		{L"currency-excel.csv", L"CNY", L','},
		{L"currency-mixed-width.csv", L"EUR", L'；'}
	};
	for (const auto& file : files) {
		std::ifstream input(fixtures / file.filename, std::ios::binary);
		const std::string bytes(std::istreambuf_iterator<char>(input), {});
		std::wstring contents;
		Expect(bytes.starts_with("\xEF\xBB\xBF") && DecodeCsvBytes(bytes, contents), "currency fixture has a UTF-8 BOM for Excel");
		const wchar_t delimiter = DetectCsvDelimiter(contents);
		Expect(delimiter == file.delimiter, "currency fixture delimiter detected from the file");
		std::wistringstream stream(contents);
		std::wstring line;
		int row = 0;
		while (std::getline(stream, line)) {
			std::vector<std::wstring> fields;
			if (!ParseCsvFields(line.c_str(), delimiter, fields) || fields.size() != 2) {
				Expect(false, "currency fixture must have exactly two columns");
				continue;
			}
			if (row == 0) {
				// Korean Windows and Russian UI must not override explicit CNY or EUR.
				const auto header = DetectHeader(fields, 0x0412);
				Expect(header.recognized && !wcscmp(header.currency, file.currency), "fixture currency wins over header language");
			} else {
				FuelRecord record;
				AnnotationResult first = AnnotationResult::None, second = AnnotationResult::None;
				Expect(ParseFuelRecord(fields, record, first, second) &&
					record.mileage == (row == 1 ? L"120.5" : L"95.3") &&
					record.amount == (row == 1 ? L"80" : L"65.5"), "full-width and mixed-width fixture values");
			}
			++row;
		}
		Expect(row == 3, "one currency header and two data rows");
	}
	for (const auto& [line, expected] : std::vector<std::pair<std::wstring, LPCWSTR>>{
		{L"ＭＩＬＥＡＧＥ，ＡＭＯＵＮＴ（ＣＮＹ）", L"CNY"},
		{L"MILEAGE,AMOUNT(CNY)", L"CNY"},
		{L"ｍｉｌｅａｇｅ，ａｍｏｕｎｔ", L"USD"},
		{L"　ＭiＬeＡgＥ（ｋｍ）　;ＡｍＯＵＮＴ［ｅＵｒ］", L"EUR"},
		{L"里程，金额（ｊＰｙ）", L"JPY"},
		{L"ＭＩＬＥＡＧＥ，ＡＭＯＵＮＴ（人民币）", L"CNY"},
		{L"ＭＩＬＥＡＧＥ，ＡＭＯＵＮＴ（ＲＭＢ）", L"CNY"},
		{L"\"ＭＩＬＥＡＧＥ\",\"ＡＭＯＵＮＴ (ＧＢＰ)\"", L"GBP"} }) {
		std::vector<std::wstring> fields;
		const auto delimiter = DetectCsvDelimiter(line);
		const bool parsed = ParseCsvFields(line.c_str(), delimiter, fields);
		const auto header = DetectHeader(fields, 0x0412);
		Expect(parsed && header.recognized && !wcscmp(header.currency, expected), "mixed width and case in CSV header");
	}
	for (const auto& [system, code] : std::vector<std::pair<LANGID,LPCWSTR>>{
		{0x0804,L"CNY"}, {0x0411,L"JPY"}, {0x0407,L"EUR"}, {0x0410,L"USD"} }) {
		const auto header = DetectHeader({L"100", L"50"}, system);
		Expect(!header.recognized && !wcscmp(header.currency, code), "headerless CSV uses the Windows UI language");
	}
	static constexpr struct { LPCWSTR mileage, amount, expected; } samples[] = {
		{ L"里程", L"金额(usd)", L"USD" }, { L"里程", L"金额（美元）", L"USD" },
		{ L"Mileage", L"Amount [人民币]", L"CNY" }, { L"Mileage", L"Amount (Yuan)", L"CNY" },
		{ L"Distance", L"Coût (£)", L"GBP" }, { L"Strecke", L"Kosten HK$", L"HKD" },
		{ L"里程", L"金額（新台幣）", L"TWD" }, { L"走行距離", L"金額（円）", L"JPY" },
		{ L"Distancia", L"Importe (MXN)", L"MXN" }, { L"Mileage", L"Amount / RMB", L"CNY" },
		{ L"Пробег", L"Сумма (€)", L"EUR" }, { L"里程", L"金额JPY", L"JPY" }
	};
	for (auto& sample : samples) {
		const auto header = DetectHeader({sample.mileage, sample.amount}, 0x0412);
		Expect(header.recognized && !wcscmp(header.currency, sample.expected), "explicit currency overrides language");
	}
	for (size_t i = 0; i < _countof(fx::codes); ++i) {
		const auto byCode = DetectHeader({L"里程", std::wstring(L"金额（") + fx::codes[i] + L"）"}, 0x0411);
		Expect(byCode.recognized && !wcscmp(byCode.currency, fx::codes[i]), "explicit ISO code in header");
		for (auto name : fx::currencyNames[i].translations) {
			const auto named = DetectHeader({L"Mileage", std::wstring(L"Amount (") + name + L")"}, 0x0804);
			if (wcscmp(named.currency, fx::codes[i])) std::wcerr << name << L" -> " << named.currency << L'\n';
			Expect(named.recognized && !wcscmp(named.currency, fx::codes[i]), "localized currency name in header");
		}
	}
	lang::current = lang::Language::Simplified;
	Expect(!wcscmp(fx::CurrencyName(L"CNY"), L"人民币"), "localized currency button");
	lang::current = previous;
}

static void TestRecordBoundariesAndLimits() {
	FuelRecord record = {};
	AnnotationResult mileageNote = AnnotationResult::None;
	AnnotationResult amountNote = AnnotationResult::None;
	Expect(ParseFuelRecord({ L"1", L"0" }, record, mileageNote, amountNote), "positive mileage and zero amount are accepted");
	Expect(!ParseFuelRecord({ L"0", L"10" }, record, mileageNote, amountNote), "zero mileage is rejected");
	Expect(!ParseFuelRecord({ L"-1", L"10" }, record, mileageNote, amountNote), "negative mileage is rejected");
	Expect(!ParseFuelRecord({ L"-1/3", L"10" }, record, mileageNote, amountNote), "negative fractional-expression mileage is rejected");
	Expect(!ParseFuelRecord({ L"1", L"-0.01" }, record, mileageNote, amountNote), "negative amount is rejected");
	Expect(!ParseFuelRecord({ L"1", L"-(1/3)" }, record, mileageNote, amountNote), "negative fractional-expression amount is rejected");
	Expect(!ParseFuelRecord({ L"\uFF0D\uFF11", L"\uFF11" }, record, mileageNote, amountNote), "full-width negative mileage is rejected");
	Expect(!ParseFuelRecord({ L"\uFF11", L"\u2212\uFF10\uFF0E\uFF11" }, record, mileageNote, amountNote), "Unicode negative amount is rejected");
	Expect(ParseFuelRecord({ L"3", L"=1/3" }, record, mileageNote, amountNote) && record.amount == L"1/3@0",
		"Excel-safe leading-equals division expressions import as exact numeric values");
	Expect(ParseFuelRecord({ L"\uFF112\uFF13", L"4\uFF15" }, record, mileageNote, amountNote) &&
		record.mileage == L"123" && record.amount == L"45",
		"CSV records import columns whose digits alternate between full-width and half-width");
	Expect(ParseFuelRecord({ L"1\uFF0B2", L"3\u00D7\uFF14" }, record, mileageNote, amountNote) &&
		record.mileage == L"3" && record.amount == L"12",
		"CSV expressions can mix full-width and half-width numeric operators");
	Expect(ParseFuelRecord({ L"1\uFE0F\u20E3\u2795 2\uFE0F\u20E3\u2716\uFE0F 3\uFE0F\u20E3", L"6\uFE0F\u20E3\u2716\uFE0F 10\uFE0F\u20E3" },
		record, mileageNote, amountNote) && record.mileage == L"7" && record.amount == L"60",
		"CSV records evaluate emoji-encoded arithmetic in both numeric columns");
	Expect(ParseFuelRecord({ L"\u2469\u2468", L"1" }, record, mileageNote, amountNote) && record.mileage == L"109",
		"CSV accepts concatenated circled tens and digits as 109");
	Expect(ParseFuelRecord({ L"\u2460\u96F6\u2468", L"1" }, record, mileageNote, amountNote) && record.mileage == L"109",
		"CSV accepts circled digits mixed with the Chinese zero character");
	Expect(ParseFuelRecord({ L"\u2460\u3007\u2468", L"1" }, record, mileageNote, amountNote) && record.mileage == L"109",
		"CSV accepts circled digits mixed with the ideographic zero");
	Expect(ParseFuelRecord({ L"\u2160\u96F6\u2168", L"1" }, record, mileageNote, amountNote) && record.mileage == L"109",
		"CSV accepts Roman numeral digit symbols mixed with zero");
	Expect(ParseFuelRecord({ L"CIX", L"1" }, record, mileageNote, amountNote) && record.mileage == L"109",
		"CSV evaluates the canonical Roman numeral for 109");
	Expect(ParseFuelRecord({ L"cix", L"1" }, record, mileageNote, amountNote) && record.mileage == L"109",
		"CSV evaluates lowercase canonical Roman numerals for 109");
	Expect(!ParseFuelRecord({ L"IOIIX", L"1" }, record, mileageNote, amountNote),
		"ambiguous or noncanonical Roman-like text is rejected");
	Expect(!ParseFuelRecord({ L"ioiix", L"1" }, record, mileageNote, amountNote),
		"lowercase noncanonical Roman-like text is rejected");
	Expect(!ParseFuelRecord({ L"IIV", L"1" }, record, mileageNote, amountNote), "noncanonical Roman numerals are rejected");
	Expect(ParseFuelRecord({ L"1e1000", L"1e900" }, record, mileageNote, amountNote) &&
		record.mileage.find(L"e1000") != std::wstring::npos, "values beyond double range are retained without narrowing");
	Expect(ParseFuelRecord({ L"1e-400", L"0" }, record, mileageNote, amountNote) &&
		record.mileage.find(L"e-400") != std::wstring::npos, "small values below double range are retained");
	Expect(ParseFuelRecord({ L"3", L"1/3" }, record, mileageNote, amountNote) && record.amount == L"1/3@0",
		"CSV records preserve recurring division exactly for later calculations");
	Expect(IsCsvFileSizeSupported(64ull * 1024 * 1024), "maximum file size is accepted");
	Expect(!IsCsvFileSizeSupported(64ull * 1024 * 1024 + 1), "file above size limit is rejected");
	Expect(IsCsvRecordCountSupported(99999), "last allowed record count is accepted");
	Expect(!IsCsvRecordCountSupported(100000), "record beyond the limit is rejected");
}

static void TestEncodings() {
	std::wstring decoded;
	Expect(DecodeCsvBytes(std::string("\xEF\xBB\xBF" "100,50"), decoded) && decoded == L"100,50", "UTF-8 BOM decoding");
	const std::wstring fullWidthCsv = L"\u91CC\u7A0B,\u91D1\u989D\n\uFF11\uFF0E\uFF10,\uFF12\uFF0E\uFF10\n";
	const int utf8Length = WideCharToMultiByte(CP_UTF8, 0, fullWidthCsv.data(), static_cast<int>(fullWidthCsv.size()), nullptr, 0, nullptr, nullptr);
	std::string fullWidthUtf8("\xEF\xBB\xBF", 3);
	fullWidthUtf8.resize(3 + static_cast<size_t>(utf8Length));
	WideCharToMultiByte(CP_UTF8, 0, fullWidthCsv.data(), static_cast<int>(fullWidthCsv.size()), fullWidthUtf8.data() + 3, utf8Length, nullptr, nullptr);
	Expect(DecodeCsvBytes(fullWidthUtf8, decoded) && decoded == fullWidthCsv, "UTF-8 BOM preserves full-width CSV characters");
	Expect(DecodeCsvBytes(std::string("100,50"), decoded) && decoded == L"100,50", "UTF-8 without BOM decoding");
	std::string utf16le("\xFF\xFE", 2);
	utf16le.append("1\0,\0\x35\0", 6);
	Expect(DecodeCsvBytes(utf16le, decoded) && decoded == L"1,5", "UTF-16 little-endian decoding");
	std::string utf16be("\xFE\xFF", 2);
	utf16be.append("\0" "1" "\0" "," "\0" "5", 6);
	Expect(DecodeCsvBytes(utf16be, decoded) && decoded == L"1,5", "UTF-16 big-endian decoding");
	std::string invalidUtf16("\xFF\xFE", 2);
	invalidUtf16.append("\0\xD8", 2);
	Expect(!DecodeCsvBytes(invalidUtf16, decoded), "unpaired UTF-16 surrogate is rejected");
	std::string oddUtf16("\xFF\xFE", 2);
	oddUtf16.push_back('1');
	Expect(!DecodeCsvBytes(oddUtf16, decoded), "odd-length UTF-16 input is rejected");
	std::string validSurrogatePair("\xFF\xFE", 2);
	validSurrogatePair.append("\x3D\xD8\x00\xDE", 4);
	Expect(DecodeCsvBytes(validSurrogatePair, decoded) && decoded.size() == 2 &&
		decoded[0] == static_cast<wchar_t>(0xD83D) && decoded[1] == static_cast<wchar_t>(0xDE00), "valid UTF-16 surrogate pair is preserved");
	std::string invalidUtf8Bom("\xEF\xBB\xBF\xC0\xAF", 5);
	Expect(!DecodeCsvBytes(invalidUtf8Bom, decoded), "invalid UTF-8 with BOM is rejected");
	std::string gbk("\xD6\xD0", 2);
	Expect(DecodeCsvBytes(gbk, decoded) && decoded == L"\u4E2D", "GBK decoding");
}

static std::wstring GetText(HWND window) {
	WCHAR text[256] = {};
	GetWindowTextW(window, text, static_cast<int>(_countof(text)));
	return text;
}

static void TestCompactAmounts(HWND list) {
	const auto previous = lang::current;
	const auto path = std::filesystem::path(L"" __FILE__).parent_path() / L"fixtures" / L"amounts-compact.csv";
	std::ifstream input(path, std::ios::binary);
	const std::string bytes(std::istreambuf_iterator<char>(input), {});
	std::wstring contents;
	if (!bytes.starts_with("\xEF\xBB\xBF") || !DecodeCsvBytes(bytes, contents)) {
		Expect(false, "compact money fixture has UTF-8 BOM");
		return;
	}
	std::wistringstream stream(contents);
	std::wstring line;
	std::getline(stream, line);
	std::vector<std::wstring> fields;
	Expect(ParseCsvFields(line.c_str(), L',', fields) && !wcscmp(DetectHeader(fields, 0x0409).currency, L"CNY"),
		"money fixture declares CNY");
	g_records.clear();
	while (std::getline(stream, line)) {
		fields.clear();
		FuelRecord record;
		AnnotationResult first = AnnotationResult::None, second = AnnotationResult::None;
		if (ParseCsvFields(line.c_str(), L',', fields) && fields.size() == 2 && ParseFuelRecord(fields, record, first, second))
			g_records.push_back(record);
	}
	const auto original = g_records;
	Expect(g_records.size() == 7, "all large amount rows import");
	ListView_DeleteAllItems(list);
	lang::current = lang::Language::Simplified;
	SetDisplayRate(list, L"CNY", L"1", L"1");
	Expect(AddToListView(list, g_records), "load compact amount rows");
	auto cell = [list](int i) {
		WCHAR text[128] = {};
		ListView_GetItemText(list, i, 1, text, _countof(text));
		return std::wstring(text);
	};
	Expect(cell(0) == L"12,3456.79" && cell(1) == L"99,9999.99", "Chinese grouping after rounding to cents");
	Expect(cell(2) == L"100万" && cell(3) == L"≈123.46万" && cell(4) == L"≈1.23亿" && cell(6) == L"≈1.23万亿",
		"Chinese units and exact versus approximate values");
	static constexpr struct { lang::Language language; LPCWSTR value, mileage, amount; } cases[] = {
		{lang::Language::English,L"≈123.46M",L"12,345.67",L"123,456.79"},
		{lang::Language::Simplified,L"≈1.23亿",L"1,2345.67",L"12,3456.79"},
		{lang::Language::Traditional,L"≈1.23億",L"1,2345.67",L"12,3456.79"},
		{lang::Language::Japanese,L"≈1.23億",L"12,345.67",L"123,456.79"},
		{lang::Language::Korean,L"≈1.23억",L"12,345.67",L"123,456.79"},
		{lang::Language::French,L"≈123,46 M",L"12\u202F345,67",L"123\u202F456,79"},
		{lang::Language::German,L"≈123,46 Mio.",L"12.345,67",L"123.456,79"},
		{lang::Language::Spanish,L"≈123,46 M",L"12.345,67",L"123.456,79"},
		{lang::Language::Russian,L"≈123,46 млн",L"12\u00A0345,67",L"123\u00A0456,79"}
	};
	for (const auto& test : cases) {
		lang::current = test.language;
		Expect(SetDisplayRate(list, L"CNY", L"1", L"1") && cell(4) == test.value,
			"language changes refresh large amounts even without a rate change");
		WCHAR mileage[64] = {};
		ListView_GetItemText(list, 0, 0, mileage, _countof(mileage));
		Expect(std::wstring(mileage) == test.mileage && cell(0) == test.amount, "localized list grouping and decimal separators");
	}
	lang::current = lang::Language::English;
	SetDisplayRate(list, L"USD", L"0.1", L"1");
	Expect(cell(2) == L"100,000.00" && cell(4) == L"≈12.35M", "apply threshold after currency conversion");
	SetDisplayRate(list, L"CNY", L"1", L"1");
	Expect(cell(2) == L"1M", "exact amounts have no approximation sign");
	for (size_t i = 0; i < original.size(); ++i)
		Expect(original[i].amount == g_records[i].amount && original[i].mileage == g_records[i].mileage,
			"formatting preserves original records");
	BigDecimal value;
	Expect(BigDecimal::ParseValue(L"999999999", value) && value.ToMoney(2) == L"≈1B", "carry to the next unit");
	Expect(BigDecimal::ParseValue(L"1e400", value) && value.ToMoney(2) == L"1.000×10⁴⁰⁰", "compact extreme amounts");
	Expect(BigDecimal::ParseValue(L"10000000/3@0", value) && value.ToMoney(2) == L"≈3.33M", "nonterminating compact amount");
	lang::current = previous;
	g_records.clear();
}

static void TestDisplayAndTotals() {
	std::wstring formatted;
	for (const auto* value : { L"0", L"999.9", L"0.01", L"0.009", L"0.0001", L"9.9999", L"-1.23456" }) {
		Expect(FormatListValue(value, formatted) && formatted == value, "retain mileage below 100,000 without padding or rounding");
	}
	Expect(FormatListValue(L"12345.67890123456789", formatted) && formatted == L"12,345.67890123456789", "group only integer digits");
	Expect(lang::FormatNumbers(L"1000 9999.9 10000 99999.99999 1e-10000") == L"1,000 9,999.9 10,000 99,999.99999 1e-10000", "group counts and preserve exponents");
	Expect(FormatListValue(L"1/3@0", formatted) && formatted == L"1/3", "display recurring mileage as an exact fraction");
	Expect(FormatListValue(L"100000", formatted) && formatted == L"1.000×10⁵", "100,000 is the first scientific mileage");
	Expect(FormatListValue(L"123456.78", formatted) && formatted == L"1.235×10⁵", "large mileage uses four significant digits");
	Expect(FormatListValue(L"999950", formatted) && formatted == L"1.000×10⁶", "large mileage carries across an order");
	for (const auto* code : fx::codes) {
		const bool whole = !wcscmp(code, L"JPY") || !wcscmp(code, L"KRW");
		Expect(CurrencyDecimals(code) == (whole ? 0 : 2), "currency minor units");
	}
	BigDecimal money;
	for (const auto& [value, expected] : std::vector<std::pair<std::wstring, std::wstring>>{
		{L"0", L"0.00"}, {L"0.005", L"0.01"}, {L"1.004999", L"1.00"}, {L"1.005", L"1.01"},
		{L"1/6@0", L"0.17"}, {L"99999.999", L"100000.00"}, {L"123456789.875", L"123456789.88"},
		{L"1e-100000", L"0.00"}, {L"1e100000", L"1e100000"} }) {
		Expect(BigDecimal::ParseValue(value, money) && money.ToFixed(2) == expected, "exact half-up currency rounding");
	}
	Expect(BigDecimal::ParseValue(L"123456.5", money) && money.ToFixed(0) == L"123457", "whole currency rounding");
	Expect(FormatListValue(L"1e400", formatted) && formatted == L"1.000\u00D710\u2074\u2070\u2070", "out-of-range values display four significant digits and a superscript exponent");
	Expect(FormatListValue(L"1.23456789e50", formatted) && formatted == L"1.235\u00D710\u2075\u2070", "large decimal values round half-up to four significant digits");
	Expect(FormatListValue(L"9.9999e50", formatted) && formatted == L"1.000\u00D710\u2075\u00B9", "four-digit scientific rounding carries into the exponent");
	const std::wstring longExponent = std::wstring(150, L'9');
	Expect(FormatListValue(L"1e" + longExponent, formatted) && formatted.size() == 158 && formatted.substr(0, 8) == L"1.000\u00D710",
		"scientific notation with an exponent beyond the former display buffer is shown completely");
	std::wstring explorerArguments;
	Expect(BuildExplorerSelectArguments(L"C:\\data\\exports\\fuel file.csv", explorerArguments) &&
		explorerArguments == L"/select,\"C:\\data\\exports\\fuel file.csv\"", "Explorer opens the folder with the imported CSV selected");
	Expect(!BuildExplorerSelectArguments(L"", explorerArguments), "CSV folder action rejects an empty path");
	Expect(!FormatListValue(L"not a number", formatted), "invalid stored values are not displayed");

	HWND resultWindow = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	Expect(resultWindow != nullptr, "hidden result control can be created for calculation test");
	if (resultWindow) {
		g_hStaticResult = resultWindow;
		g_records = { { L"100", L"50" } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"0.50 Yuan/km") != std::wstring::npos, "average uses currency minor units");
		g_records = { { L"3", L"1" } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"0.33 Yuan/km") != std::wstring::npos, "non-terminating average is calculated exactly and rounded only at display");
		g_records = { { L"1e9223372036854775808", L"1e9223372036854775808" } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"totals exceed the supported decimal precision (4,096 digits)") != std::wstring::npos,
			"unbounded exponent inputs remain parseable but are rejected safely in totals calculation");
		g_records = { { std::wstring(1500, L'9'), std::wstring(1500, L'9') } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"Average: 1.00 Yuan/km") != std::wstring::npos,
			"large totals within the calculation limit remain exact");
		g_records = { { std::wstring(kMaxCalculationDigits, L'9'), std::wstring(kMaxCalculationDigits, L'9') } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"Average: 1.00 Yuan/km") != std::wstring::npos,
			"a total at the supported digit limit is accepted");
		g_records = { { std::wstring(kMaxCalculationDigits + 1, L'9'), L"1" } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"totals exceed the supported decimal precision (4,096 digits)") != std::wstring::npos,
			"a total beyond the supported digit limit is rejected with a clear message");
		g_records = { { L"1e4096", L"1" }, { L"1", L"1" } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"totals exceed the supported decimal precision (4,096 digits)") != std::wstring::npos,
			"addition that would expand beyond the supported digit limit is rejected before alignment");
		g_records = { { L"9e4096", L"1" }, { L"1e4096", L"1" } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"totals exceed the supported decimal precision (4,096 digits)") != std::wstring::npos,
			"a carry that expands the scale beyond the limit is caught after bounded addition");
		const std::wstring longDenominator = L"1" + std::wstring(2999, L'1');
		g_records = { { L"1/" + longDenominator + L"@0", std::wstring(3000, L'9') } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"result exceeds the supported decimal precision (4,096 digits)") != std::wstring::npos,
			"division whose exact intermediate products exceed the limit is rejected before division");
		g_records = { { L"1e400", L"2e400" }, { L"1e400", L"2e400" } };
		CalculateAvg(nullptr);
		const std::wstring largeResult = GetText(resultWindow);
		Expect(largeResult.find(L"2.00 Yuan/km") != std::wstring::npos && largeResult.find(L"Total: 2.000\u00D710\u2074\u2070\u2070") != std::wstring::npos,
			"large totals and average are calculated beyond double range");
		g_records = { { L"3e400", L"4e400" }, { L"1e400", L"2e400" }, { L"1e-400", L"0.1" }, { L"360", L"60" }, { L"0.3", L"0.3" }, { L"3.75e400", L"5.625e400" },
			{ L"3e50", L"6e50" }, { L"3e50", L"6e50" }, { L"3e50", L"6e50" }, { L"3e50", L"6e50" }, { L"3e-50", L"6e-50" } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"1.50 Yuan/km") != std::wstring::npos, "big-number CSV fixture with fractional values yields its documented average");
		g_records = { { L"1e400", L"1e-400" } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"<0.01 Yuan/km") != std::wstring::npos, "positive sub-cent average is distinguishable from zero");
		g_records = { { L"1", L"1" }, { L"2", L"2" } };
		CalculateAvg(nullptr);
		const std::wstring ordinaryResult = GetText(resultWindow);
		Expect(ordinaryResult.find(L"Average: 1.00 Yuan/km") != std::wstring::npos &&
			ordinaryResult.find(L"Total: 3km, Cost: 3.00 Yuan") != std::wstring::npos,
			"mileage and monetary values use separate formats");
		lang::current = lang::Language::Simplified;
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow) == L"平均费用：1.00 元/公里 (总里程：3 公里，费用：3.00 元)", "simplified Chinese result");
		lang::current = lang::Language::Traditional;
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow) == L"平均費用：1.00 元/公里 (總里程：3 公里，費用：3.00 元)", "traditional Chinese result");
		for (auto language : { lang::Language::Japanese, lang::Language::Korean, lang::Language::French,
			lang::Language::German, lang::Language::Spanish, lang::Language::Russian }) {
			lang::current = language;
			CalculateAvg(nullptr);
			const auto result = GetText(resultWindow);
			const bool point = language == lang::Language::Japanese || language == lang::Language::Korean;
			Expect(result.starts_with(lang::average()) && result.find(point ? L"1.00" : L"1,00") != std::wstring::npos &&
				result.find(lang::total()) != std::wstring::npos && result.find(point ? L"3.00" : L"3,00") != std::wstring::npos,
				"localized average and totals retain their numeric values");
			WCHAR message[512];
			Expect(swprintf_s(message, lang::summary(), 11, 2, 3, 4, 5) > 0 &&
				std::wstring(message).find(L"11") != std::wstring::npos, "localized import summary");
			const auto filter = lang::filter();
			Expect(wcscmp(filter + wcslen(filter) + 1, L"*.csv") == 0, "localized file filter");
		}
		lang::current = lang::Language::English;
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow) == ordinaryResult, "switching languages preserves the original calculation");
		Expect(SetDisplayRate(nullptr, L"USD", L"0.15", L"0.12"), "valid cross rate");
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow) == L"Average: 1.25 USD/km (Total: 3km, Cost: 3.75 USD)",
			"convert the average and the total without changing distance");
		Expect(!SetDisplayRate(nullptr, L"EUR", L"1", L"0") &&
			!SetDisplayRate(nullptr, L"EUR", L"-1", L"1"), "reject invalid exchange rates");
		Expect(SetDisplayRate(nullptr, L"CNY", L"1", L"0.125"), "convert to CNY");
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"8.00 Yuan/km") != std::wstring::npos, "convert back into yuan");
		SetDisplayRate(nullptr, L"CNY", L"1", L"1");
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow) == ordinaryResult, "switching currencies does not compound rounding");
		g_records = {{ L"50000", L"0.005" }, { L"50000", L"0.005" }};
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow) == L"Average: <0.01 Yuan/km (Total: 1.000×10⁵km, Cost: 0.01 Yuan)",
			"total mileage crosses the threshold and amounts are summed before rounding");
		g_records = {{ L"2", L"101.5" }};
		for (const auto* code : {L"JPY", L"KRW"}) {
			SetDisplayRate(nullptr, code, L"1", L"1");
			CalculateAvg(nullptr);
			Expect(GetText(resultWindow).starts_with(L"Average: 51 ") && GetText(resultWindow).find(L"Cost: 102 ") != std::wstring::npos,
				"JPY and KRW display whole totals and per-km costs");
		}
		SetDisplayRate(nullptr, L"CNY", L"1", L"1");
		g_records = {{L"2", L"12345678.91"}};
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow) == L"Average: ≈6.17M Yuan/km (Total: 2km, Cost: ≈12.35M Yuan)",
			"average and total use the original amount, not the shortened table text");
		Expect(ExactSummary().find(L"6,172,839.455") != std::wstring::npos &&
			ExactSummary().find(L"12,345,678.91") != std::wstring::npos, "summary hover shows exact values");
		Expect(ExactCell(0, 1) == L"12,345,678.91 CNY" && ExactCell(2, 1).empty(), "exact table hover and missing row");
		g_records = {{L"1.609344", L"10"}};
		SetDisplayRate(nullptr, L"USD", L"2", L"1", true);
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow) == L"Average: 20.00 USD/mi (Total: 1 mi, Cost: 20.00 USD)",
			"miles and currency conversion apply independently");
		Expect(ExactCell(0, 0) == L"1 mi" && ExactCell(0, 1) == L"20 USD", "hover follows both conversions");
		SetDisplayRate(nullptr, L"CNY", L"1", L"1", true);
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow) == L"Average: 10.00 Yuan/mi (Total: 1 mi, Cost: 10.00 Yuan)",
			"source currency and local miles");
		SetDisplayRate(nullptr, L"CNY", L"1", L"1");
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"6.21 Yuan/km") != std::wstring::npos && g_records[0].mileage == L"1.609344",
			"toggle back to original kilometres without losing precision");
		Expect(FormatListValue(L"160934.4", formatted, true) && formatted == L"1.000×10⁵",
			"scientific threshold uses displayed miles");
		Expect(FormatListValue(L"100000", formatted, true) && formatted == L"62,137.119",
			"below threshold in miles");
		lang::current = lang::Language::Simplified;
		g_records = {{L"1", L"10"}, {L"2", L"20"}};
		Expect(ExactCell(0, 0).size() > 0, "hover remains available on a new import");
		SetDisplayRate(nullptr, L"CNY", L"1", L"1", false, true);
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow) == L"平均费用：6.21 元/公里 (总里程：4.828032 公里，费用：30.00 元)", "source miles to km and per-km cost");
		SetDisplayRate(nullptr, L"CNY", L"1", L"1", true, true);
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow) == L"平均费用：10.00 元/英里 (总里程：3 英里，费用：30.00 元)", "preserve source miles with localized units");
		Expect(FormatListValue(L"1.123456", formatted, true, true) && formatted == L"1.123456", "native miles retain precision");
		lang::current = lang::Language::English;
		SetDisplayRate(nullptr, L"CNY", L"1", L"1");
		g_records.clear();
		g_hStaticResult = nullptr;
		DestroyWindow(resultWindow);
	}

	INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_LISTVIEW_CLASSES };
	Expect(InitCommonControlsEx(&controls) != FALSE, "ListView common controls initialize");
	HWND list = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_POPUP | LVS_REPORT, 0, 0, 100, 100,
		nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	Expect(list != nullptr, "hidden ListView can be created for output test");
	if (list) {
		LVCOLUMNW column = {};
		WCHAR mileageTitle[] = L"Mileage";
		WCHAR amountTitle[] = L"Amount";
		column.mask = LVCF_TEXT | LVCF_WIDTH;
		column.cx = 80;
		column.pszText = mileageTitle;
		ListView_InsertColumn(list, 0, &column);
		column.pszText = amountTitle;
		ListView_InsertColumn(list, 1, &column);
		std::vector<FuelRecord> displayed = { { L"1e400", L"1e-400" } };
		Expect(AddToListView(list, displayed), "large and small decimal values are inserted into the ListView");
		WCHAR cell[128] = {};
		ListView_GetItemText(list, 0, 0, cell, static_cast<int>(_countof(cell)));
		Expect(std::wstring(cell) == L"1.000\u00D710\u2074\u2070\u2070", "large ListView value displays four significant digits and its full exponent");
		ListView_GetItemText(list, 0, 1, cell, static_cast<int>(_countof(cell)));
		Expect(std::wstring(cell) == L"<0.01", "positive tiny ListView amount");
		Expect(!AddToListView(nullptr, displayed), "invalid ListView handle is reported");
		ListView_DeleteAllItems(list);
		g_records = {{L"100", L"20"}};
		AddToListView(list, g_records);
		Expect(SetDisplayRate(list, L"JPY", L"20", L"1"), "refresh existing amounts");
		ListView_GetItemText(list, 0, 1, cell, _countof(cell));
		Expect(std::wstring(cell) == L"400" && g_records[0].amount == L"20", "do not mutate imported values");
		SetDisplayRate(list, L"CNY", L"1", L"1");
		g_records.clear();
		TestCompactAmounts(list);
		ListView_DeleteAllItems(list);
		g_records = {{L"1", L"10"}};
		SetDisplayRate(list, L"CNY", L"1", L"1");
		Expect(AddToListView(list, g_records), "add original mileage");
		SetDisplayRate(list, L"CNY", L"1", L"1", false, true);
		ListView_GetItemText(list, 0, 0, cell, _countof(cell));
		Expect(std::wstring(cell) == L"1.609344", "manual source change refreshes existing rows");
		SetDisplayRate(list, L"CNY", L"1", L"1");
		ListView_GetItemText(list, 0, 0, cell, _countof(cell));
		Expect(std::wstring(cell) == L"1" && g_records.front().mileage == L"1", "restore source without modifying records");
		g_records.clear();
		DestroyWindow(list);
	}
}

// Exercise the actual async retry logic without touching the user's registry.
static winrt::hstring replies[2], savedRates;
static fx::Request MockFetch(LPCWSTR url) {
	co_return replies[url == fx::endpoints[0] ? 0 : 1];
}
static void CaptureRates(const winrt::hstring& body) { savedRates = body; }

static void TestRates(bool live) {
	winrt::init_apartment();
	const auto now = time(nullptr);
	tm utc{};
	gmtime_s(&utc, &now);
	WCHAR date[16]{};
	wcsftime(date, _countof(date), L"%Y-%m-%d", &utc);
	const winrt::hstring mirror(std::wstring(L"{\"date\":\"") + date +
		LR"(","cny":{"cny":1,"usd":0.14,"twd":4,"jpy":21,"krw":190,"eur":0.13,"rub":12,"hkd":1.1,"gbp":0.11,"cad":0.2,"aud":0.22,"chf":0.12,"mxn":2.5,"mop":1.2,"nzd":0.27,"sgd":0.2,"inr":14}})");
	const winrt::hstring primary(std::wstring(LR"({"result":"success","base_code":"CNY","time_last_update_unix":)") +
		std::to_wstring(now) + LR"(,"rates":{"CNY":1,"USD":0.15,"TWD":4,"JPY":21,"KRW":190,"EUR":0.13,"RUB":12,"HKD":1.1,"GBP":0.11,"CAD":0.2,"AUD":0.22,"CHF":0.12,"MXN":2.5,"MOP":1.2,"NZD":0.27,"SGD":0.2,"INR":14}})");
	Expect(!fx::MirrorDate(L"2025-02-29") && fx::MirrorDate(L"2024-02-29") &&
		!fx::MirrorDate(L"2024-13-01") && !fx::MirrorDate(L"2024-01-0x"), "strict mirror dates");
	replies[0] = L"{\"result\":\"error\"}";
	replies[1] = mirror;
	Expect(fx::Begin(0, MockFetch) && !fx::PollRequest(MockFetch, CaptureRates) && fx::source == 1,
		"invalid primary response starts fallback without ending the refresh");
	Expect(fx::PollRequest(MockFetch, CaptureRates) && savedRates == mirror && fx::rates &&
		fx::ReadRate(fx::rates, L"USD") == 0.14, "mirror success saves validated rates");
	fx::rates = nullptr;
	Expect(fx::Accept(savedRates, true) && fx::cached && fx::updated == fx::MirrorDate(date), "restore mirror cache and UTC date");
	replies[1] = winrt::hstring(std::wstring(L"{\"date\":\"") + date + L"\",\"cny\":{\"cny\":1}}");
	Expect(fx::Begin(0, MockFetch) && !fx::PollRequest(MockFetch, CaptureRates) &&
		fx::PollRequest(MockFetch, CaptureRates) && !fx::request && fx::cached && savedRates == mirror &&
		fx::rates && fx::ReadRate(fx::rates, L"USD") == 0.14, "both sources fail without replacing valid cached rates");
	replies[0] = primary;
	Expect(fx::Begin(0, MockFetch) && fx::PollRequest(MockFetch, CaptureRates) && fx::source == 0 &&
		savedRates == primary && !fx::cached, "primary succeeds without contacting mirror");
	Expect(fx::Accept(primary, true) && fx::cached, "legacy primary cache still loads");
	auto older = std::wstring(mirror);
	older.replace(9, 10, L"2000-01-01");
	Expect(!fx::Accept(winrt::hstring(older), true), "older mirror cannot replace newer data");
	fx::loaded = true; // Never read the user's registry in tests.
	fx::nextAttempt = 0;
	const auto offline = [] { return false; };
	const auto cached = fx::GetQuote(L"CNY", L"USD", offline);
	Expect(!fx::request && cached.available && cached.status.find(date) != std::wstring::npos &&
		cached.status.find(lang::cached()) != std::wstring::npos, "offline uses dated cache without HTTP");
	fx::rates = nullptr;
	for (auto code : fx::codes) {
		const auto fallback = fx::GetQuote(code, wcscmp(code,L"USD") ? L"USD" : L"CNY", offline);
		Expect(!fx::request && fallback.available && fallback.status.find(L"2026-12-25") != std::wstring::npos &&
			fallback.attribution.find(lang::builtIn()) != std::wstring::npos && !fx::rates &&
			fx::checkConnectionAt, "offline without cache uses labeled built-in rates without persisting them");
	}
	Expect(fx::CheckConnection([] { return true; }) && !fx::checkConnectionAt, "reconnection enables refresh");
	if (live) {
		fx::updated = 0;
		fx::rates = nullptr;
		savedRates.clear();
		replies[0] = L"not JSON";
		fx::Begin(0, MockFetch);
		while (!fx::PollRequest(fx::Fetch, CaptureRates)) Sleep(50);
		Expect(fx::rates && !savedRates.empty() && fx::Accept(savedRates, true), "live mirror after simulated primary failure");
	}
	fx::Close();
}

// Exercise native drop and hover handlers in a hidden window. No network or
// user setting writes are needed for the test.
static void TestWindowImport() {
	const auto previous = lang::current;
	fx::loaded = true;
	fx::nextAttempt = time(nullptr) + 3600;
	WNDCLASSW cls{};
	cls.lpfnWndProc = WndProc;
	cls.hInstance = GetModuleHandle(nullptr);
	cls.lpszClassName = L"FuelCalcImportRegression";
	RegisterClassW(&cls);
	HWND wnd = CreateWindowW(cls.lpszClassName,L"",WS_OVERLAPPEDWINDOW,0,0,800,500,
		nullptr,nullptr,cls.hInstance,nullptr);
	Expect(wnd && g_tip && (GetWindowLongPtr(wnd,GWL_EXSTYLE) & WS_EX_ACCEPTFILES), "window accepts file drops");
	if (!wnd) return;
	g_localCurrency = g_localDistance = 0;
	lang::region = L"US";
	g_preference = lang::Language::English;
	ApplyLanguage(wnd);
	const auto path = (std::filesystem::path(L"" __FILE__).parent_path() / L"fixtures" / L"hover-exact.csv").wstring();
	const size_t bytes = (path.size()+1)*sizeof(wchar_t);
	auto drop = GlobalAlloc(GHND, sizeof(DROPFILES) + bytes + sizeof(wchar_t));
	auto info = static_cast<DROPFILES*>(GlobalLock(drop));
	if (!info) { Expect(false, "allocate test drop"); DestroyWindow(wnd); return; }
	info->pFiles = sizeof(DROPFILES);
	info->fWide = TRUE;
	memcpy(info+1, path.c_str(), bytes);
	GlobalUnlock(drop);
	auto previousKey=csvSettingsKey;
	csvSettingsKey=L"Software\\FuelCalcTest-Empty";
	SendMessage(wnd, WM_DROPFILES, reinterpret_cast<WPARAM>(drop), 0);
	csvSettingsKey=previousKey;
	Expect(g_records.size()==2 && g_source==L"USD" && !g_sourceMiles && ListView_GetItemCount(g_hListData)==2,
		"WM_DROPFILES imports both records and CSV metadata");
	auto hover = [](HWND hwnd, int x, int y) {
		g_tipText.clear();
		SendMessage(hwnd, WM_MOUSEMOVE, 0, MAKELPARAM(x,y));
		SendMessage(hwnd, WM_MOUSEHOVER, 0, MAKELPARAM(x,y));
		Expect(SendMessage(g_tip, TTM_GETCURRENTTOOL, 0, 0) != 0, "native tooltip is active");
		SendMessage(hwnd, WM_MOUSELEAVE, 0, 0);
	};
	RECT cell{};
	ListView_GetSubItemRect(g_hListData,0,1,LVIR_BOUNDS,&cell);
	hover(g_hListData,cell.left+12,cell.top+3);
	Expect(g_tipText == L"12,345,678.901234 USD", "amount tooltip after drop");
	hover(g_hListData,12,cell.top+3);
	Expect(g_tipText == L"123,456.789 km", "distance tooltip after drop");
	hover(g_hStaticResult,10,10);
	Expect(!g_tipText.empty() && g_tipText==ExactSummary(), "summary hover after drop");
	CsvInput input{L"1,234;5,678\n2,345;6,789",0x0409,L"US",{}};
	auto result=ParseCsvInput(input);
	CsvReview review{input,result,false};
	CsvReview::Layout layout;
	auto openReview = [&] { return CreateDialogIndirectParamW(GetModuleHandle(nullptr),&layout.dialog,wnd,
		CsvReview::Proc,reinterpret_cast<LPARAM>(&review)); };
	auto dlg=openReview();
	Expect(dlg && GetDlgItem(dlg,IDOK) && !IsWindowEnabled(GetDlgItem(dlg,IDOK)), "preview requires a choice");
	auto choose = [&](int id,CsvFormat format) {
		SendDlgItemMessageW(dlg,id,CB_SETCURSEL,static_cast<WPARAM>(format),0);
		SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(id,CBN_SELCHANGE),0);
	};
	choose(101,CsvFormat::Western);
	Expect(!IsWindowEnabled(GetDlgItem(dlg,IDOK)),"second column still ambiguous");
	choose(102,CsvFormat::European);
	Expect(IsWindowEnabled(GetDlgItem(dlg,IDOK)) && result.Ready() && result.records[0].mileage==L"1234" &&
		result.records[0].amount==L"5.678","dialog choices affect parsed records");
	SetDlgItemTextW(dlg,120,L"２００");
	Expect(!IsWindowEnabled(GetDlgItem(dlg,IDOK)),"edit prevents stale preview");
	SendMessageW(dlg,WM_COMMAND,124,0);
	Expect(IsWindowEnabled(GetDlgItem(dlg,IDOK)) && input.options.limit==L"２００","apply new limit in preview");
	DestroyWindow(dlg);
	input=CsvInput{L"Date,Vehicle,Mileage(km),Amount(CNY)\n2025-01-01,A,100,20\n2025-01-01,B,150,30",0x409,L"US",{}};
	result=ParseCsvInput(input);
	dlg=openReview();
	ListView_SetCheckState(GetDlgItem(dlg,140),1,FALSE);
	Expect(!IsWindowEnabled(GetDlgItem(dlg,IDOK)),"vehicle checkbox invalidates preview");
	SendMessageW(dlg,WM_COMMAND,124,0);
	Expect(result.records.size()==1 && result.records.front().vehicle==L"a","vehicle checkbox applies to preview");
	SetDlgItemTextW(dlg,121,L"2025-Q5");
	SendMessageW(dlg,WM_COMMAND,124,0);
	SetDlgItemTextW(dlg,121,L"2025-Q1");
	SendMessageW(dlg,WM_COMMAND,124,0);
	Expect(result.records.size()==1 && result.records.front().vehicle==L"a","correcting a period preserves selected vehicles");
	SendMessageW(dlg,WM_COMMAND,141,0);
	SendMessageW(dlg,WM_COMMAND,124,0);
	Expect(result.records.size()==2 && input.options.selected.empty(),"select all restores vehicles");
	DestroyWindow(dlg);
	input.options={};
	input.text=L"1;2\n";
	for (int i=0;i<51;++i) input.text+=L"0;1\n";
	result=ParseCsvInput(input);
	review.details=true;
	dlg=openReview();
	Expect(dlg && IsWindowEnabled(GetDlgItem(dlg,CsvReview::nextId)), "next page enabled");
	SendMessageW(dlg,WM_COMMAND,CsvReview::nextId,0);
	Expect(review.page==1 && !IsWindowEnabled(GetDlgItem(dlg,CsvReview::nextId)) &&
		review.Details().find(L"#52")!=std::wstring::npos,"last issue on second page");
	DestroyWindow(dlg);
	DestroyWindow(wnd);
	UnregisterClassW(cls.lpszClassName,cls.hInstance);
	g_records.clear();
	lang::current = previous;
}

int main(int argc, char** argv) {
	TestRates(argc == 2 && std::string_view(argv[1]) == "--live-rates");
	Expect(lang::Resolve(0x0804) == lang::Language::Simplified && lang::Resolve(0x1004) == lang::Language::Simplified,
		"Chinese UI in mainland China and Singapore");
	Expect(lang::Resolve(0x0404) == lang::Language::Traditional && lang::Resolve(0x0c04) == lang::Language::Traditional &&
		lang::Resolve(0x1404) == lang::Language::Traditional, "Chinese UI in Taiwan, Hong Kong and Macao");
	Expect(lang::Resolve(0x0411) == lang::Language::Japanese, "Japanese UI");
	Expect(lang::Resolve(0x0412) == lang::Language::Korean, "Korean UI");
	Expect(lang::Resolve(0x040c) == lang::Language::French && lang::Resolve(0x0c0c) == lang::Language::French,
		"French UI in France and Canada");
	Expect(lang::Resolve(0x0407) == lang::Language::German && lang::Resolve(0x0807) == lang::Language::German,
		"German UI in Germany and Switzerland");
	Expect(lang::Resolve(0x0c0a) == lang::Language::Spanish && lang::Resolve(0x080a) == lang::Language::Spanish,
		"Spanish UI in Spain and Mexico");
	Expect(lang::Resolve(0x0419) == lang::Language::Russian, "Russian UI");
	Expect(lang::Resolve(0x0409) == lang::Language::English && lang::Resolve(0x0410) == lang::Language::English,
		"English UI and fallback for unsupported languages");
	TestNumberParsing();
	TestCsvDelimitersAndQuoting();
	TestLocalizedCsv();
	TestSourceCurrency();
	TestSourceDistance();
	TestRegionalImports();
	TestCsvDecimals();
	TestCsvReview();
	TestSmartImport();
	winrt::uninit_apartment();
	TestRecordBoundariesAndLimits();
	TestEncodings();
	TestDisplayAndTotals();
	TestWindowImport();
	std::cout << checks - failures << '/' << checks << " checks passed\n";
	return failures == 0 ? 0 : 1;
}
