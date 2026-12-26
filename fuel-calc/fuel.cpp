#include "fuel.h"
#include "language.h"
#include "rates.h"
#include <commctrl.h>
#include <shellapi.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <numeric>
#include <set>
#include <future>
#include <map>
#include <cmath>
#include <cstdlib>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <string_view>
#include <vector>
#include <wchar.h>

#pragma comment(lib, "shell32.lib")

static constexpr size_t kMaxCalculationDigits = 4096;

// 引用 main 中的全局路径与结果控件
extern HWND g_hEditPath;
extern HWND g_hStaticResult;
extern HWND g_hBtnOpenFolder;
extern WCHAR g_szFilePath[MAX_PATH];

static bool DecodeUtf16Bytes(const std::string& bytes, bool littleEndian, std::wstring& text) {
	if ((bytes.size() - 2) % 2 != 0) return false;
	std::wstring decoded;
	decoded.reserve((bytes.size() - 2) / 2);
	for (size_t i = 2; i < bytes.size(); i += 2) {
		const unsigned char first = static_cast<unsigned char>(bytes[i]);
		const unsigned char second = static_cast<unsigned char>(bytes[i + 1]);
		const unsigned short unit = littleEndian
			? static_cast<unsigned short>(first | (second << 8))
			: static_cast<unsigned short>((first << 8) | second);
		if (unit >= 0xD800 && unit <= 0xDBFF) {
			if (i + 3 >= bytes.size()) return false;
			const unsigned char nextFirst = static_cast<unsigned char>(bytes[i + 2]);
			const unsigned char nextSecond = static_cast<unsigned char>(bytes[i + 3]);
			const unsigned short next = littleEndian
				? static_cast<unsigned short>(nextFirst | (nextSecond << 8))
				: static_cast<unsigned short>((nextFirst << 8) | nextSecond);
			if (next < 0xDC00 || next > 0xDFFF) return false;
			decoded.push_back(static_cast<wchar_t>(unit));
			decoded.push_back(static_cast<wchar_t>(next));
			i += 2;
		} else {
			if (unit >= 0xDC00 && unit <= 0xDFFF) return false;
			decoded.push_back(static_cast<wchar_t>(unit));
		}
	}
	text.swap(decoded);
	return true;
}

static bool DecodeCsvBytes(const std::string& bytes, std::wstring& text, UINT page = 0) {
	if (bytes.size() >= 2 &&
		static_cast<unsigned char>(bytes[0]) == 0xFF &&
		static_cast<unsigned char>(bytes[1]) == 0xFE) {
		return DecodeUtf16Bytes(bytes, true, text);
	}
	if (bytes.size() >= 2 &&
		static_cast<unsigned char>(bytes[0]) == 0xFE &&
		static_cast<unsigned char>(bytes[1]) == 0xFF) {
		return DecodeUtf16Bytes(bytes, false, text);
	}

	const size_t offset = bytes.size() >= 3 &&
		static_cast<unsigned char>(bytes[0]) == 0xEF &&
		static_cast<unsigned char>(bytes[1]) == 0xBB &&
		static_cast<unsigned char>(bytes[2]) == 0xBF ? 3 : 0;
	const bool hasUtf8Bom = offset != 0;
	const size_t byteCount = bytes.size() - offset;
	if (byteCount > static_cast<size_t>((std::numeric_limits<int>::max)())) return false;

	auto decode = [&](UINT codePage, DWORD flags) {
		if (byteCount == 0) {
			text.clear();
			return true;
		}
		const char* input = bytes.data() + offset;
		const int inputLength = static_cast<int>(byteCount);
		const int wideLength = MultiByteToWideChar(codePage, flags, input, inputLength, nullptr, 0);
		if (wideLength == 0) return false;
		std::wstring decoded(static_cast<size_t>(wideLength), 0);
		if (MultiByteToWideChar(codePage, flags, input, inputLength, decoded.data(), wideLength) != wideLength) return false;
		if (decoded.find(static_cast<wchar_t>(0xFFFD)) != std::wstring::npos) return false;
		text.swap(decoded);
		return true;
	};

	if (page && !hasUtf8Bom) return decode(page, MB_ERR_INVALID_CHARS);
	if (hasUtf8Bom) return decode(CP_UTF8, MB_ERR_INVALID_CHARS);
	if (decode(CP_UTF8, MB_ERR_INVALID_CHARS)) return true;
	return decode(936, 0);
}

class BigDecimal {
public:
	BigDecimal() : digits_(L"0"), denominator_(L"1"), negative_(false), scale_(L"0") {}

	static bool ParseValue(const std::wstring& text, BigDecimal& result) {
		if (text.empty()) return false;
		const size_t slash = text.find(L'/');
		if (slash != std::wstring::npos) {
			const size_t at = text.find(L'@', slash + 1);
			if (at == std::wstring::npos || text.find(L'/', slash + 1) != std::wstring::npos || text.find(L'@', at + 1) != std::wstring::npos) return false;
			BigDecimal parsed;
			size_t offset = 0;
			if (text[offset] == L'+' || text[offset] == L'-') parsed.negative_ = text[offset++] == L'-';
			if (offset == slash || !ParseUnsignedDigits(text, offset, slash, parsed.digits_) ||
				!ParseUnsignedDigits(text, slash + 1, at, parsed.denominator_) || parsed.denominator_ == L"0" ||
				!ParseSignedInteger(text, at + 1, text.size() - at - 1, parsed.scale_)) return false;
			parsed.Normalize();
			result = std::move(parsed);
			return true;
		}

		size_t offset = 0;
		bool negative = false;
		if (text[offset] == L'+' || text[offset] == L'-') negative = text[offset++] == L'-';
		if (offset == text.size() || !ParseLiteral(text.c_str() + offset, text.size() - offset, result)) return false;
		if (negative) result.Negate();
		return true;
	}

	static bool ParseLiteral(const wchar_t* text, size_t length, BigDecimal& result) {
		std::wstring digits;
		bool decimalPoint = false;
		size_t fractionalDigits = 0;
		size_t index = 0;
		for (; index < length; ++index) {
			const wchar_t ch = text[index];
			if (ch >= L'0' && ch <= L'9') {
				digits.push_back(ch);
				if (decimalPoint) ++fractionalDigits;
			} else if (ch == L'.' && !decimalPoint) decimalPoint = true;
			else break;
		}
		if (digits.empty()) return false;

		std::wstring exponent = L"0";
		if (index < length && (text[index] == L'e' || text[index] == L'E')) {
			++index;
			const size_t exponentStart = index;
			if (index < length && (text[index] == L'+' || text[index] == L'-')) ++index;
			const size_t digitStart = index;
			for (; index < length; ++index) {
				if (text[index] < L'0' || text[index] > L'9') return false;
			}
			if (index == digitStart || !ParseSignedInteger(text + exponentStart, length - exponentStart, exponent)) return false;
		}
		if (index != length) return false;
		const std::wstring fractional = std::to_wstring(static_cast<unsigned long long>(fractionalDigits));
		BigDecimal parsed;
		parsed.digits_ = std::move(digits);
		parsed.scale_ = SubtractInteger(fractional, exponent);
		parsed.Normalize();
		result = std::move(parsed);
		return true;
	}

	static bool Add(const BigDecimal& left, const BigDecimal& right, BigDecimal& result, bool subtract = false) {
		if (left.IsZero()) {
			result = right;
			if (subtract) result.Negate();
			return true;
		}
		if (right.IsZero()) { result = left; return true; }
		const std::wstring& scale = CompareInteger(left.scale_, right.scale_) >= 0 ? left.scale_ : right.scale_;
		std::wstring leftShift, rightShift;
		if (!SubtractNonnegativeInteger(scale, left.scale_, leftShift) || !SubtractNonnegativeInteger(scale, right.scale_, rightShift)) return false;
		std::wstring leftDigits = MultiplyMagnitude(left.digits_, right.denominator_);
		std::wstring rightDigits = MultiplyMagnitude(right.digits_, left.denominator_);
		if (!AppendZeros(leftDigits, leftShift) || !AppendZeros(rightDigits, rightShift)) return false;
		const bool rightNegative = right.negative_ != subtract;
		BigDecimal sum;
		sum.scale_ = scale;
		sum.denominator_ = MultiplyMagnitude(left.denominator_, right.denominator_);
		if (left.negative_ == rightNegative) {
			sum.digits_ = AddMagnitude(leftDigits, rightDigits);
			sum.negative_ = left.negative_;
		} else {
			const int comparison = CompareMagnitude(leftDigits, rightDigits);
			if (comparison >= 0) {
				sum.digits_ = SubtractMagnitude(leftDigits, rightDigits);
				sum.negative_ = left.negative_;
			} else {
				sum.digits_ = SubtractMagnitude(rightDigits, leftDigits);
				sum.negative_ = rightNegative;
			}
		}
		sum.Normalize();
		result = std::move(sum);
		return true;
	}

	static bool Multiply(const BigDecimal& left, const BigDecimal& right, BigDecimal& result) {
		if (left.IsZero() || right.IsZero()) { result = BigDecimal(); return true; }
		BigDecimal multiplied;
		multiplied.digits_ = MultiplyMagnitude(left.digits_, right.digits_);
		multiplied.denominator_ = MultiplyMagnitude(left.denominator_, right.denominator_);
		multiplied.scale_ = AddInteger(left.scale_, right.scale_);
		multiplied.negative_ = left.negative_ != right.negative_;
		multiplied.Normalize();
		result = std::move(multiplied);
		return true;
	}

	static bool Divide(const BigDecimal& numerator, const BigDecimal& denominator, BigDecimal& result) {
		if (denominator.IsZero()) return false;
		if (numerator.IsZero()) { result = BigDecimal(); return true; }
		BigDecimal divided;
		divided.digits_ = MultiplyMagnitude(numerator.digits_, denominator.denominator_);
		divided.denominator_ = MultiplyMagnitude(numerator.denominator_, denominator.digits_);
		divided.scale_ = SubtractInteger(numerator.scale_, denominator.scale_);
		divided.negative_ = numerator.negative_ != denominator.negative_;
		divided.Normalize();
		result = std::move(divided);
		return true;
	}

	bool IsZero() const { return digits_ == L"0"; }
	bool IsNegative() const { return negative_ && !IsZero(); }
	bool IsWithinCalculationLimit(size_t maxDigits) const {
		if (digits_.size() > maxDigits || denominator_.size() > maxDigits) return false;
		const std::wstring absoluteScale = scale_[0] == L'-' ? scale_.substr(1) : scale_;
		return CompareMagnitude(absoluteScale, std::to_wstring(maxDigits)) <= 0;
	}
	bool CanAddWithinCalculationLimit(const BigDecimal& other, size_t maxDigits) const {
		if (!IsWithinCalculationLimit(maxDigits) || !other.IsWithinCalculationLimit(maxDigits)) return false;
		if (IsZero() || other.IsZero()) return true;

		const std::wstring& commonScale = CompareInteger(scale_, other.scale_) >= 0 ? scale_ : other.scale_;
		std::wstring leftShift, rightShift;
		if (!SubtractNonnegativeInteger(commonScale, scale_, leftShift) ||
			!SubtractNonnegativeInteger(commonScale, other.scale_, rightShift)) return false;
		auto fits = [maxDigits](size_t first, size_t second, bool secondIsOne, const std::wstring& shift) {
			if (CompareMagnitude(shift, std::to_wstring(maxDigits)) > 0) return false;
			size_t shiftSize = 0;
			if (!UnsignedIntegerToSize(shift, shiftSize) || first > maxDigits) return false;
			if (!secondIsOne && (second > maxDigits || first > maxDigits - second)) return false;
			const size_t productDigits = secondIsOne ? first : first + second;
			return shiftSize <= maxDigits - productDigits;
		};
		const bool denominatorsFit = denominator_ == L"1" || other.denominator_ == L"1"
			? (std::max)(denominator_.size(), other.denominator_.size()) <= maxDigits
			: denominator_.size() <= maxDigits - other.denominator_.size();
		return fits(digits_.size(), other.denominator_.size(), other.denominator_ == L"1", leftShift) &&
			fits(other.digits_.size(), denominator_.size(), denominator_ == L"1", rightShift) && denominatorsFit;
	}
	bool CanDivideWithinCalculationLimit(const BigDecimal& other, size_t maxDigits) const {
		if (other.IsZero() || !IsWithinCalculationLimit(maxDigits) || !other.IsWithinCalculationLimit(maxDigits)) return false;
		if (IsZero()) return true;
		auto productFits = [maxDigits](size_t left, size_t right, bool rightIsOne) {
			return rightIsOne ? left <= maxDigits :
				left <= maxDigits && right <= maxDigits - left;
		};
		const std::wstring resultScale = SubtractInteger(scale_, other.scale_);
		const std::wstring absoluteScale = resultScale[0] == L'-' ? resultScale.substr(1) : resultScale;
		return productFits(digits_.size(), other.denominator_.size(), other.denominator_ == L"1") &&
			productFits(denominator_.size(), other.digits_.size(), denominator_ == L"1") &&
			CompareMagnitude(absoluteScale, std::to_wstring(maxDigits)) <= 0;
	}
	long long DecimalOrder() const { return IsZero() ? 0 : ToLongLongSaturated(DecimalOrderString()); }
	void Negate() { if (!IsZero()) negative_ = !negative_; }
	std::wstring ToString(bool expand = false) const {
		if (IsZero()) return L"0";
		std::wstring output;
		if (negative_) output.push_back(L'-');
		if (denominator_ != L"1") return output + digits_ + L"/" + denominator_ + L"@" + scale_;
		const std::wstring exponent = DecimalOrderString();
		if (CompareInteger(exponent, expand ? L"4095" : L"100") > 0 || CompareInteger(exponent, expand ? L"-4096" : L"-20") < 0) {
			output.push_back(digits_[0]);
			if (digits_.size() > 1) {
				output.push_back(L'.');
				output.append(digits_.begin() + 1, digits_.end());
			}
			output.push_back(L'e');
			output += exponent;
			return output;
		}
		if (CompareInteger(scale_, L"0") <= 0) {
			output += digits_;
			std::wstring zeros;
			if (SubtractNonnegativeInteger(L"0", scale_, zeros) && AppendZeros(output, zeros)) return output;
			return L"0";
		}
		size_t scaleSize = 0;
		if (UnsignedIntegerToSize(scale_, scaleSize) && scaleSize >= digits_.size()) {
			output += L"0.";
			output.append(scaleSize - digits_.size(), L'0');
			output += digits_;
		} else {
			const size_t split = digits_.size() - scaleSize;
			output.append(digits_, 0, split);
			output.push_back(L'.');
			output.append(digits_, split, std::wstring::npos);
		}
		return output;
	}

