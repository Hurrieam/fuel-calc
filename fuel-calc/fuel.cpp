#include "fuel.h"
#include <commctrl.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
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

static bool DecodeCsvBytes(const std::string& bytes, std::wstring& text) {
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
	std::wstring ToString() const {
		if (IsZero()) return L"0";
		std::wstring output;
		if (negative_) output.push_back(L'-');
		if (denominator_ != L"1") return output + digits_ + L"/" + denominator_ + L"@" + scale_;
		const std::wstring exponent = DecimalOrderString();
		if (CompareInteger(exponent, L"100") > 0 || CompareInteger(exponent, L"-20") < 0) {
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
		std::wstring numerator = digits_;
		std::wstring divisor = denominator_;
		const std::wstring shift = SubtractInteger(std::to_wstring(decimalPlaces), scale_);
		if (CompareInteger(shift, L"0") >= 0) {
			if (!AppendZeros(numerator, shift)) return ToString();
		} else if (!AppendZeros(divisor, NegateInteger(shift))) return ToString();
		std::wstring remainder;
		std::wstring rounded = DivideMagnitude(numerator, divisor, remainder);
		if (CompareMagnitude(MultiplySmall(remainder, 2), divisor) >= 0) rounded = AddMagnitude(rounded, L"1");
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

	std::wstring ToDisplayString() const {
		if (IsZero()) return L"0";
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
		if (CompareInteger(exponent, L"4") >= 0 || CompareInteger(exponent, L"-3") < 0) {
			std::wstring numerator = digits_;
			std::wstring divisor = denominator_;
			const long long shift = 3 - ratioExponent;
			if (shift >= 0) AppendZeros(numerator, shift);
			else AppendZeros(divisor, -shift);
			std::wstring remainder;
			std::wstring significant = DivideMagnitude(numerator, divisor, remainder);
			if (CompareMagnitude(MultiplySmall(remainder, 2), divisor) >= 0) significant = AddMagnitude(significant, L"1");
			if (significant.size() > 4) { significant = L"1000"; exponent = AddInteger(exponent, L"1"); }
			return formatScientific(std::move(exponent), significant);
		}

		const long long order = DecimalOrder();
		const int decimalPlaces = static_cast<int>(3 - order);
		const std::wstring fixed = ToFixed(decimalPlaces);
		BigDecimal rounded;
		if (ParseValue(fixed, rounded) && rounded.DecimalOrder() > order) {
			const long long roundedOrder = rounded.DecimalOrder();
			if (roundedOrder >= 4) return formatScientific(std::to_wstring(roundedOrder), L"1000");
			return ToFixed(decimalPlaces - 1);
		}
		return fixed;
	}

private:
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

static AnnotationResult ClassifyAnnotation(const std::wstring& note) {
	if (note.empty()) return AnnotationResult::Unclear;
	static const wchar_t* const rejectMarkers[] = {
		L"\u4E0D\u51C6", L"\u9519\u8BEF", L"\u6709\u8BEF", L"\u65E0\u6548", L"\u4F5C\u5E9F", L"\u62A5\u5E9F", L"\u53D6\u6D88", L"\u4E0D\u8BA1", L"\u4E0D\u7B97", L"\u4E0D\u8981",
		L"\u5F02\u5E38", L"\u4E0D\u6B63\u786E", L"\u672A\u901A\u8FC7", L"\u4E0D\u5408\u683C", L"\u4E0D\u91C7\u7528", L"\u7981\u6B62", L"\u5E9F\u5F03", L"\u975E\u6B63\u5E38",
		L"\u6545\u969C", L"\u6F0F\u6CB9", L"\u95EE\u9898", L"wrong", L"invalid", L"void", L"cancel",
		L"exclude", L"reject", L"incorrect", L"not valid"
	};
	std::wstring normalized = note;
	for (wchar_t& ch : normalized) ch = static_cast<wchar_t>(std::towlower(ch));
	for (const wchar_t* marker : rejectMarkers) {
		if (normalized.find(marker) != std::wstring::npos) return AnnotationResult::Reject;
	}
	static const wchar_t* const knownNotes[] = {
		L"\u5907\u6CE8", L"\u53C2\u8003", L"\u9AD8\u901F", L"\u5E02\u533A", L"\u4F30\u7B97", L"\u5B9E\u6D4B", L"\u8865\u5F55", L"\u8BB0\u5F55",
		L"note", L"ref", L"highway", L"city", L"estimate", L"actual", L"approx"
	};
	for (const wchar_t* marker : knownNotes) {
		if (normalized.find(marker) != std::wstring::npos) return AnnotationResult::Informational;
	}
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

static std::wstring NormalizeNumericSymbols(const std::wstring& field) {
	std::wstring normalized;
	normalized.reserve(field.size());
	bool inSuperscriptExponent = false;
	for (size_t i = 0; i < field.size(); ++i) {
		wchar_t ch = field[i];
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
			if (field[i + 1] == 0xDFF0) {
				normalized.push_back(L'=');
				inSuperscriptExponent = false;
				++i;
				continue;
			}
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
		case 0xFF1D: ch = L'='; break;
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

static bool ParseCsvFields(const wchar_t* row, wchar_t delimiter, std::vector<std::wstring>& fields) {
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
		if (fields.size() > 2) return false;
		if (!*cursor) return true;
		++cursor;
		if (!*cursor) { fields.emplace_back(); return fields.size() == 2; }
	}
}

static void UpdateCsvQuoteState(const wchar_t* row, bool& inQuotes) {
	for (const wchar_t* cursor = row; *cursor;) {
		if (*cursor != L'"') { ++cursor; continue; }
		if (inQuotes && cursor[1] == L'"') cursor += 2;
		else { inQuotes = !inQuotes; ++cursor; }
	}
}

static wchar_t DetectCsvDelimiter(const std::wstring& contents) {
	static const wchar_t candidates[] = { L',', L';', L'\t', 0xFF0C, 0xFF1B };
	size_t scores[_countof(candidates)] = {};
	size_t lineStart = 0;
	int examinedRows = 0;
	int scoredRows = 0;
	while (lineStart < contents.size() && examinedRows < 10000 && scoredRows < 1000) {
		size_t lineEnd = contents.find_first_of(L"\r\n", lineStart);
		if (lineEnd == std::wstring::npos) lineEnd = contents.size();
		const size_t length = lineEnd - lineStart;
		if (length > 0) {
			std::wstring row = contents.substr(lineStart, length);
			size_t first = 0;
			while (first < row.size() && std::iswspace(row[first])) ++first;
			if (first < row.size()) {
				bool matchedRow = false;
				for (size_t i = 0; i < _countof(candidates); ++i) {
					std::vector<std::wstring> fields;
					if (ParseCsvFields(row.c_str() + first, candidates[i], fields) && fields.size() == 2) {
						++scores[i];
						matchedRow = true;
					}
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
	return candidates[best];
}

static bool IsHeaderRow(const std::vector<std::wstring>& fields) {
	if (fields.size() != 2) return false;
	std::wstring first = fields[0], second = fields[1];
	for (wchar_t& ch : first) ch = static_cast<wchar_t>(std::towlower(ch));
	for (wchar_t& ch : second) ch = static_cast<wchar_t>(std::towlower(ch));
	return (first.find(L"mileage") != std::wstring::npos || first.find(L"\u91CC\u7A0B") != std::wstring::npos) &&
		(second.find(L"amount") != std::wstring::npos || second.find(L"\u91D1\u989D") != std::wstring::npos || second.find(L"\u8D39\u7528") != std::wstring::npos);
}

static bool ParseFuelRecord(const std::vector<std::wstring>& fields, FuelRecord& record,
	AnnotationResult& mileageAnnotation, AnnotationResult& amountAnnotation) {
	if (fields.size() != 2) return false;
	BigDecimal mileage, amount;
	if (!ParseNumberWithAnnotation(fields[0], mileage, mileageAnnotation) ||
		!ParseNumberWithAnnotation(fields[1], amount, amountAnnotation) ||
		mileage.IsNegative() || mileage.IsZero() || amount.IsNegative()) return false;
	record.mileage = mileage.ToString();
	record.amount = amount.ToString();
	return true;
}

static bool IsCsvFileSizeSupported(uintmax_t size) { return size <= 64ull * 1024 * 1024; }
static bool IsCsvRecordCountSupported(int count) { return count >= 0 && count < 100000; }

// 导入CSV文件
void ImportCSV(HWND hWnd) {
	OPENFILENAME ofn = { 0 };
	WCHAR szFile[MAX_PATH] = { 0 };
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = hWnd;
	ofn.lpstrFilter = L"CSV Files\0*.csv\0All Files\0*.*\0";
	ofn.lpstrFile = szFile;
	ofn.nMaxFile = MAX_PATH;
	ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;

	if (!GetOpenFileName(&ofn)) return;

	std::vector<FuelRecord> importedRecords;
	int importedCount = 0;
	int invalidCount = 0;
	int informationalAnnotationCount = 0;
	int rejectedAnnotationCount = 0;
	int unclearAnnotationCount = 0;
	int invalidLines[12] = {};
	int invalidLineCount = 0;

	try {
		const std::filesystem::path filePath(szFile);
		std::error_code sizeError;
		const uintmax_t fileSize = std::filesystem::file_size(filePath, sizeError);
		if (!sizeError && !IsCsvFileSizeSupported(fileSize)) {
			MessageBox(hWnd, L"The selected CSV exceeds the 64 MB import limit. Split it into smaller files and try again.", L"Error", MB_ICONERROR);
			return;
		}

		std::ifstream file(filePath, std::ios::binary);
		if (!file) {
			MessageBox(hWnd, L"Cannot open the selected file.", L"Error", MB_ICONERROR);
			return;
		}

		std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		if (file.bad()) {
			MessageBox(hWnd, L"An error occurred while reading the selected file.", L"Error", MB_ICONERROR);
			return;
		}
		if (!IsCsvFileSizeSupported(bytes.size())) {
			MessageBox(hWnd, L"The selected CSV exceeds the 64 MB import limit. Split it into smaller files and try again.", L"Error", MB_ICONERROR);
			return;
		}

		std::wstring contents;
		if (!DecodeCsvBytes(bytes, contents)) {
			MessageBox(hWnd, L"The file encoding is invalid or unsupported. Use UTF-8, UTF-16, or Chinese GBK (code page 936).", L"Error", MB_ICONERROR);
			return;
		}
		if (contents.find(static_cast<wchar_t>(0)) != std::wstring::npos) {
			MessageBox(hWnd, L"The file contains invalid null characters and cannot be imported.", L"Error", MB_ICONERROR);
			return;
		}
		const wchar_t csvDelimiter = DetectCsvDelimiter(contents);
		contents.push_back(0);
		const size_t contentLength = contents.size() - 1;

		importedRecords.reserve(1024);
		size_t lineStart = 0;
		int lineNumber = 0;
		bool firstNonEmptyRow = true;
		bool inQuotedRecord = false;
		while (lineStart < contentLength) {
			size_t lineEnd = lineStart;
			while (lineEnd < contentLength && contents[lineEnd] != 13 && contents[lineEnd] != 10) ++lineEnd;
			if (lineEnd == contentLength) lineEnd = std::wstring::npos;
			const size_t end = lineEnd == std::wstring::npos ? contentLength : lineEnd;
			++lineNumber;

			if (end > lineStart) {
				const wchar_t savedTerminator = contents[end];
				contents[end] = 0;
				wchar_t* row = contents.data() + lineStart;
				while (std::iswspace(*row)) ++row;
				const bool continuationLine = inQuotedRecord;
				if (*row && !continuationLine) {
					std::vector<std::wstring> fields;
					bool valid = ParseCsvFields(row, csvDelimiter, fields) && fields.size() == 2;
					const bool isHeader = firstNonEmptyRow && valid && IsHeaderRow(fields);
					firstNonEmptyRow = false;

					if (!isHeader) {
						FuelRecord parsedRecord = {};
						AnnotationResult mileageAnnotation = AnnotationResult::None;
						AnnotationResult amountAnnotation = AnnotationResult::None;
						if (valid) valid = ParseFuelRecord(fields, parsedRecord, mileageAnnotation, amountAnnotation);

						if (valid) {
							if (!IsCsvRecordCountSupported(importedCount)) {
								MessageBox(hWnd, L"The CSV contains more than 100,000 records. Split it into smaller files and try again.", L"Error", MB_ICONERROR);
								return;
							}
							importedRecords.push_back(std::move(parsedRecord));
							++importedCount;
							if (mileageAnnotation == AnnotationResult::Informational || amountAnnotation == AnnotationResult::Informational) {
								++informationalAnnotationCount;
							}
						} else {
							++invalidCount;
							if (mileageAnnotation == AnnotationResult::Reject || amountAnnotation == AnnotationResult::Reject) ++rejectedAnnotationCount;
							else if (mileageAnnotation == AnnotationResult::Unclear || amountAnnotation == AnnotationResult::Unclear) ++unclearAnnotationCount;
							if (invalidLineCount < static_cast<int>(_countof(invalidLines))) invalidLines[invalidLineCount++] = lineNumber;
						}
					}
				}
				UpdateCsvQuoteState(row, inQuotedRecord);
				contents[end] = savedTerminator;
			}

			if (lineEnd == std::wstring::npos) break;
			lineStart = lineEnd + 1;
			if (contents[lineEnd] == 13 && lineStart < contentLength && contents[lineStart] == 10) ++lineStart;
		}
	} catch (const std::bad_alloc&) {
		MessageBox(hWnd, L"Not enough memory to read or calculate the file. Existing data was kept.", L"Error", MB_ICONERROR);
		return;
	}

	if (importedCount == 0) {
		WCHAR errorMessage[512];
		int written = swprintf_s(errorMessage, _countof(errorMessage),
			L"No valid rows found. Skipped %d row(s); marked invalid: %d; unclear note: %d. Existing data was kept.",
			invalidCount, rejectedAnnotationCount, unclearAnnotationCount);
		if (invalidCount > 0 && written > 0 && static_cast<size_t>(written) < _countof(errorMessage)) {
			int appended = swprintf_s(errorMessage + written, _countof(errorMessage) - written, L" Lines:");
			if (appended > 0) written += appended;
			for (int i = 0; i < invalidLineCount && written > 0 && static_cast<size_t>(written) < _countof(errorMessage); ++i) {
				appended = swprintf_s(errorMessage + written, _countof(errorMessage) - written, L" %d", invalidLines[i]);
				if (appended <= 0) break;
				written += appended;
			}
			if (invalidCount > invalidLineCount && written > 0 && static_cast<size_t>(written) < _countof(errorMessage)) {
				swprintf_s(errorMessage + written, _countof(errorMessage) - written, L" ...");
			}
		}
		MessageBox(hWnd, errorMessage, L"Import failed", MB_OK | MB_ICONERROR);
		return;
	}

	g_records = std::move(importedRecords);
	wcscpy_s(g_szFilePath, _countof(g_szFilePath), szFile);
	SetWindowText(g_hEditPath, g_szFilePath);
	EnableWindow(g_hBtnOpenFolder, TRUE);
	ListView_DeleteAllItems(g_hListData);
	if (!AddToListView(g_hListData, g_records)) {
		MessageBox(hWnd, L"The data was imported, but the list could not display every row. Calculation still includes all imported records.", L"Display warning", MB_OK | MB_ICONWARNING);
	}
	CalculateAvg(hWnd);

	WCHAR msg[512];
	int written = swprintf_s(msg, _countof(msg),
		L"Imported %d record(s), including %d with informational notes; skipped %d row(s). Marked invalid: %d; unclear note: %d.",
		importedCount, informationalAnnotationCount, invalidCount, rejectedAnnotationCount, unclearAnnotationCount);
	if (invalidCount > 0 && written > 0 && static_cast<size_t>(written) < _countof(msg)) {
		int appended = swprintf_s(msg + written, _countof(msg) - written, L" Lines:");
		if (appended > 0) written += appended;
		for (int i = 0; i < invalidLineCount && written > 0 && static_cast<size_t>(written) < _countof(msg); ++i) {
			appended = swprintf_s(msg + written, _countof(msg) - written, L" %d", invalidLines[i]);
			if (appended <= 0) break;
			written += appended;
		}
		if (invalidCount > invalidLineCount && written > 0 && static_cast<size_t>(written) < _countof(msg)) {
			swprintf_s(msg + written, _countof(msg) - written, L" ...");
		}
		MessageBox(hWnd, msg, L"Import completed with warnings", MB_OK | MB_ICONWARNING);
	} else {
		MessageBox(hWnd, msg, L"Import complete", MB_OK | MB_ICONINFORMATION);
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
		MessageBox(hWnd, L"Import a CSV file first.", L"Information", MB_OK | MB_ICONINFORMATION);
		return;
	}
	if (reinterpret_cast<INT_PTR>(ShellExecuteW(hWnd, L"open", L"explorer.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL)) <= 32) {
		MessageBox(hWnd, L"Unable to open the folder containing the CSV file.", L"Error", MB_OK | MB_ICONERROR);
	}
}

static bool FormatListValue(const std::wstring& value, std::wstring& formatted) {
	BigDecimal decimal;
	if (!BigDecimal::ParseValue(value, decimal)) return false;
	formatted = decimal.ToDisplayString();
	return true;
}

// 添加到ListView
bool AddToListView(HWND hListView, const std::vector<FuelRecord>& records) {
	if (!hListView) return false;
	try {
		for (size_t i = 0; i < records.size(); ++i) {
			std::wstring mileageText, amountText;
			if (!FormatListValue(records[i].mileage, mileageText) ||
				!FormatListValue(records[i].amount, amountText)) return false;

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
	if (g_records.empty()) {
		MessageBox(hWnd, L"Please import CSV file first", L"Information", MB_ICONINFORMATION);
		return;
	}

	try {
		BigDecimal totalMileage, totalAmount;
		for (const FuelRecord& record : g_records) {
			BigDecimal mileage, amount, nextMileage, nextAmount;
			if (!BigDecimal::ParseValue(record.mileage, mileage) || !BigDecimal::ParseValue(record.amount, amount)) {
				SetWindowText(g_hStaticResult, L"Average: could not represent the totals with available system resources");
				return;
			}
			if (!totalMileage.CanAddWithinCalculationLimit(mileage, kMaxCalculationDigits) ||
				!totalAmount.CanAddWithinCalculationLimit(amount, kMaxCalculationDigits)) {
				SetWindowText(g_hStaticResult, L"Average: totals exceed the supported decimal precision (4,096 digits)");
				return;
			}
			if (!BigDecimal::Add(totalMileage, mileage, nextMileage) || !BigDecimal::Add(totalAmount, amount, nextAmount)) {
				SetWindowText(g_hStaticResult, L"Average: could not represent the totals with available system resources");
				return;
			}
			if (!nextMileage.IsWithinCalculationLimit(kMaxCalculationDigits) ||
				!nextAmount.IsWithinCalculationLimit(kMaxCalculationDigits)) {
				SetWindowText(g_hStaticResult, L"Average: totals exceed the supported decimal precision (4,096 digits)");
				return;
			}
			totalMileage = std::move(nextMileage);
			totalAmount = std::move(nextAmount);
		}

		if (totalMileage.IsZero()) {
			SetWindowText(g_hStaticResult, L"Average: Total mileage is 0, cannot calculate");
			return;
		}
		BigDecimal average;
		if (!totalAmount.CanDivideWithinCalculationLimit(totalMileage, kMaxCalculationDigits)) {
			SetWindowText(g_hStaticResult, L"Average: result exceeds the supported decimal precision (4,096 digits)");
			return;
		}
		if (!BigDecimal::Divide(totalAmount, totalMileage, average)) {
			SetWindowText(g_hStaticResult, L"Average: could not represent the result with available system resources");
			return;
		}
		if (!average.IsWithinCalculationLimit(kMaxCalculationDigits)) {
			SetWindowText(g_hStaticResult, L"Average: result exceeds the supported decimal precision (4,096 digits)");
			return;
		}
		const std::wstring averageText = average.ToDisplayString();
		const std::wstring result = L"Average: " + averageText + L" Yuan/km (Total: " + totalMileage.ToDisplayString() +
			L"km, Cost: " + totalAmount.ToDisplayString() + L"Yuan)";
		SetWindowText(g_hStaticResult, result.c_str());
	} catch (const std::bad_alloc&) {
		SetWindowText(g_hStaticResult, L"Average: not enough memory to calculate totals");
	}
}

// 释放记录内存
void FreeRecords() {
	g_records.clear();
}
