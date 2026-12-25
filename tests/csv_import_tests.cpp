#include "../fuel-calc/fuel.cpp"
#include <iostream>
#include <string>

HWND g_hEditPath = nullptr;
HWND g_hStaticResult = nullptr;
HWND g_hListData = nullptr;
HWND g_hBtnOpenFolder = nullptr;
WCHAR g_szFilePath[MAX_PATH] = {};
std::vector<FuelRecord> g_records;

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
	Expect(IsHeaderRow({ L"\u91CC\u7A0B", L"\u91D1\u989D" }), "localized header is recognized");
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

static void TestDisplayAndTotals() {
	std::wstring formatted;
	Expect(FormatListValue(L"999.9", formatted) && formatted == L"999.9", "four-digit values use fixed format immediately below the scientific threshold");
	Expect(FormatListValue(L"1000", formatted) && formatted == L"1000", "four-digit integer boundary remains in fixed format");
	Expect(FormatListValue(L"10000", formatted) && formatted == L"1.000\u00D710\u2074", "five-digit values switch to scientific format with four significant digits");
	Expect(FormatListValue(L"9999.9", formatted) && formatted == L"1.000\u00D710\u2074", "rounding across the scientific threshold retains four significant digits");
	Expect(FormatListValue(L"0.01", formatted) && formatted == L"0.01000", "small fixed values display four significant digits");
	Expect(FormatListValue(L"1.235", formatted) && formatted == L"1.235", "fixed values retain four significant digits");
	Expect(FormatListValue(L"9.9999", formatted) && formatted == L"10.00", "fixed rounding carries into the next decimal order");
	Expect(FormatListValue(L"-1.23456", formatted) && formatted == L"-1.235", "negative values round to four significant digits without losing the sign");
	Expect(FormatListValue(L"0", formatted) && formatted == L"0", "zero remains concise in the display");
	Expect(FormatListValue(L"0.009", formatted) && formatted == L"0.009000", "small values retain four significant digits in fixed format");
	Expect(FormatListValue(L"0.0001", formatted) && formatted == L"1.000\u00D710\u207B\u2074", "values below fixed precision use scientific notation with four significant digits");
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
		Expect(GetText(resultWindow).find(L"0.5000 Yuan/km") != std::wstring::npos, "normal-range average displays four significant digits");
		g_records = { { L"3", L"1" } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"0.3333 Yuan/km") != std::wstring::npos, "non-terminating average is calculated exactly and displayed to four significant digits");
		g_records = { { L"1e9223372036854775808", L"1e9223372036854775808" } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"totals exceed the supported decimal precision (4,096 digits)") != std::wstring::npos,
			"unbounded exponent inputs remain parseable but are rejected safely in totals calculation");
		g_records = { { std::wstring(1500, L'9'), std::wstring(1500, L'9') } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"Average: 1.000 Yuan/km") != std::wstring::npos,
			"large totals within the calculation limit remain exact");
		g_records = { { std::wstring(kMaxCalculationDigits, L'9'), std::wstring(kMaxCalculationDigits, L'9') } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"Average: 1.000 Yuan/km") != std::wstring::npos,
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
		Expect(largeResult.find(L"2.000 Yuan/km") != std::wstring::npos && largeResult.find(L"Total: 2.000\u00D710\u2074\u2070\u2070") != std::wstring::npos,
			"large totals and average are calculated beyond double range");
		g_records = { { L"3e400", L"4e400" }, { L"1e400", L"2e400" }, { L"1e-400", L"0.1" }, { L"360", L"60" }, { L"0.3", L"0.3" }, { L"3.75e400", L"5.625e400" },
			{ L"3e50", L"6e50" }, { L"3e50", L"6e50" }, { L"3e50", L"6e50" }, { L"3e50", L"6e50" }, { L"3e-50", L"6e-50" } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"1.500 Yuan/km") != std::wstring::npos, "big-number CSV fixture with fractional values yields its documented average");
		g_records = { { L"1e400", L"1e-400" } };
		CalculateAvg(nullptr);
		Expect(GetText(resultWindow).find(L"1.000\u00D710\u207B\u2078\u2070\u2070 Yuan/km") != std::wstring::npos, "tiny quotient is retained beyond double underflow range");
		g_records = { { L"1", L"1" }, { L"2", L"2" } };
		CalculateAvg(nullptr);
		const std::wstring ordinaryResult = GetText(resultWindow);
		Expect(ordinaryResult.find(L"Average: 1.000 Yuan/km") != std::wstring::npos &&
			ordinaryResult.find(L"Total: 3.000km, Cost: 3.000Yuan") != std::wstring::npos,
			"average and both ordinary-range totals consistently display four significant digits");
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
		Expect(std::wstring(cell) == L"1.000\u00D710\u207B\u2074\u2070\u2070", "small ListView value displays four significant digits and its full exponent");
		Expect(!AddToListView(nullptr, displayed), "invalid ListView handle is reported");
		DestroyWindow(list);
	}
}

int main() {
	TestNumberParsing();
	TestCsvDelimitersAndQuoting();
	TestRecordBoundariesAndLimits();
	TestEncodings();
	TestDisplayAndTotals();
	std::cout << checks - failures << '/' << checks << " checks passed\n";
	return failures == 0 ? 0 : 1;
}