	std::wstring ToFixed(int decimalPlaces) const {
		// Avoid expanding exponents such as 1e-100000 or 1e100000 into a cell.
		const auto order = DecimalOrder();
		if (order < -decimalPlaces - 1) return decimalPlaces ? L"0." + std::wstring(decimalPlaces, L'0') : L"0";
		if (order >= static_cast<long long>(kMaxCalculationDigits)) return ExactDisplay();
		std::wstring numerator = digits_;
		std::wstring divisor = denominator_;
		const std::wstring shift = SubtractInteger(std::to_wstring(decimalPlaces), scale_);
		if (CompareInteger(shift, L"0") >= 0) {
			if (!AppendZeros(numerator, shift)) return ToString();
		} else if (!AppendZeros(divisor, NegateInteger(shift))) return ToString();
		std::wstring remainder;
		std::wstring rounded;
		if (divisor == L"1") {
			rounded = std::move(numerator);
		} else {
			rounded = DivideMagnitude(numerator, divisor, remainder);
			if (CompareMagnitude(MultiplySmall(remainder, 2), divisor) >= 0) rounded = AddMagnitude(rounded, L"1");
		}
		std::wstring output;
		if (negative_ && rounded != L"0") output.push_back(L'-');
		if (decimalPlaces == 0) return output + rounded;
		if (rounded.size() <= static_cast<size_t>(decimalPlaces)) {
			output += L"0.";
			output.append(static_cast<size_t>(decimalPlaces) - rounded.size(), L'0');
			output += rounded;
		} else {
			const size_t split = rounded.size() - static_cast<size_t>(decimalPlaces);
			output.append(rounded, 0, split);
			output.push_back(L'.');
			output.append(rounded, split, std::wstring::npos);
		}
		return output;
	}

	std::wstring ExactValue() const {
		return lang::FormatNumbers(denominator_ == L"1" ? ToString(true) : ExactDisplay());
	}

	std::wstring ToMileage(bool miles = false, bool sourceMiles = false, bool exact = false) const {
		if (miles != sourceMiles) {
			BigDecimal factor, distance;
			ParseValue(L"1.609344", factor);
			if (sourceMiles) {
				if (!Multiply(*this, factor, distance)) throw std::bad_alloc();
				return exact ? distance.ExactValue() : distance.ToMileage();
			}
			if (!Divide(*this, factor, distance)) throw std::bad_alloc();
			if (exact) return distance.ExactValue();
			const auto order = distance.DecimalOrder();
			if (order >= 5 || order < -3) return distance.ToMileage();
			auto text = distance.ToFixed(3);
			while (text.back() == L'0') text.pop_back();
			if (text.back() == L'.') text.pop_back();
			return lang::FormatNumbers(text);
		}
		if (exact) return ExactValue();
		// Compare the exact value before rounding, including values just below 100,000.
		if (IsZero() || DecimalOrder() < 5) return lang::FormatNumbers(ExactDisplay());
		return ScientificDisplay(false);
	}

	std::wstring ToMoney(int places) const {
		const auto order = DecimalOrder();
		if (order < 6) {
			auto amount = ToFixed(places);
			if (!IsZero() && (amount == L"0" || amount == L"0.00"))
				amount = places ? L"<0.01" : L"<1";
			return lang::FormatNumbers(amount);
		}

		// Only scale a temporary copy. The currency and the original record are unchanged.
		static constexpr lang::Text units[] = {
			{L"M", L"万", L"萬", L"万", L"만", L" M", L" Mio.", L" M", L" млн"},
			{L"B", L"亿", L"億", L"億", L"억", L" Md", L" Mrd.", L" mil M", L" млрд"},
			{L"T", L"万亿", L"兆", L"兆", L"조", L" Bn", L" Bio.", L" B", L" трлн"}
		};
		using lang::Language;
		const auto language = lang::current;
		const bool eastAsian = language == Language::Simplified || language == Language::Traditional ||
			language == Language::Japanese || language == Language::Korean;
		const int step = eastAsian ? 4 : 3;
		const int first = eastAsian ? 4 : 6;
		const int limit = first + step * static_cast<int>(_countof(units));
		if (order >= limit) return ScientificDisplay(true);

		for (int power = static_cast<int>(order) / step * step; power < limit; power += step) {
			BigDecimal scaled = *this;
			scaled.scale_ = AddInteger(scale_, std::to_wstring(power));
			auto text = scaled.ToFixed(2);
			// A carry can promote 999.999M to 1B.
			if (text == (eastAsian ? L"10000.00" : L"1000.00")) continue;
			while (text.back() == L'0') text.pop_back();
			if (text.back() == L'.') text.pop_back();
			if (denominator_ != L"1" || CompareInteger(scaled.scale_, L"2") > 0)
				text.insert(0, L"≈");
			return lang::FormatNumbers(text) + units[(power - first) / step]();
		}
		return ScientificDisplay(true);
	}

	// Plain, locale-independent CSV decimals; recurring fractions get 15 significant digits.
	std::wstring NumericValue() const {
		if(denominator_==L"1") return ToString();
		BigDecimal mantissa=*this;
		auto exponent=DecimalOrderString();
		mantissa.scale_=AddInteger(scale_,exponent);
		std::wstring digits=mantissa.ToFixed(14);
		if(digits.find_first_not_of(L"0123456789.")!=digits.npos) throw std::runtime_error("numeric limit");
		while(digits.ends_with(L"0")) digits.pop_back();
		if(digits.ends_with(L".")) digits.pop_back();
		BigDecimal rounded;
		if(!ParseValue(digits+L"e"+exponent,rounded)) throw std::runtime_error("numeric conversion");
		return rounded.ToString();
	}
private:
	std::wstring ScientificDisplay(bool markRounding) const {
		auto formatScientific = [this](std::wstring exponent, const std::wstring& significant) {
			std::wstring output;
			if (negative_) output.push_back(L'-');
			output.push_back(significant[0]);
			output.push_back(L'.');
			output.append(significant.begin() + 1, significant.end());
			output += L"\u00D710";
			static constexpr wchar_t superscriptDigits[] = L"\u2070\u00B9\u00B2\u00B3\u2074\u2075\u2076\u2077\u2078\u2079";
			if (!exponent.empty() && exponent[0] == L'-') {
				output.push_back(L'\u207B');
				exponent.erase(0, 1);
			}
			for (wchar_t digit : exponent) output.push_back(superscriptDigits[digit - L'0']);
			return output;
		};

		const long long ratioExponent = DecimalExponent(digits_, denominator_);
		std::wstring exponent = SubtractInteger(std::to_wstring(ratioExponent), scale_);
		std::wstring numerator = digits_;
		std::wstring divisor = denominator_;
		const long long shift = 3 - ratioExponent;
		if (shift >= 0) AppendZeros(numerator, shift);
		else AppendZeros(divisor, -shift);
		std::wstring remainder;
		std::wstring significant = DivideMagnitude(numerator, divisor, remainder);
		if (CompareMagnitude(MultiplySmall(remainder, 2), divisor) >= 0) significant = AddMagnitude(significant, L"1");
		if (significant.size() > 4) { significant = L"1000"; exponent = AddInteger(exponent, L"1"); }
		auto text = lang::FormatNumbers(formatScientific(std::move(exponent), significant));
		if (markRounding && remainder != L"0") text.insert(0, L"≈");
		return text;
	}

	std::wstring ExactDisplay() const {
		if (denominator_ == L"1") return ToString();
		// A recurring decimal has no finite exact decimal representation.
		std::wstring value = (negative_ ? L"-" : L"") + digits_ + L"/" + denominator_;
		if (scale_ != L"0") value += L" × 10^" + NegateInteger(scale_);
		return value;
	}
	static bool ParseUnsignedDigits(const std::wstring& text, size_t begin, size_t end, std::wstring& digits) {
		if (begin >= end) return false;
		for (size_t i = begin; i < end; ++i) {
			if (text[i] < L'0' || text[i] > L'9') return false;
		}
		digits = text.substr(begin, end - begin);
		const size_t first = digits.find_first_not_of(L'0');
		digits = first == std::wstring::npos ? L"0" : digits.substr(first);
		return true;
	}
	static bool ParseSignedInteger(const wchar_t* text, size_t length, std::wstring& value) {
		if (length == 0) return false;
		size_t index = 0;
		if (text[index] == L'+' || text[index] == L'-') ++index;
		if (index == length) return false;
		for (; index < length; ++index) if (text[index] < L'0' || text[index] > L'9') return false;
		value.assign(text, length);
		value = NormalizeInteger(std::move(value));
		return true;
	}
	static bool ParseSignedInteger(const std::wstring& text, size_t begin, size_t length, std::wstring& value) {
		return begin <= text.size() && length <= text.size() - begin && ParseSignedInteger(text.data() + begin, length, value);
	}
	static std::wstring NormalizeInteger(std::wstring value) {
		const bool negative = !value.empty() && value[0] == L'-';
		const size_t start = !value.empty() && (value[0] == L'-' || value[0] == L'+') ? 1 : 0;
		const size_t first = value.find_first_not_of(L'0', start);
		if (first == std::wstring::npos) return L"0";
		std::wstring magnitude = value.substr(first);
		return negative ? L"-" + magnitude : magnitude;
	}
	static std::wstring NegateInteger(const std::wstring& value) {
		if (value == L"0") return value;
		return value[0] == L'-' ? value.substr(1) : L"-" + value;
	}
	static int CompareInteger(const std::wstring& left, const std::wstring& right) {
		const bool leftNegative = left[0] == L'-';
		const bool rightNegative = right[0] == L'-';
		if (leftNegative != rightNegative) return leftNegative ? -1 : 1;
		const std::wstring leftMagnitude = leftNegative ? left.substr(1) : left;
		const std::wstring rightMagnitude = rightNegative ? right.substr(1) : right;
		const int comparison = CompareMagnitude(leftMagnitude, rightMagnitude);
		return leftNegative ? -comparison : comparison;
	}
	static std::wstring AddInteger(const std::wstring& left, const std::wstring& right) {
		const bool leftNegative = left[0] == L'-';
		const bool rightNegative = right[0] == L'-';
		const std::wstring leftMagnitude = leftNegative ? left.substr(1) : left;
		const std::wstring rightMagnitude = rightNegative ? right.substr(1) : right;
		if (leftNegative == rightNegative) {
			const std::wstring sum = AddMagnitude(leftMagnitude, rightMagnitude);
			return leftNegative ? L"-" + sum : sum;
		}
		const int comparison = CompareMagnitude(leftMagnitude, rightMagnitude);
		if (comparison == 0) return L"0";
		const std::wstring difference = comparison > 0
			? SubtractMagnitude(leftMagnitude, rightMagnitude)
			: SubtractMagnitude(rightMagnitude, leftMagnitude);
		const bool negative = comparison > 0 ? leftNegative : rightNegative;
		return negative ? L"-" + difference : difference;
	}
	static std::wstring SubtractInteger(const std::wstring& left, const std::wstring& right) {
		return AddInteger(left, NegateInteger(right));
	}
	static bool SubtractNonnegativeInteger(const std::wstring& left, const std::wstring& right, std::wstring& result) {
		if (CompareInteger(left, right) < 0) return false;
		result = SubtractInteger(left, right);
		return true;
	}
	static bool UnsignedIntegerToSize(const std::wstring& value, size_t& result) {
		if (value.empty() || value[0] == L'-') return false;
		const size_t limit = (std::numeric_limits<size_t>::max)();
		size_t parsed = 0;
		for (wchar_t digit : value) {
			if (digit < L'0' || digit > L'9') return false;
			const size_t number = static_cast<size_t>(digit - L'0');
			if (parsed > (limit - number) / 10) return false;
			parsed = parsed * 10 + number;
		}
		result = parsed;
		return true;
	}
	static long long ToLongLongSaturated(const std::wstring& value) {
		const bool negative = value[0] == L'-';
		const std::wstring magnitude = negative ? value.substr(1) : value;
		const std::wstring limit = std::to_wstring((std::numeric_limits<long long>::max)());
		if (CompareMagnitude(magnitude, limit) > 0) return negative
			? (std::numeric_limits<long long>::min)() : (std::numeric_limits<long long>::max)();
		long long parsed = 0;
		for (wchar_t digit : magnitude) parsed = parsed * 10 + (digit - L'0');
		return negative ? -parsed : parsed;
	}
	std::wstring DecimalOrderString() const {
		return SubtractInteger(std::to_wstring(DecimalExponent(digits_, denominator_)), scale_);
	}
	static bool AppendZeros(std::wstring& value, long long count) {
		if (count < 0 || static_cast<unsigned long long>(count) > value.max_size() - value.size()) return false;
		value.append(static_cast<size_t>(count), L'0');
		return true;
	}
	static bool AppendZeros(std::wstring& value, const std::wstring& count) {
		size_t size = 0;
		if (!UnsignedIntegerToSize(count, size) || size > value.max_size() - value.size()) return false;
		value.append(size, L'0');
		return true;
	}
	static std::wstring AddMagnitude(const std::wstring& left, const std::wstring& right) {
		std::wstring result;
		const size_t length = (std::max)(left.size(), right.size());
		result.reserve(length + 1);
		int carry = 0;
		for (size_t i = 0; i < length; ++i) {
			const int a = i < left.size() ? left[left.size() - 1 - i] - L'0' : 0;
			const int b = i < right.size() ? right[right.size() - 1 - i] - L'0' : 0;
			const int sum = a + b + carry;
			result.push_back(static_cast<wchar_t>(L'0' + sum % 10));
			carry = sum / 10;
		}
		if (carry) result.push_back(static_cast<wchar_t>(L'0' + carry));
		std::reverse(result.begin(), result.end());
		return result;
	}
	static int CompareMagnitude(const std::wstring& left, const std::wstring& right) {
		if (left.size() != right.size()) return left.size() < right.size() ? -1 : 1;
		const int comparison = left.compare(right);
		return comparison < 0 ? -1 : comparison > 0 ? 1 : 0;
	}
	static std::wstring SubtractMagnitude(const std::wstring& left, const std::wstring& right) {
		std::wstring result;
		result.reserve(left.size());
		int borrow = 0;
		for (size_t i = 0; i < left.size(); ++i) {
			int digit = left[left.size() - 1 - i] - L'0' - borrow;
			const int subtrahend = i < right.size() ? right[right.size() - 1 - i] - L'0' : 0;
			if (digit < subtrahend) { digit += 10; borrow = 1; } else borrow = 0;
			result.push_back(static_cast<wchar_t>(L'0' + digit - subtrahend));
		}
		while (result.size() > 1 && result.back() == L'0') result.pop_back();
		std::reverse(result.begin(), result.end());
		return result;
	}
	static std::wstring MultiplySmall(const std::wstring& value, int factor) {
		std::wstring result;
		int carry = 0;
		for (size_t i = value.size(); i-- > 0;) {
			const int product = (value[i] - L'0') * factor + carry;
			result.push_back(static_cast<wchar_t>(L'0' + product % 10));
			carry = product / 10;
		}
		while (carry) { result.push_back(static_cast<wchar_t>(L'0' + carry % 10)); carry /= 10; }
		std::reverse(result.begin(), result.end());
		return result;
	}
	static std::wstring MultiplyMagnitude(const std::wstring& left, const std::wstring& right) {
		if (left == L"0" || right == L"0") return L"0";
		std::vector<int> product(left.size() + right.size(), 0);
		for (size_t i = left.size(); i-- > 0;) {
			int carry = 0;
			for (size_t j = right.size(); j-- > 0;) {
				const size_t position = i + j + 1;
				const int value = product[position] + (left[i] - L'0') * (right[j] - L'0') + carry;
				product[position] = value % 10;
				carry = value / 10;
			}
			product[i] += carry;
		}
		std::wstring result;
		result.reserve(product.size());
		for (int digit : product) result.push_back(static_cast<wchar_t>(L'0' + digit));
		const size_t first = result.find_first_not_of(L'0');
		return first == std::wstring::npos ? L"0" : result.substr(first);
	}
	static std::wstring GreatestCommonDivisor(std::wstring left, std::wstring right) {
		if (right == L"1") return L"1";
		while (right != L"0") {
			std::wstring remainder;
			DivideMagnitude(left, right, remainder);
			left = std::move(right);
			right = std::move(remainder);
		}
		return left;
	}
	static std::wstring DivideMagnitude(const std::wstring& dividend, const std::wstring& divisor, std::wstring& remainder) {
		std::wstring quotient;
		remainder = L"0";
		for (wchar_t digit : dividend) {
			if (remainder == L"0") remainder.clear();
			remainder.push_back(digit);
			if (remainder.empty()) remainder = L"0";
			while (remainder.size() > 1 && remainder[0] == L'0') remainder.erase(remainder.begin());
			int q = 0;
			while (CompareMagnitude(remainder, divisor) >= 0) {
				remainder = SubtractMagnitude(remainder, divisor);
				++q;
			}
			quotient.push_back(static_cast<wchar_t>(L'0' + q));
		}
		while (quotient.size() > 1 && quotient[0] == L'0') quotient.erase(quotient.begin());
		return quotient.empty() ? L"0" : quotient;
	}
	static long long DecimalExponent(const std::wstring& numerator, const std::wstring& denominator) {
		if (denominator == L"1") return static_cast<long long>(numerator.size()) - 1;
		long long exponent = static_cast<long long>(numerator.size()) - static_cast<long long>(denominator.size());
		if (exponent >= 0) {
			std::wstring scaledDenominator = denominator;
			scaledDenominator.append(static_cast<size_t>(exponent), L'0');
			if (CompareMagnitude(numerator, scaledDenominator) < 0) --exponent;
		} else {
			std::wstring scaledNumerator = numerator;
			scaledNumerator.append(static_cast<size_t>(-exponent), L'0');
			if (CompareMagnitude(scaledNumerator, denominator) < 0) --exponent;
		}
		return exponent;
	}
	void Normalize() {
		const size_t first = digits_.find_first_not_of(L'0');
		if (first == std::wstring::npos) { digits_ = L"0"; denominator_ = L"1"; negative_ = false; scale_ = L"0"; return; }
		if (first > 0) digits_.erase(0, first);
		const size_t denominatorFirst = denominator_.find_first_not_of(L'0');
		if (denominatorFirst > 0) denominator_.erase(0, denominatorFirst);
		while (digits_.size() > 1 && digits_.back() == L'0') {
			digits_.pop_back();
			scale_ = SubtractInteger(scale_, L"1");
		}
		const std::wstring divisor = GreatestCommonDivisor(digits_, denominator_);
		if (divisor != L"1") {
			std::wstring remainder;
			digits_ = DivideMagnitude(digits_, divisor, remainder);
			denominator_ = DivideMagnitude(denominator_, divisor, remainder);
		}
		for (const int factor : { 2, 5 }) {
			const std::wstring factorText = std::to_wstring(factor);
			for (;;) {
				std::wstring remainder;
				const std::wstring quotient = DivideMagnitude(denominator_, factorText, remainder);
				if (remainder != L"0") break;
				denominator_ = quotient;
				digits_ = MultiplySmall(digits_, factor == 2 ? 5 : 2);
				scale_ = AddInteger(scale_, L"1");
			}
		}
		while (denominator_ == L"1" && digits_.size() > 1 && digits_.back() == L'0') {
			digits_.pop_back();
			scale_ = SubtractInteger(scale_, L"1");
		}
	}

	std::wstring digits_;
	std::wstring denominator_;
	bool negative_;
	std::wstring scale_;
};

class ArithmeticParser {
public:
	explicit ArithmeticParser(const wchar_t* input) : current_(input) {}

	bool Parse(BigDecimal& value) {
		if (!ParseSum(value, 0)) return false;
		SkipWhitespace();
		return true;
	}

	const wchar_t* Position() const { return current_; }

private:
	void SkipWhitespace() {
		while (std::iswspace(*current_)) ++current_;
	}

	bool ParseSum(BigDecimal& value, int depth) {
		if (!ParseProduct(value, depth)) return false;
		for (;;) {
			SkipWhitespace();
			const wchar_t operation = *current_;
			if (operation != L'+' && operation != L'-') return true;
			++current_;
			BigDecimal right;
			if (!ParseProduct(right, depth)) return false;
			BigDecimal result;
			if (!BigDecimal::Add(value, right, result, operation == L'-')) return false;
			value = std::move(result);
		}
	}

	bool ParseProduct(BigDecimal& value, int depth) {
		if (!ParseUnary(value, depth)) return false;
		for (;;) {
			SkipWhitespace();
			const wchar_t operation = *current_;
			if (operation != L'*' && operation != L'/') return true;
			++current_;
			BigDecimal right;
			if (!ParseUnary(right, depth)) return false;
			BigDecimal result;
			const bool succeeded = operation == L'*'
				? BigDecimal::Multiply(value, right, result)
				: BigDecimal::Divide(value, right, result);
			if (!succeeded) return false;
			value = std::move(result);
		}
	}

	bool ParseUnary(BigDecimal& value, int depth) {
		SkipWhitespace();
		if (*current_ == L'+' || *current_ == L'-') {
			const bool negate = *current_++ == L'-';
			if (!ParseUnary(value, depth)) return false;
			if (negate) value.Negate();
			return true;
		}
		if (!ParsePrimary(value, depth)) return false;
		SkipWhitespace();
		if (*current_ != L'^') return true;
		if (value.ToString() != L"10") return false;
		++current_;
		SkipWhitespace();
		std::wstring exponent = L"1e";
		if (*current_ == L'+' || *current_ == L'-') exponent.push_back(*current_++);
		SkipWhitespace();
		const wchar_t* exponentStart = current_;
		while (*current_ >= L'0' && *current_ <= L'9') exponent.push_back(*current_++);
		if (current_ == exponentStart) return false;
		return BigDecimal::ParseLiteral(exponent.c_str(), exponent.size(), value);
	}

	bool ParsePrimary(BigDecimal& value, int depth) {
		SkipWhitespace();
		if (*current_ == L'(') {
			if (depth >= 32) return false;
			++current_;
			if (!ParseSum(value, depth + 1)) return false;
			SkipWhitespace();
			if (*current_ != L')') return false;
			++current_;
			return true;
		}

		const wchar_t* start = current_;
		bool hasDigits = false;
		while (*current_ >= L'0' && *current_ <= L'9') { hasDigits = true; ++current_; }
		if (*current_ == L'.') {
			++current_;
			while (*current_ >= L'0' && *current_ <= L'9') { hasDigits = true; ++current_; }
		}
		if (!hasDigits) return false;
		if (*current_ == L'e' || *current_ == L'E') {
			++current_;
			if (*current_ == L'+' || *current_ == L'-') ++current_;
			const wchar_t* exponentStart = current_;
			while (*current_ >= L'0' && *current_ <= L'9') ++current_;
			if (current_ == exponentStart) return false;
		}
		return BigDecimal::ParseLiteral(start, static_cast<size_t>(current_ - start), value);
	}

	const wchar_t* current_;
};

enum class AnnotationResult { None, Informational, Reject, Unclear };

static std::wstring NormalizeCsvText(std::wstring text) {
	if (text.empty()) return {};
	// Headers and annotations are text, so never interpret I, V, X etc. as Roman numerals.
	for (auto& ch : text) {
		if (ch >= 0xFF01 && ch <= 0xFF5E) ch = static_cast<wchar_t>(ch - 0xFEE0);
		else if (ch == 0x3000) ch = L' ';
	}
	const int length = static_cast<int>(text.size());
	const int needed = LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, text.data(), length,
		nullptr, 0, nullptr, nullptr, 0);
	std::wstring result(needed, L'\0');
	if (!needed || !LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, text.data(), length,
		result.data(), needed, nullptr, nullptr, 0)) return text;
	return result;
}

static bool ContainsMarker(std::wstring_view text, std::wstring_view marker) {
	// East Asian notes often join words. Elsewhere match whole words (e.g. "void" vs "avoid").
	const bool joined = marker.front() >= 0x3000;
	for (size_t pos = text.find(marker); pos != text.npos; pos = text.find(marker, pos + 1)) {
		const size_t end = pos + marker.size();
		if (joined || ((pos == 0 || !IsCharAlphaNumericW(text[pos - 1])) &&
			(end == text.size() || !IsCharAlphaNumericW(text[end])))) return true;
	}
	return false;
}

static AnnotationResult ClassifyAnnotation(const std::wstring& note) {
	if (note.empty()) return AnnotationResult::Unclear;
	static constexpr std::wstring_view rejectMarkers[] = {
		L"不准", L"错误", L"有误", L"无效", L"作废", L"报废", L"取消", L"不计", L"不算", L"不要",
		L"异常", L"不正确", L"未通过", L"不合格", L"不采用", L"禁止", L"废弃", L"非正常", L"故障", L"漏油", L"问题",
		L"不準", L"錯誤", L"有誤", L"無效", L"作廢", L"報廢", L"不計", L"異常", L"不正確", L"未通過", L"不採用", L"廢棄", L"問題",
		L"wrong", L"invalid", L"void", L"voided", L"cancel", L"canceled", L"cancelled", L"exclude", L"excluded",
		L"reject", L"rejected", L"incorrect", L"not valid", L"inaccurate", L"error", L"discard", L"discarded", L"skip",
		L"無効", L"誤り", L"間違い", L"取り消し", L"除外", L"廃棄", L"エラー", L"キャンセル",
		L"부정확", L"무효", L"오류", L"취소", L"잘못", L"제외", L"폐기",
		L"inexact", L"inexacte", L"annulé", L"annulée", L"erreur", L"invalide", L"erroné", L"erronée", L"à exclure", L"faux", L"fausse",
		L"ungenau", L"storniert", L"fehler", L"fehlerhaft", L"ungültig", L"falsch", L"verwerfen", L"verworfen",
		L"inexacto", L"inexacta", L"anulado", L"anulada", L"inválido", L"inválida", L"incorrecto", L"incorrecta", L"cancelado", L"cancelada",
		L"неточно", L"неточный", L"неточная", L"аннулировано", L"аннулирован", L"ошибка", L"ошибочно", L"недействительно",
		L"недействительный", L"неверно", L"отменено", L"исключить"
	};
	static constexpr std::wstring_view knownNotes[] = {
		L"备注", L"参考", L"高速", L"市区", L"估算", L"实测", L"补录", L"记录",
		L"備註", L"參考", L"市區", L"實測", L"補錄", L"記錄", L"紀錄",
		L"note", L"notes", L"ref", L"reference", L"highway", L"city", L"estimate", L"estimated", L"actual", L"approx", L"approximate",
		L"備考", L"実測", L"市街地", L"推定", L"メモ",
		L"참고", L"비고", L"고속도로", L"시내", L"실측", L"추정",
		L"autoroute", L"référence", L"ville", L"estimation", L"mesuré",
		L"autobahn", L"hinweis", L"stadt", L"geschätzt", L"gemessen",
		L"autopista", L"nota", L"referencia", L"ciudad", L"estimación", L"medido",
		L"трасса", L"примечание", L"город", L"оценка", L"замер"
	};
	const auto normalized = NormalizeCsvText(note);
	for (auto marker : rejectMarkers)
		if (ContainsMarker(normalized, marker)) return AnnotationResult::Reject;
	for (auto marker : knownNotes)
		if (ContainsMarker(normalized, marker)) return AnnotationResult::Informational;
	return AnnotationResult::Unclear;
}

static bool IsRomanSymbol(wchar_t ch) {
	if (ch >= L'a' && ch <= L'z') ch = static_cast<wchar_t>(ch - L'a' + L'A');
	return ch == L'I' || ch == L'V' || ch == L'X' || ch == L'L' || ch == L'C' || ch == L'D' || ch == L'M' ||
		(ch >= 0x2160 && ch <= 0x216B) || (ch >= 0x216C && ch <= 0x216F) ||
		(ch >= 0x2170 && ch <= 0x217B) || (ch >= 0x217C && ch <= 0x217F);
}

static bool ExpandRomanSymbol(wchar_t ch, std::wstring& expanded) {
	if (ch >= L'a' && ch <= L'z') ch = static_cast<wchar_t>(ch - L'a' + L'A');
	if (ch >= L'A' && ch <= L'Z') {
		expanded.push_back(ch);
		return ch == L'I' || ch == L'V' || ch == L'X' || ch == L'L' || ch == L'C' || ch == L'D' || ch == L'M';
	}
	static const wchar_t* const romanNames[] = {
		L"I", L"II", L"III", L"IV", L"V", L"VI", L"VII", L"VIII", L"IX", L"X", L"XI", L"XII",
		L"L", L"C", L"D", L"M"
	};
	if (ch >= 0x2160 && ch <= 0x216F) { expanded += romanNames[ch - 0x2160]; return true; }
	if (ch >= 0x2170 && ch <= 0x217F) { expanded += romanNames[ch - 0x2170]; return true; }
	return false;
}

static bool ParseCanonicalRomanNumeral(const std::wstring& roman, int& value) {
	static const struct { int value; const wchar_t* text; } symbols[] = {
		{ 1000, L"M" }, { 900, L"CM" }, { 500, L"D" }, { 400, L"CD" }, { 100, L"C" }, { 90, L"XC" },
		{ 50, L"L" }, { 40, L"XL" }, { 10, L"X" }, { 9, L"IX" }, { 5, L"V" }, { 4, L"IV" }, { 1, L"I" }
	};
	int total = 0;
	for (size_t i = 0; i < roman.size();) {
		bool matched = false;
		for (const auto& symbol : symbols) {
			const size_t length = wcslen(symbol.text);
			if (roman.compare(i, length, symbol.text) == 0) {
				total += symbol.value;
				i += length;
				matched = true;
				break;
			}
		}
		if (!matched) return false;
	}
	std::wstring canonical;
	int remainder = total;
	for (const auto& symbol : symbols) {
		while (remainder >= symbol.value) {
			canonical += symbol.text;
			remainder -= symbol.value;
		}
	}
	if (total <= 0 || canonical != roman) return false;
	value = total;
	return true;
}

static size_t EqualsLength(std::wstring_view text) {
	if (text.empty()) return 0;
	size_t length = 1;
	if (text.starts_with(L"\U0001F7F0")) length = 2; // UTF-16 surrogate pair
	else if (text.front()!=L'=' && text.front()!=L'＝' && text.front()!=L'﹦') return 0;
	if (length < text.size() && (text[length]==0xFE0E || text[length]==0xFE0F)) ++length;
	return length;
}

static std::wstring NormalizeNumericSymbols(const std::wstring& field) {
	std::wstring normalized;
	normalized.reserve(field.size());
	bool inSuperscriptExponent = false;
	for (size_t i = 0; i < field.size(); ++i) {
		wchar_t ch = field[i];
		// A parenthesis following a completed operand starts a note, not a numeric
		// group. Preserve its letters instead of interpreting I, V, X etc. as digits.
		if (ch == L'(' || ch == L'（') {
			size_t end = normalized.size();
			while (end && std::iswspace(normalized[end - 1])) --end;
			if (end && (normalized[end - 1] == L')' || std::iswdigit(normalized[end - 1]))) {
				for (; i < field.size(); ++i)
					normalized.push_back(field[i] == L'（' ? L'(' : field[i] == L'）' ? L')' : field[i]);
				break;
			}
		}
		if (IsRomanSymbol(ch)) {
			std::wstring roman;
			size_t end = i;
			while (end < field.size() && IsRomanSymbol(field[end])) {
				if (!ExpandRomanSymbol(field[end], roman)) break;
				++end;
			}
			int romanValue = 0;
			if (end > i && ParseCanonicalRomanNumeral(roman, romanValue)) {
				normalized += std::to_wstring(romanValue);
				i = end - 1;
				inSuperscriptExponent = false;
				continue;
			}
		}

		if (ch >= 0x2460 && ch <= 0x2473) {
			normalized += std::to_wstring(static_cast<unsigned int>(ch - 0x2460 + 1));
			inSuperscriptExponent = false;
			continue;
		}
		if (ch == 0x24EA || ch == 0x3007 || ch == 0x96F6) {
			normalized.push_back(L'0');
			inSuperscriptExponent = false;
			continue;
		}

		if ((ch >= L'0' && ch <= L'9') || (ch >= 0xFF10 && ch <= 0xFF19)) {
			const wchar_t digit = ch >= 0xFF10 ? static_cast<wchar_t>(L'0' + (ch - 0xFF10)) : ch;
			normalized.push_back(digit);
			inSuperscriptExponent = false;
			size_t keycapMark = i + 1;
			if (keycapMark < field.size() && field[keycapMark] == 0xFE0F) ++keycapMark;
			if (keycapMark < field.size() && field[keycapMark] == 0x20E3) i = keycapMark;
			continue;
		}

		if (ch == 0xD83D && i + 1 < field.size()) {
			if (field[i + 1] == 0xDD1F) {
				normalized += L"10";
				inSuperscriptExponent = false;
				++i;
				continue;
			}
		}
		if (const auto length = EqualsLength(std::wstring_view(field).substr(i))) {
			normalized.push_back(L'=');
			inSuperscriptExponent = false;
			i += length-1;
			continue;
		}

		wchar_t superscriptDigit = 0;
		switch (ch) {
		case 0x2070: superscriptDigit = L'0'; break;
		case 0x00B9: superscriptDigit = L'1'; break;
		case 0x00B2: superscriptDigit = L'2'; break;
		case 0x00B3: superscriptDigit = L'3'; break;
		case 0x2074: superscriptDigit = L'4'; break;
		case 0x2075: superscriptDigit = L'5'; break;
		case 0x2076: superscriptDigit = L'6'; break;
		case 0x2077: superscriptDigit = L'7'; break;
		case 0x2078: superscriptDigit = L'8'; break;
		case 0x2079: superscriptDigit = L'9'; break;
		default: break;
		}
		if (superscriptDigit) {
			if (!inSuperscriptExponent && (normalized.empty() || normalized.back() != L'^')) normalized.push_back(L'^');
			normalized.push_back(superscriptDigit);
			inSuperscriptExponent = true;
			continue;
		}
		if (ch == 0x207B || ch == 0x207A) {
			if (!inSuperscriptExponent && (normalized.empty() || normalized.back() != L'^')) normalized.push_back(L'^');
			normalized.push_back(ch == 0x207B ? L'-' : L'+');
			inSuperscriptExponent = true;
			continue;
		}

		inSuperscriptExponent = false;
		switch (ch) {
		case 0xFF0E: ch = L'.'; break;
		case 0xFF0B: case 0x2795: ch = L'+'; break;
		case 0xFF0D: case 0x2212: case 0x2796: ch = L'-'; break;
		case 0xFF0A: case 0x00D7: case 0x2715: case 0x2716: ch = L'*'; break;
		case 0xFF0F: case 0x00F7: case 0x2797: ch = L'/'; break;
		case 0xFF08: ch = L'('; break;
		case 0xFF09: ch = L')'; break;
		case 0xFF3E: ch = L'^'; break;
		case 0xFF25: ch = L'E'; break;
		case 0xFF45: ch = L'e'; break;
		default: break;
		}
		if ((field[i] == 0x2795 || field[i] == 0x2796 || field[i] == 0x2715 || field[i] == 0x2716 || field[i] == 0x2797) &&
			i + 1 < field.size() && field[i + 1] == 0xFE0F) ++i;
		normalized.push_back(ch);
	}
	return normalized;
}

static bool ParseNumberWithAnnotation(const std::wstring& field, BigDecimal& value, AnnotationResult& annotation) {
	const std::wstring normalized = NormalizeNumericSymbols(field);
	const wchar_t* expression = normalized.c_str();
	while (std::iswspace(*expression)) ++expression;
	if (*expression == L'=') {
		++expression;
		while (std::iswspace(*expression)) ++expression;
	}
	ArithmeticParser parser(expression);
	if (!parser.Parse(value)) return false;

	const wchar_t* suffix = parser.Position();
	while (std::iswspace(*suffix)) ++suffix;
	if (*suffix == 0) {
		annotation = AnnotationResult::None;
		return true;
	}

	if (*suffix != L'(') { annotation = AnnotationResult::Unclear; return false; }
	const wchar_t* noteEnd = wcsrchr(suffix + 1, L')');
	if (!noteEnd) { annotation = AnnotationResult::Unclear; return false; }
	for (const wchar_t* tail = noteEnd + 1; *tail; ++tail) {
		if (!std::iswspace(*tail)) { annotation = AnnotationResult::Unclear; return false; }
	}
	std::wstring note(suffix + 1, noteEnd);
	annotation = ClassifyAnnotation(note);
	return annotation == AnnotationResult::Informational;
}

static bool ParseCsvFields(const wchar_t* row, wchar_t delimiter, std::vector<std::wstring>& fields, size_t limit = 2) {
	const wchar_t* cursor = row;
	auto skipPadding = [&]() {
		while (*cursor == L' ' || (delimiter != L'\t' && *cursor == L'\t')) ++cursor;
	};
	for (;;) {
		skipPadding();
		std::wstring field;
		if (*cursor == L'"') {
			++cursor;
			bool closed = false;
			while (*cursor) {
				if (*cursor == L'"') {
					if (cursor[1] == L'"') { field.push_back(L'"'); cursor += 2; }
					else { ++cursor; closed = true; break; }
				} else field.push_back(*cursor++);
			}
			if (!closed) return false;
			skipPadding();
			if (*cursor && *cursor != delimiter) return false;
		} else {
			while (*cursor && *cursor != delimiter) {
				if (*cursor == L'"') return false;
				field.push_back(*cursor++);
			}
			size_t first = 0;
			while (first < field.size() && std::iswspace(field[first])) ++first;
			size_t last = field.size();
			while (last > first && std::iswspace(field[last - 1])) --last;
			field = field.substr(first, last - first);
		}
		fields.push_back(field);
		if (fields.size() > limit) return false;
		if (!*cursor) return true;
		++cursor;
		if (!*cursor) { fields.emplace_back(); return fields.size() <= limit; }
	}
}

static void UpdateCsvQuoteState(const wchar_t* row, bool& inQuotes) {
	for (const wchar_t* cursor = row; *cursor;) {
		if (*cursor != L'"') { ++cursor; continue; }
		if (inQuotes && cursor[1] == L'"') cursor += 2;
		else { inQuotes = !inQuotes; ++cursor; }
	}
}

static constexpr wchar_t candidates[] = { L',', L';', L'\t', 0xFF0C, 0xFF1B };
static bool PlausibleCsvRow(std::vector<std::wstring>& fields);
static wchar_t DetectCsvDelimiter(std::wstring_view contents, bool* ambiguous = nullptr) {
	if (ambiguous) *ambiguous = false;
	size_t scores[_countof(candidates)] = {};
	size_t lineStart = 0;
	int examinedRows = 0;
	int scoredRows = 0;
	while (lineStart < contents.size() && examinedRows < 10000 && scoredRows < 1000) {
		size_t lineEnd = contents.find_first_of(L"\r\n", lineStart);
		if (lineEnd == std::wstring::npos) lineEnd = contents.size();
		const size_t length = lineEnd - lineStart;
		if (length > 0) {
			std::wstring row(contents.substr(lineStart, length));
			size_t first = 0;
			while (first < row.size() && std::iswspace(row[first])) ++first;
			if (first < row.size()) {
				bool matchedRow = false;
				bool split[_countof(candidates)]{};
				int count = 0;
				for (size_t i = 0; i < _countof(candidates); ++i) {
					if (row.find(candidates[i]) == row.npos) continue;
					std::vector<std::wstring> fields;
					if (ParseCsvFields(row.c_str() + first, candidates[i], fields) && fields.size() == 2) {
						split[i] = true;
						++count;
						matchedRow = true;
					}
				}
				for (size_t i = 0; i < _countof(candidates); ++i) {
					if (!split[i]) continue;
					if (count == 1) { scores[i] += 2; continue; }
					std::vector<std::wstring> fields;
					ParseCsvFields(row.c_str() + first, candidates[i], fields);
					scores[i] += PlausibleCsvRow(fields) ? 2 : 1;
				}
				++examinedRows;
				if (matchedRow) ++scoredRows;
			}
		}
		if (lineEnd == contents.size()) break;
		lineStart = lineEnd + 1;
		if (contents[lineEnd] == L'\r' && lineStart < contents.size() && contents[lineStart] == L'\n') ++lineStart;
	}

	size_t best = 0;
	for (size_t i = 1; i < _countof(candidates); ++i) {
		if (scores[i] > scores[best]) best = i;
	}
	if (ambiguous && scores[best])
		*ambiguous = std::count(std::begin(scores), std::end(scores), scores[best]) > 1;
	return candidates[best];
}

static std::wstring_view HeaderName(std::wstring_view field) {
	const auto start = field.find_first_not_of(L" \t\"");
	if (start == field.npos) return {};
	field.remove_prefix(start);
	// Match the column label separately from any unit following it.
	field = field.substr(0, field.find_first_of(L"(["));
	return field.substr(0, field.find_last_not_of(L" \t\"") + 1);
}

static LPCWSTR ExplicitCurrency(std::wstring_view amount, lang::Language language, std::wstring_view region) {
	for (size_t i = 0; i < _countof(fx::codes); ++i) {
		if (amount == NormalizeCsvText(fx::codes[i])) return fx::codes[i];
		for (auto name : fx::currencyNames[i].translations)
			if (amount == NormalizeCsvText(name)) return fx::codes[i];
	}
	if (amount == L"rmb") return L"CNY";
	static constexpr struct { LPCWSTR marker, code; } aliases[] = {
		{L"新台幣", L"TWD"}, {L"台币", L"TWD"}, {L"台幣", L"TWD"}, {L"nt$", L"TWD"},
		{L"港元", L"HKD"}, {L"hk$", L"HKD"}, {L"加币", L"CAD"}, {L"ca$", L"CAD"}, {L"c$", L"CAD"},
		{L"澳币", L"AUD"}, {L"au$", L"AUD"}, {L"a$", L"AUD"}, {L"mx$", L"MXN"},
		{L"人民币元", L"CNY"}, {L"人民元", L"CNY"}, {L"yuan", L"CNY"}, {L"위안", L"CNY"}, {L"cn¥", L"CNY"},
		{L"日圆", L"JPY"}, {L"円", L"JPY"}, {L"yen", L"JPY"}, {L"jp¥", L"JPY"},
		{L"₩", L"KRW"}, {L"원", L"KRW"}, {L"won", L"KRW"}, {L"€", L"EUR"}, {L"euros", L"EUR"},
		{L"₽", L"RUB"}, {L"руб", L"RUB"}, {L"рубли", L"RUB"}, {L"рублей", L"RUB"},
		{L"₹", L"INR"}, {L"nz$", L"NZD"}, {L"s$", L"SGD"}, {L"mop$", L"MOP"},
		{L"£", L"GBP"}, {L"美金", L"USD"}, {L"us$", L"USD"}
	};
	for (const auto& alias : aliases)
		if (amount == alias.marker) return alias.code;
	if (amount == L"$") {
		auto code = fx::LocalUnits(language, region).currency;
		for (auto dollar : {L"CAD", L"AUD", L"HKD", L"NZD", L"SGD", L"MXN", L"TWD"})
			if (!wcscmp(code, dollar)) return code;
		return L"USD";
	}
	if (amount == L"¥" || amount == L"￥") return language == lang::Language::Japanese ? L"JPY" : L"CNY";
	if (amount == L"元") return language == lang::Language::Traditional ? L"TWD" : L"CNY";
	return nullptr;
}

struct CsvHeader {
	bool recognized;
	LPCWSTR currency;
	bool miles;
	bool invalid = false;
	wchar_t decimal[2]{};
	wchar_t ambiguousSymbol = 0;
};

enum class DistanceUnit { Unknown, Kilometres, Miles };
static DistanceUnit DistanceLabel(std::wstring_view label) {
	static constexpr std::wstring_view km[] = {L"km", L"㎞", L"公里", L"千米", L"kilometer", L"kilometers",
		L"kilometre", L"kilometres", L"キロメートル", L"킬로미터", L"kilomètre", L"kilomètres", L"kilómetro",
		L"kilómetros", L"км", L"километр", L"километры", L"километров"};
	static constexpr std::wstring_view mi[] = {L"mi", L"mile", L"miles", L"英里", L"哩", L"マイル",
		L"마일", L"meile", L"meilen", L"milla", L"millas", L"миля", L"мили", L"миль"};
	for (auto token : km) if (label == token) return DistanceUnit::Kilometres;
	for (auto token : mi) if (label == token) return DistanceUnit::Miles;
	return DistanceUnit::Unknown;
}

static std::wstring_view TrimLabel(std::wstring_view text) {
	const auto first = text.find_first_not_of(L" \t");
	if (first == text.npos) return {};
	text.remove_prefix(first);
	return text.substr(0, text.find_last_not_of(L" \t") + 1);
}

// Consume the entire suffix. A second or unsupported unit must never be silently ignored.
static std::wstring_view HeaderSuffix(std::wstring_view text) {
	text = TrimLabel(text);
	if (text.empty()) return {};
	const wchar_t first = text.front();
	if (first == L'(' || first == L'[') {
		if (text.back() != (first == L'(' ? L')' : L']')) return text;
		text = TrimLabel(text.substr(1, text.size()-2));
	} else if (first == L'/' || first == L'-' || first == L'_') {
		text = TrimLabel(text.substr(1));
	}
	return text.empty() ? L"?" : text;
}

static CsvHeader DetectHeader(const std::vector<std::wstring>& fields, LANGID systemLanguage, std::wstring_view region = {}) {
	using lang::Language;
	const auto system = lang::Resolve(systemLanguage);
	const auto defaults = fx::LocalUnits(system, region);
	const CsvHeader noHeader{false, defaults.currency, defaults.miles};
	if (fields.size() != 2) return noHeader;
	const auto left = NormalizeCsvText(fields[0]), right = NormalizeCsvText(fields[1]);
	auto distance = TrimLabel(left), amount = TrimLabel(right);
	Language dl = Language::System, al = Language::System;
	size_t dlen = 0, alen = 0;
	auto match = [](std::wstring_view text, std::wstring_view label, Language lang, size_t& length, Language& found) {
		if (label.size() > length && text.starts_with(label)) {
			length = label.size();
			found = lang;
		}
	};
	for (size_t i = 0; i < _countof(lang::mileage.translations); ++i) {
		const auto language = static_cast<Language>(i+1);
		match(distance, HeaderName(NormalizeCsvText(lang::mileage.translations[i])), language, dlen, dl);
		match(amount, NormalizeCsvText(lang::amountLabel.translations[i]), language, alen, al);
	}
	match(distance, L"kilometerstand", Language::German, dlen, dl);
	match(distance, L"주행거리", Language::Korean, dlen, dl);
	match(amount, L"费用", Language::Simplified, alen, al);
	match(amount, L"費用", Language::Traditional, alen, al);
	match(amount, L"cost", Language::English, alen, al);
	match(amount, L"montant", Language::French, alen, al);
	match(amount, L"betrag", Language::German, alen, al);
	for (auto label : {L"monto", L"coste"}) match(amount, label, Language::Spanish, alen, al);
	if (!dlen && !alen && DistanceLabel(distance) == DistanceUnit::Unknown) {
		if (!distance.empty() && IsCharAlphaW(distance.front()) && ExplicitCurrency(amount, system, region))
			return {false, nullptr, false, true};
		return noHeader;
	}
	// Distance is shared by English and French; 金額 is shared by Traditional Chinese and Japanese.
	if (distance.starts_with(L"distance") && al == Language::English) dl = al;
	if (amount.starts_with(L"金額") && dl == Language::Japanese) al = dl;
	// Bare units and ISO codes are not evidence of a language.
	const bool hasLanguage = (alen || dlen) && !(distance.starts_with(L"distance") && !alen);
	if (dl == Language::System) dl = al == Language::System ? system : al;
	if (al == Language::System) al = dl;
	const auto distanceText = HeaderSuffix(distance.substr(dlen));
	const auto currencyText = HeaderSuffix(amount.substr(alen));
	const auto unit = DistanceLabel(distanceText);
	const auto currency = currencyText.empty() ? fx::LocalUnits(al, region).currency : ExplicitCurrency(currencyText, al, region);
	if (!currency || (!dlen && distanceText.empty()) || (!alen && currencyText.empty()) ||
		(!distanceText.empty() && unit == DistanceUnit::Unknown))
		return {false, nullptr, false, true};
	CsvHeader header{true, currency, distanceText.empty() ? fx::LocalUnits(dl, region).miles : unit == DistanceUnit::Miles};
	if (currencyText == L"$" && (al != Language::English ||
		(region!=L"US" && region!=L"CA" && region!=L"AU" && region!=L"NZ" && region!=L"SG" && region!=L"HK")))
		header.ambiguousSymbol = L'$';
	if ((currencyText==L"¥" || currencyText==L"￥") && al!=Language::Japanese && al!=Language::Simplified)
		header.ambiguousSymbol = L'¥';
	if (hasLanguage) {
		header.decimal[0] = lang::DecimalMark(dl, region);
		header.decimal[1] = lang::DecimalMark(al, region);
	}
	return header;
}

static bool ParseFuelRecord(const std::vector<std::wstring>& fields, FuelRecord& record,
	AnnotationResult& mileageAnnotation, AnnotationResult& amountAnnotation, int* badColumn = nullptr, bool allowZero = false) {
	if (fields.size() != 2) return false;
	BigDecimal mileage, amount;
	if (badColumn) *badColumn = 0;
	if (!ParseNumberWithAnnotation(fields[0], mileage, mileageAnnotation) || mileage.IsNegative() || (!allowZero && mileage.IsZero())) return false;
	if (badColumn) *badColumn = 1;
	if (!ParseNumberWithAnnotation(fields[1], amount, amountAnnotation) || amount.IsNegative()) return false;
	record.mileage = mileage.ToString();
	record.amount = amount.ToString();
	return true;
}

static bool IsCsvFileSizeSupported(uintmax_t size) { return size <= 64ull * 1024 * 1024; }
static bool IsCsvRecordCountSupported(int count) { return count >= 0 && count < 100000; }

// Validate grouping from right to left before removing it. Never strip punctuation
// from annotations or treat the CSV delimiter as part of an unquoted number.
enum class NumberStatus { Valid, Invalid, Ambiguous };
enum class CsvFormat { Auto, Dot, Comma, Western, European, Space, Swiss, Chinese, Indian };
struct CsvOptions {
	std::set<std::wstring> selected;
	bool prorate=false;
	std::wstring limit=L"2000",period,aliases;
	bool restart=false;
	wchar_t delimiter = 0;
	CsvFormat format[2]{};
	UINT page = 0;
	bool odometer = false;
	int dateOrder = 0;
	int duplicates = 0; // ask, keep, omit
	LPCWSTR currency = nullptr;
};

static bool RegionalLiteral(std::wstring_view token, wchar_t decimal, std::wstring& result, CsvFormat format = CsvFormat::Auto) {
	const auto point = token.find(decimal);
	const auto integer = token.substr(0, point);
	const auto fraction = point == token.npos ? std::wstring_view{} : token.substr(point + 1);
	if (fraction.find_first_not_of(L"0123456789") != fraction.npos) return false;
	const auto index = integer.find_first_not_of(L"0123456789");
	if (index == integer.npos) result = integer;
	else {
		const wchar_t separator = integer[index];
		if (format != CsvFormat::Auto) {
			const wchar_t required = format == CsvFormat::European ? L'.' : format == CsvFormat::Space ?
				L' ' : format == CsvFormat::Swiss ? L'\'' : L',';
			if (separator != required) return false;
		}
		if (!index || integer.front() == L'0') return false;
		const size_t last = integer.size() - integer.rfind(separator) - 1;
		if (last != 3 && !(separator == L',' && last == 4)) return false;
		bool western = index <= last, indian = last == 3 && index <= 2 && separator == L',';
		size_t width = 0;
		for (size_t i = 0; i < integer.size(); ++i) {
			if (integer[i] == separator) {
				if (i != index) {
					western &= width == last;
					indian &= width == 2;
				}
				width = 0;
			} else if (integer[i] >= L'0' && integer[i] <= L'9') {
				++width;
				result += integer[i];
			} else return false;
		}
		if (!western && !indian) return false;
		if (format == CsvFormat::Indian && !indian) return false;
		if (format != CsvFormat::Auto && format != CsvFormat::Indian &&
			(!western || last != (format == CsvFormat::Chinese ? 4 : 3))) return false;
	}
	if (point != token.npos) {
		result += L'.';
		result += fraction;
	}
	return true;
}

static NumberStatus NormalizeRegionalField(std::wstring& field, wchar_t choice, wchar_t* evidence = nullptr,
	CsvFormat format = CsvFormat::Auto) {
	if (evidence) *evidence = 0;
	std::wstring value = field;
	for (auto& c : value) {
		if (c >= L'０' && c <= L'９') c -= 0xfee0;
		else if (c == L'，') c = L',';
		else if (c == L'．') c = L'.';
		else if (c == L'\u202f' || c == L'\xa0' || c == L'\u2009') c = L' ';
		else if (c == L'’') c = L'\'';
	}
	const auto prefix = value.find_first_not_of(L" \t");
	if (prefix != value.npos && EqualsLength(std::wstring_view(value).substr(prefix))) return NumberStatus::Valid;
	const auto start = value.find_first_not_of(L" \t+-＋－−");
	if (start == value.npos) return NumberStatus::Valid;
	size_t end = value.find_first_not_of(L"0123456789., '", start);
	if (end == value.npos) end = value.size();
	while (end > start && value[end-1] == L' ') --end;
	const auto token = std::wstring_view(value).substr(start, end-start);
	if (token.empty() || token.find_first_of(L"., '") == token.npos) return NumberStatus::Valid;
	// Keep expression tokens on the existing invariant arithmetic parser.
	const auto tail = value.find_first_not_of(L" \t", end);
	if (tail != value.npos && (value[tail] == L'e' || value[tail] == L'E' || value[tail] == L'ｅ' || value[tail] == L'Ｅ'
		|| value.compare(tail,3,L"×10")==0)) {
		// Scientific mantissas are ungrouped, regardless of the file's locale.
		if (token.find_first_of(L" '") != token.npos) return NumberStatus::Invalid;
		auto mantissa = std::wstring(token);
		std::replace(mantissa.begin(), mantissa.end(), L',', L'.');
		field.replace(start, end - start, mantissa);
		return NumberStatus::Valid;
	}
	if (tail != value.npos && value[tail] != L'(' && value[tail] != L'（') return NumberStatus::Valid;
	if (format == CsvFormat::Dot || format == CsvFormat::Comma) {
		choice = format == CsvFormat::Dot ? L'.' : L',';
	} else if (format != CsvFormat::Auto) {
		const auto decimal = format == CsvFormat::European || format == CsvFormat::Space ? L',' : L'.';
		std::wstring literal;
		if (!RegionalLiteral(token, decimal, literal, format)) return NumberStatus::Invalid;
		field.replace(start, end-start, literal);
		return NumberStatus::Valid;
	}
	std::wstring dot, comma;
	const bool dotOK = RegionalLiteral(token, L'.', dot);
	const bool commaOK = RegionalLiteral(token, L',', comma);
	if (!dotOK && !commaOK) return NumberStatus::Invalid;
	if (evidence && dotOK != commaOK) *evidence = dotOK ? L'.' : L',';
	if (dotOK && commaOK && dot != comma && !choice) return NumberStatus::Ambiguous;
	field.replace(start, end - start, dotOK && (!commaOK || choice != L',') ? dot : comma);
	return NumberStatus::Valid;
}

// Keep both exact interpretations only for ambiguous cells. This lets later
// records inform earlier ones without rereading the file or rounding numbers.
class CsvDecimals {
	struct Pending {
		size_t row;
		int column;
		std::wstring commaValue;
	};
	std::vector<Pending> pending;
	unsigned evidence[2]{};
	std::wstring examples[2];

	wchar_t Infer(int column, const CsvHeader& header) const {
		const auto marks = evidence[column] ? evidence[column] : evidence[1-column];
		if (marks == 3) return 0; // Conflicting numbers override a weak header hint.
		return marks == 1 ? L'.' : marks == 2 ? L',' : header.decimal[column];
	}
public:
	bool Parse(std::vector<std::wstring>& fields, size_t row, FuelRecord& record,
		AnnotationResult& mileageNote, AnnotationResult& amountNote, const CsvOptions& options = {}, int* badColumn = nullptr) {
		if (fields.size() != 2) return false;
		wchar_t marks[2]{};
		std::wstring alternatives[2], samples[2];
		for (int i = 0; i < 2; ++i) {
			if (badColumn) *badColumn = i;
			const auto status = NormalizeRegionalField(fields[i], 0, &marks[i], options.format[i]);
			if (status == NumberStatus::Invalid) return false;
			if (status != NumberStatus::Ambiguous) continue;
			if (examples[i].empty()) samples[i] = fields[i].substr(0, 100);
			auto comma = fields[i];
			NormalizeRegionalField(fields[i], L'.');
			NormalizeRegionalField(comma, L',');
			BigDecimal value;
			auto& note = i ? amountNote : mileageNote;
			if (!ParseNumberWithAnnotation(comma, value, note)) return false;
			alternatives[i] = value.ToString();
		}
		if (!ParseFuelRecord(fields, record, mileageNote, amountNote, badColumn, options.odometer)) return false;
		// Rejected, invalid and unclear rows must not influence valid data.
		for (int i = 0; i < 2; ++i) {
			if (marks[i]) evidence[i] |= marks[i] == L'.' ? 1u : 2u;
			if (alternatives[i].empty()) continue;
			if (examples[i].empty()) examples[i] = std::move(samples[i]);
			pending.push_back({row, i, std::move(alternatives[i])});
		}
		return true;
	}

	template<class Ask>
	bool Resolve(std::vector<FuelRecord>& records, const CsvHeader& header, Ask ask) {
		wchar_t choices[] = {Infer(0, header), Infer(1, header)};
		for (int i = 0; i < 2; ++i) {
			if (choices[i] || examples[i].empty()) continue;
			choices[i] = ask(i, examples[i]);
			if (!choices[i]) return false;
		}
		for (auto& cell : pending) {
			if (choices[cell.column] != L',') continue;
			auto& record = records[cell.row];
			(cell.column ? record.amount : record.mileage) = std::move(cell.commaValue);
		}
		return true;
	}
};

#include "csv_review.inl"

bool ValidDropPath(std::wstring_view path) {
	return path.size() > 4 && path.size() < MAX_PATH && NormalizeCsvText(std::wstring(path.substr(path.size()-4))) == L".csv";
}

// 导入CSV文件
void ImportCSV(HWND hWnd, void (*onImported)(HWND, LPCWSTR, bool), LPCWSTR dropped, bool preview) {
	OPENFILENAME ofn = { 0 };
	WCHAR szFile[MAX_PATH] = { 0 };
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = hWnd;
	ofn.lpstrTitle = lang::importCsv();
	ofn.lpstrFilter = lang::filter();
	ofn.lpstrFile = szFile;
	ofn.nMaxFile = MAX_PATH;
	ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;

	if (dropped) {
		if (!ValidDropPath(dropped)) return;
		wcscpy_s(szFile, dropped);
	} else if (!GetOpenFileName(&ofn)) return;


	try {
		const std::filesystem::path filePath(szFile);
		std::error_code sizeError;
		const uintmax_t fileSize = std::filesystem::file_size(filePath, sizeError);
		if (!sizeError && !IsCsvFileSizeSupported(fileSize)) {
			MessageBox(hWnd, lang::largeFile(), lang::error(), MB_ICONERROR);
			return;
		}

		std::ifstream file(filePath, std::ios::binary);
		if (!file) {
			MessageBox(hWnd, lang::openError(), lang::error(), MB_ICONERROR);
			return;
		}

		std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		if (file.bad()) {
			MessageBox(hWnd, lang::readError(), lang::error(), MB_ICONERROR);
			return;
		}
		if (!IsCsvFileSizeSupported(bytes.size())) {
			MessageBox(hWnd, lang::largeFile(), lang::error(), MB_ICONERROR);
			return;
		}

		CsvInput input{L"", GetUserDefaultUILanguage(), fx::UserRegion(), {},std::move(bytes)};
		LoadPreferences(input.options);
		CsvResult result;
		if (!CsvJob{input}.Run(hWnd,result)) return;
		if (preview || result.NeedsChoice()) {
			if (!CsvReview{input,result,false}.Show(hWnd)) return;
			if(result.Ready() && !SavePreferences(input.options)) MessageBoxW(hWnd,lang::savePrefs(),lang::warning(),MB_ICONWARNING);
		}
		if (result.fatal) {
			MessageBox(hWnd,CsvPreview(input,result).c_str(),lang::failed(),MB_ICONWARNING);
			return;
		}
		if (!result.Ready()) {
			CsvReview{input,result,true}.Show(hWnd);
			return;
		}
		currentCsv = std::move(input);
		wcscpy_s(g_szFilePath, _countof(g_szFilePath), szFile);
		SetWindowText(g_hEditPath, g_szFilePath);
		EnableWindow(g_hBtnOpenFolder, TRUE);
		CommitImport(hWnd,std::move(result),onImported);
	} catch (const std::bad_alloc&) {
		MessageBox(hWnd,lang::memory(),lang::error(),MB_ICONERROR);
	}
}

static bool BuildExplorerSelectArguments(const std::wstring& filePath, std::wstring& arguments) {
	if (filePath.empty()) return false;
	arguments = L"/select,\"" + filePath + L"\"";
	return true;
}

void OpenCsvFolder(HWND hWnd) {
	std::wstring arguments;
	if (!BuildExplorerSelectArguments(g_szFilePath, arguments)) {
		MessageBox(hWnd, lang::importFirst(), lang::info(), MB_OK | MB_ICONINFORMATION);
		return;
	}
	if (reinterpret_cast<INT_PTR>(ShellExecuteW(hWnd, L"open", L"explorer.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL)) <= 32) {
		MessageBox(hWnd, lang::folderError(), lang::error(), MB_OK | MB_ICONERROR);
	}
}

bool ApplyHistory(const std::wstring& from,const std::wstring& to,bool current) {
	for(auto& r:g_records) {r.historical.clear();r.rateInfo.clear();r.rateValue.clear();}
	if(to.empty() || g_records.empty() || (from==to && g_records.front().currency.empty())) return false;
	auto keyFor=[&](const FuelRecord& r){return (current?L"":r.date)+(r.currency.empty()?from:r.currency);};
	std::map<std::wstring,BigDecimal> ratios;
	std::map<std::wstring,std::wstring> info;
	bool ready=true;
	for(auto& r:g_records) {
		const auto& source=r.currency.empty()?from:r.currency;
		if(!current && r.date.empty() && source!=to) return false;
		auto key=keyFor(r);
		if(ratios.contains(key)) continue;
		auto q=current || source==to ? fx::Get(source,to) : fx::Historical(r.date,source,to);
		BigDecimal a,b;
		if(!q.available || !BigDecimal::ParseValue(q.fromRate,a) || !BigDecimal::ParseValue(q.toRate,b)
			|| !BigDecimal::Divide(b,a,ratios[key])) ready=false;
		else info[key]=L"1 "+source+L" = "+ratios.at(key).ExactValue()+L" "+to+
			(source==to ? L"" : (current?L"  ·  "+q.status+L"  ":L"  ·  Currency API / ")+q.attribution);
	}
	if(!ready) return false;
	for(auto& r:g_records) {
		BigDecimal amount,value;
		auto key=keyFor(r);
		if(!BigDecimal::ParseValue(r.amount,amount) || !BigDecimal::Multiply(amount,ratios.at(key),value)) {
			for(auto& row:g_records) {row.historical.clear();row.rateValue.clear();row.rateInfo.clear();}
			return false;
		}
		r.historical=value.ToString();
		r.rateValue=ratios.at(key).ToString();
		r.rateInfo=info.at(key);
	}
	return true;
}

// Keep the imported amounts unchanged. Only convert at the display boundary.
static std::wstring displayCurrency = L"CNY";
static lang::Language displayLanguage = lang::Language::English;
static std::wstring displayRegion;
static BigDecimal displayRate;
static bool conversionActive = false;
static bool displayMiles = false;
static bool originalMiles = false;
static std::wstring exactSummary;

const std::wstring& ExactSummary() { return exactSummary; }

std::wstring ExactCell(size_t index, int column) {
	if (index >= g_records.size() || (column != 0 && column != 1)) return {};
	const auto& record = g_records[index];
	BigDecimal number, converted;
	if (!BigDecimal::ParseValue(column ? record.DisplayAmount() : record.mileage, number)) return {};
	if (!column)
		return number.ToMileage(displayMiles, originalMiles, true) + (displayMiles ? L" mi" : L" km");
	if (conversionActive && !BigDecimal::Multiply(number, displayRate, converted)) return {};
	return (conversionActive ? converted : number).ExactValue() + L" " + (displayCurrency==L"MIX"?record.currency:displayCurrency);
}

// Quote each cell and neutralize formulas before a spreadsheet interprets text.
static std::string ReportLine(const std::vector<std::wstring>& fields) {
	std::wstring text;
	for(const auto& field:fields) {
		if(!text.empty()) text+=L',';
		text+=L'"';
		auto pos=field.find_first_not_of(L" \t\r\n\u3000\ufeff");
		if(pos!=field.npos && wcschr(L"=+-@＝＋－＠",field[pos])) text+=L'\'';
		for(auto ch:field) {if(ch==L'"') text+=ch; text+=ch;}
		text+=L'"';
	}
	text+=L"\r\n";
	const int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),nullptr,0,nullptr,nullptr);
	if(size<=0) throw std::runtime_error("UTF-8");
	std::string bytes(size,0);
	if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),bytes.data(),size,nullptr,nullptr))
		throw std::runtime_error("UTF-8");
	return bytes;
}

static void WriteReport(std::ostream& file,const std::wstring& source,const std::wstring& rateInfo,bool privacy=false,bool numeric=false) {
	using lang::Text;
	static constexpr Text vehicle{L"Vehicle",L"车辆",L"車輛",L"車両",L"차량",L"Véhicule",L"Fahrzeug",L"Vehículo",L"Автомобиль"};
	static constexpr Text day{L"Date",L"日期",L"日期",L"日付",L"날짜",L"Date",L"Datum",L"Fecha",L"Дата"};
	static constexpr Text clockLabel{L"Time",L"时间",L"時間",L"時刻",L"시간",L"Heure",L"Uhrzeit",L"Hora",L"Время"};
	static constexpr Text rates{L"Rate and source",L"汇率及来源",L"匯率及來源",L"レートと取得元",L"환율 및 출처",L"Taux et source",L"Kurs und Quelle",L"Tipo y fuente",L"Курс и источник"};
	static constexpr Text result{L"Result",L"计算结果",L"計算結果",L"計算結果",L"계산 결과",L"Résultat",L"Ergebnis",L"Resultado",L"Результат"};
	static constexpr Text notes{L"Notes",L"备注",L"備註",L"備考",L"비고",L"Remarques",L"Hinweise",L"Notas",L"Примечания"};
	static constexpr Text raw{L"Original row",L"原始行",L"原始列",L"元の行",L"원본 행",L"Ligne source",L"Originalzeile",L"Fila original",L"Исходная строка"};
	file<<"\xEF\xBB\xBF";
	auto report=[&](std::vector<std::wstring> cells) {
		if(privacy) {
			cells.erase(cells.begin()+12);
			cells.erase(cells.begin()+3,cells.begin()+5);
		}
		file<<ReportLine(cells);
	};
	std::map<int,std::wstring> warnings;
	for(auto& issue:currentReport.warnings) {
		auto& note=warnings[issue.line.number];
		if(!note.empty()) note+=L" / ";
		note+=issue.reason==&lang::longTrip ? std::wstring(lang::alertReached())+L" ≥ "+currentCsv.options.limit+L" km" : (*issue.reason)();
	}
	if(numeric) {
		auto emit=[&](std::vector<std::wstring> cells) {
			if(privacy) cells.erase(cells.begin()+3);
			file<<ReportLine(cells);
		};
		emit({L"#",day(),clockLabel(),vehicle(),lang::sourceDistance(),L"CSV "+std::wstring(lang::distanceUnit()),
			L"CSV "+std::wstring(lang::csvCost()),lang::source(),lang::csvDistance(),lang::distanceUnit(),lang::csvCost(),lang::moneyUnit(),
			L"FX",rates(),lang::startDay(),lang::dayShare(),lang::allDays(),notes()});
		auto decimal=[](const std::wstring& value) {
			BigDecimal v;
			if(!BigDecimal::ParseValue(value,v)) throw std::runtime_error("number");
			return v;
		};
		const auto factor=decimal(L"1.609344");
		for(const auto& r:g_records) {
			auto distance=decimal(r.mileage),amount=decimal(r.DisplayAmount());
			BigDecimal converted;
			if(displayMiles!=originalMiles) {
				if(!(displayMiles?BigDecimal::Divide(distance,factor,converted):BigDecimal::Multiply(distance,factor,converted)))
					throw std::runtime_error("distance");
				distance=std::move(converted);
			}
			if(conversionActive) {
				if(!BigDecimal::Multiply(amount,displayRate,converted)) throw std::runtime_error("amount");
				amount=std::move(converted);
			}
			const auto& currency=r.currency.empty()?source:r.currency;
			auto rate=r.rateValue.empty()?(conversionActive?displayRate.NumericValue():L"1"):decimal(r.rateValue).NumericValue();
			emit({std::to_wstring(r.line),r.date,r.clock,r.vehicle,decimal(r.sourceReading).NumericValue(),
				(r.explicitUnit?r.miles:originalMiles)?L"mi":L"km",decimal(r.sourceAmount).NumericValue(),currency,
				distance.NumericValue(),displayMiles?L"mi":L"km",amount.NumericValue(),displayCurrency==L"MIX"?currency:displayCurrency,
				rate,r.rateInfo.empty()?rateInfo:r.rateInfo,r.startDate,std::to_wstring(r.includedDays),std::to_wstring(r.totalDays),warnings[r.line]});
		}
		return;
	}
	report({L"#",day(),clockLabel(),std::wstring(L"CSV ")+vehicle(),vehicle(),
		lang::sourceDistance(),L"CSV "+std::wstring(lang::csvCost()),lang::source(),lang::csvDistance(),lang::csvCost(),
		rates(),notes(),raw()});
	std::map<int,CsvLine> originals;
	if(!privacy) for(auto& r:g_records) originals.emplace(r.line,CsvLine{});
	size_t pos=0; int line=0;
	while(!privacy && pos<currentCsv.text.size()) {
		auto row=NextLine(currentCsv.text,pos,line);
		if(auto it=originals.find(row.number);it!=originals.end()) it->second=row;
	}
	auto readable=[](const std::wstring& value){
		BigDecimal v;
		return BigDecimal::ParseValue(value,v)?v.ExactValue():value;
	};
	for(size_t i=0;i<g_records.size();++i) {
		const auto& r=g_records[i];
		const auto& code=r.currency.empty()?source:r.currency;
		const auto origin=originals.find(r.line);
		if(r.includedDays!=r.totalDays) warnings[r.line]+=std::wstring(L" ≈ ")+lang::estimateDays()+L" "+
			std::to_wstring(r.includedDays)+L"/"+std::to_wstring(r.totalDays);
		report({std::to_wstring(r.line),r.date,r.clock,r.sourceVehicle,r.vehicle,
			readable(r.sourceReading)+((r.explicitUnit?r.miles:originalMiles) ? L" mi":L" km"),
			readable(r.sourceAmount),code,ExactCell(i,0),ExactCell(i,1),
			r.rateInfo.empty()?rateInfo:r.rateInfo,warnings[r.line],
			origin==originals.end()?L"":std::wstring(origin->second.Text(currentCsv.text))});
	}
	if(!privacy) for(const auto& warning:currentReport.warnings) {
		if(warning.reason!=&lang::rebase) continue;
		file<<ReportLine({std::to_wstring(warning.line.number),L"",L"",L"",L"",L"",L"",L"",L"",L"",L"",
			lang::rebase(),std::wstring(warning.line.Text(currentCsv.text))});
	}
	if(!privacy && currentCsv.options.period.empty() && currentCsv.options.selected.empty()) for(auto& issue:currentReport.issues) {
		file<<ReportLine({std::to_wstring(issue.line.number),L"",L"",L"",L"",L"",L"",L"",L"",L"",L"",
			std::wstring((*issue.reason)())+L" "+warnings[issue.line.number],std::wstring(issue.line.Text(currentCsv.text))});
	}
	std::wstring total=displayCurrency==L"MIX"?lang::mixedTotal():ExactSummary();
	std::replace(total.begin(),total.end(),L'\n',L' ');
	report({result(),currentCsv.options.period,L"",L"",L"",L"",L"",L"",total,L"",L"",L"",L""});
}

void ExportResults(HWND owner,const std::wstring& source,const std::wstring& rateInfo,bool privacy,bool numeric) {
	WCHAR path[MAX_PATH]=L"fuel-results.csv",tmp[MAX_PATH]{};
	if(privacy || numeric) wcscpy_s(path,privacy?(numeric?L"fuel-private-data.csv":L"fuel-private.csv"):L"fuel-data.csv");
	OPENFILENAMEW picker{sizeof(OPENFILENAMEW)};
	picker.hwndOwner=owner;picker.lpstrFile=path;picker.nMaxFile=MAX_PATH;
	picker.lpstrFilter=lang::filter();picker.lpstrDefExt=L"csv";picker.lpstrTitle=lang::exportFile();
	picker.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
	if(!GetSaveFileNameW(&picker)) return;
	try {
		const std::filesystem::path target(path);
		if(!ValidDropPath(path) || !_wcsicmp(path,g_szFilePath) ||
			(std::filesystem::exists(target) && std::filesystem::exists(g_szFilePath) && std::filesystem::equivalent(target,g_szFilePath)) ||
			!GetTempFileNameW(target.parent_path().c_str(),L"fcr",0,tmp)) throw std::runtime_error("path");
		std::ofstream file(tmp,std::ios::binary);
		file.exceptions(std::ios::failbit|std::ios::badbit);
		WriteReport(file,source,rateInfo,privacy,numeric);
		file.close();
		if(!MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) throw std::runtime_error("save");
	} catch(const std::exception&) {
		if(tmp[0]) DeleteFileW(tmp);
		MessageBoxW(owner,lang::exportFail(),lang::exportFile(),MB_ICONERROR);
	}
}

std::wstring AmountHeading() {
	if(displayCurrency==L"MIX") return lang::mixed();
	if (displayCurrency == L"CNY") return lang::amount();
	return std::wstring(lang::amountLabel()) + L" (" + displayCurrency + L")";
}

static int CurrencyDecimals(const std::wstring& currency) {
	return currency == L"JPY" || currency == L"KRW" ? 0 : 2;
}

static bool FormatAmount(const std::wstring& value, const BigDecimal& rate, bool convert, int places, std::wstring& text) {
	BigDecimal amount, converted;
	if (!BigDecimal::ParseValue(value, amount)) return false;
	if (convert && !BigDecimal::Multiply(amount, rate, converted)) return false;
	text = (convert ? converted : amount).ToMoney(places);
	return true;
}

static std::vector<std::wstring> FleetReport(bool rates) {
	if(displayCurrency==L"MIX") return {lang::mixedTotal()};
	struct Totals { BigDecimal distance,cost; size_t count=0; };
	std::map<std::wstring,Totals> totals;
	std::vector<std::wstring> rows;
	for(const auto& record:g_records) {
		const auto vehicle=record.vehicle.empty()?L"—":record.vehicle;
		if(rates) {
			BigDecimal before,after;
			if(!BigDecimal::ParseValue(record.amount,before) || !BigDecimal::ParseValue(record.DisplayAmount(),after))
				return {lang::resources()};
			rows.push_back(L"#"+std::to_wstring(record.line)+L"  "+vehicle+L"  "+record.date+L" "+record.clock+
				L"\r\n"+record.rateInfo+L"\r\n"+before.ExactValue()+L" → "+after.ExactValue()+L" "+displayCurrency);
			continue;
		}
		auto& t=totals[record.vehicle];
		BigDecimal distance,cost,converted,nextDistance,nextCost;
		if(!BigDecimal::ParseValue(record.mileage,distance) || !BigDecimal::ParseValue(record.DisplayAmount(),cost) ||
			(conversionActive && !BigDecimal::Multiply(cost,displayRate,converted))) return {lang::resources()};
		if(conversionActive) cost=std::move(converted);
		if(!t.distance.CanAddWithinCalculationLimit(distance,kMaxCalculationDigits) ||
			!t.cost.CanAddWithinCalculationLimit(cost,kMaxCalculationDigits) ||
			!BigDecimal::Add(t.distance,distance,nextDistance) || !BigDecimal::Add(t.cost,cost,nextCost)) return {lang::resources()};
		t.distance=std::move(nextDistance); t.cost=std::move(nextCost); ++t.count;
	}
	for(auto& [vehicle,t]:totals) {
		BigDecimal avg;
		if(!t.cost.CanDivideWithinCalculationLimit(t.distance,kMaxCalculationDigits) ||
			!BigDecimal::Divide(t.cost,t.distance,avg)) return {lang::resources()};
		if(displayMiles!=originalMiles) {
			BigDecimal factor,adjusted;
			BigDecimal::ParseValue(L"1.609344",factor);
			if(!(displayMiles ? BigDecimal::Multiply(avg,factor,adjusted) : BigDecimal::Divide(avg,factor,adjusted)))
				return {lang::resources()};
			avg=std::move(adjusted);
		}
		const int places=CurrencyDecimals(displayCurrency);
		const std::wstring unit=displayMiles?L"mi":L"km";
		rows.push_back((vehicle.empty()?L"—":vehicle)+L"   ·   "+lang::csvRows()+L" "+std::to_wstring(t.count)+
			L"\r\n"+t.distance.ToMileage(displayMiles,originalMiles)+L" "+unit+L"   ·   "+
			t.cost.ToMoney(places)+L" "+displayCurrency+L"   ·   "+avg.ToMoney(places)+L" "+displayCurrency+L"/"+unit);
	}
	return rows;
}

void ShowFleet(HWND owner,bool rates) {
	try {
		CsvReview view{currentCsv,currentReport,true};
		view.reportTitle=rates?lang::audit():lang::fleet();
		view.report=FleetReport(rates);
		view.Show(owner);
	} catch(const std::bad_alloc&) { MessageBox(owner,lang::memory(),lang::error(),MB_ICONERROR); }
}

static bool FormatListValue(const std::wstring& value, std::wstring& formatted, bool miles = false, bool sourceMiles = false);

bool SetDisplayRate(HWND list, const std::wstring& currency, const std::wstring& toRate, const std::wstring& fromRate, bool miles, bool sourceMiles) {
	BigDecimal next, to, from;
	if (!BigDecimal::ParseValue(toRate, to) || !BigDecimal::ParseValue(fromRate, from) ||
		to.IsNegative() || from.IsNegative() || to.IsZero() || from.IsZero() ||
		!BigDecimal::Divide(to, from, next)) return false;
	const bool convert = next.ToString() != L"1";
	const bool refreshDistance = displayMiles != miles || originalMiles != sourceMiles ||
		displayLanguage != lang::current || displayRegion != lang::region;
	if (!refreshDistance && displayCurrency == currency && conversionActive == convert &&
		(g_records.empty() || (g_records.front().currency.empty() && g_records.front().historical.empty())) &&
		(!convert || next.ToString() == displayRate.ToString())) return true;
	try {
		const int count = list ? ListView_GetItemCount(list) : 0;
		if (count < 0 || static_cast<size_t>(count) > g_records.size()) return false;
		std::vector<std::wstring> amounts(count);
		std::vector<std::wstring> mileages(refreshDistance ? count : 0);
		for (int i = 0; i < count; ++i) {
			if (!mileages.empty() && !FormatListValue(g_records[i].mileage, mileages[i], miles, sourceMiles)) return false;
			if (!FormatAmount(g_records[i].DisplayAmount(), next, convert, CurrencyDecimals(currency==L"MIX"?g_records[i].currency:currency), amounts[i])) return false;
			if(currency==L"MIX") amounts[i]+=L" "+g_records[i].currency;
		}
		displayCurrency = currency;
		displayLanguage = lang::current;
		displayRegion = lang::region;
		displayMiles = miles;
		originalMiles = sourceMiles;
		displayRate = std::move(next);
		conversionActive = convert;
		for (int i = 0; i < count; ++i) {
			if (!mileages.empty()) ListView_SetItemText(list, i, 0, mileages[i].data());
			ListView_SetItemText(list, i, 1, amounts[i].data());
		}
		return true;
	} catch (const std::bad_alloc&) {
		return false;
	}
}

static bool FormatListValue(const std::wstring& value, std::wstring& formatted, bool miles, bool sourceMiles) {
	BigDecimal decimal;
	if (!BigDecimal::ParseValue(value, decimal)) return false;
	formatted = decimal.ToMileage(miles, sourceMiles);
	return true;
}

// 添加到ListView
bool AddToListView(HWND hListView, const std::vector<FuelRecord>& records) {
	if (!hListView) return false;
	try {
		for (size_t i = 0; i < records.size(); ++i) {
			std::wstring mileageText, amountText;
			if (!FormatListValue(records[i].mileage, mileageText, displayMiles, originalMiles) ||
				!FormatAmount(records[i].DisplayAmount(), displayRate, conversionActive, CurrencyDecimals(displayCurrency==L"MIX"?records[i].currency:displayCurrency), amountText)) return false;
			if(displayCurrency==L"MIX") amountText+=L" "+records[i].currency;

			LVITEM lvi = {};
			lvi.mask = LVIF_TEXT;
			lvi.iItem = static_cast<int>(i);
			lvi.iSubItem = 0;
			lvi.pszText = mileageText.data();
			if (ListView_InsertItem(hListView, &lvi) == -1) return false;
			LVITEM subItem = {};
			subItem.mask = LVIF_TEXT;
			subItem.iItem = static_cast<int>(i);
			subItem.iSubItem = 1;
			subItem.pszText = amountText.data();
			if (!ListView_SetItem(hListView, &subItem)) {
				ListView_DeleteItem(hListView, i);
				return false;
			}
		}
	} catch (const std::bad_alloc&) {
		return false;
	}
	return true;
}

// 计算平均油耗
void CalculateAvg(HWND hWnd) {
	exactSummary.clear();
	if(displayCurrency==L"MIX"){SetWindowTextW(g_hStaticResult,lang::mixedTotal());return;}
	if (g_records.empty()) {
		MessageBox(hWnd, lang::importFirst(), lang::info(), MB_ICONINFORMATION);
		return;
	}

	try {
		BigDecimal totalMileage, totalAmount;
		for (const FuelRecord& record : g_records) {
			BigDecimal mileage, amount, nextMileage, nextAmount;
			if (!BigDecimal::ParseValue(record.mileage, mileage) || !BigDecimal::ParseValue(record.DisplayAmount(), amount)) {
				SetWindowText(g_hStaticResult, lang::totalResources());
				return;
			}
			if (!totalMileage.CanAddWithinCalculationLimit(mileage, kMaxCalculationDigits) ||
				!totalAmount.CanAddWithinCalculationLimit(amount, kMaxCalculationDigits)) {
				SetWindowText(g_hStaticResult, lang::totalPrecision());
				return;
			}
			if (!BigDecimal::Add(totalMileage, mileage, nextMileage) || !BigDecimal::Add(totalAmount, amount, nextAmount)) {
				SetWindowText(g_hStaticResult, lang::totalResources());
				return;
			}
			if (!nextMileage.IsWithinCalculationLimit(kMaxCalculationDigits) ||
				!nextAmount.IsWithinCalculationLimit(kMaxCalculationDigits)) {
				SetWindowText(g_hStaticResult, lang::totalPrecision());
				return;
			}
			totalMileage = std::move(nextMileage);
			totalAmount = std::move(nextAmount);
		}

		if (totalMileage.IsZero()) {
			SetWindowText(g_hStaticResult, lang::zero());
			return;
		}
		BigDecimal average;
		if (!totalAmount.CanDivideWithinCalculationLimit(totalMileage, kMaxCalculationDigits)) {
			SetWindowText(g_hStaticResult, lang::precision());
			return;
		}
		if (!BigDecimal::Divide(totalAmount, totalMileage, average)) {
			SetWindowText(g_hStaticResult, lang::resources());
			return;
		}
		if (!average.IsWithinCalculationLimit(kMaxCalculationDigits)) {
			SetWindowText(g_hStaticResult, lang::precision());
			return;
		}
		std::wstring unit = lang::unit(), suffix = lang::yuan();
		if (conversionActive) {
			BigDecimal convertedTotal, convertedAverage;
			if (!BigDecimal::Multiply(totalAmount, displayRate, convertedTotal) ||
				!BigDecimal::Multiply(average, displayRate, convertedAverage)) {
				SetWindowText(g_hStaticResult, lang::resources());
				return;
			}
			totalAmount = std::move(convertedTotal);
			average = std::move(convertedAverage);
		}
		if (displayCurrency != L"CNY") {
			unit = L" " + displayCurrency + (lang::current == lang::Language::Russian ? L"/км" :
				(lang::current == lang::Language::Traditional || lang::current == lang::Language::Simplified) ? L"/公里" : L"/km");
			suffix = L" " + displayCurrency + L")";
		}
		if (displayMiles != originalMiles) {
			BigDecimal factor, converted;
			BigDecimal::ParseValue(L"1.609344", factor);
			if (!(displayMiles ? BigDecimal::Multiply(average, factor, converted) :
				BigDecimal::Divide(average, factor, converted))) {
				SetWindowText(g_hStaticResult, lang::resources());
				return;
			}
			average = std::move(converted);
		}
		if (displayMiles) {
			unit.resize(unit.find_last_of(L'/') + 1);
			unit += lang::current == lang::Language::Simplified || lang::current == lang::Language::Traditional ?
				L"英里" : lang::current == lang::Language::Russian ? L"милю" : L"mi";
		}
		const int places = CurrencyDecimals(displayCurrency);
		exactSummary = lang::average() + average.ExactValue() + unit + L"\n" + lang::total() +
			totalMileage.ToMileage(displayMiles, originalMiles, true) + (displayMiles ? lang::mileCost() : lang::cost()) +
			totalAmount.ExactValue() + suffix;
		const std::wstring result = lang::average() + average.ToMoney(places) + unit + lang::total() +
			totalMileage.ToMileage(displayMiles, originalMiles) + (displayMiles ? lang::mileCost() : lang::cost()) + totalAmount.ToMoney(places) + suffix;
		if(!currentCsv.options.period.empty() || !currentCsv.options.selected.empty()) {
			std::wstring scope=currentCsv.options.prorate?L"≈ ":L"";
			scope+=currentCsv.options.period;
			if(!currentCsv.options.selected.empty()) scope+=L"  "+std::wstring(lang::pickCars())+L" "+std::to_wstring(currentCsv.options.selected.size());
			SetWindowTextW(g_hStaticResult,(scope+L"  ·  "+result).c_str());
		}
		else SetWindowText(g_hStaticResult, result.c_str());
	} catch (const std::bad_alloc&) {
		SetWindowText(g_hStaticResult, lang::totalMemory());
	}
}

// 释放记录内存
void FreeRecords() {
	g_records.clear();
}
