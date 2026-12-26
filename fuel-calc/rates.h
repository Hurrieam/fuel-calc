#pragma once
#include "language.h"
#include <string>
#include <vector>

namespace fx {
inline constexpr LPCWSTR codes[] = {
    L"CNY", L"USD", L"TWD", L"JPY", L"KRW", L"EUR", L"RUB",
    L"HKD", L"GBP", L"CAD", L"AUD", L"CHF", L"MXN", L"MOP", L"NZD", L"SGD", L"INR"
};

// Same order as codes. The importer also accepts these names in any UI language.
inline constexpr lang::Text currencyNames[] = {
    {L"Chinese yuan", L"人民币", L"人民幣", L"中国人民元", L"중국 위안", L"Yuan chinois", L"Chinesischer Yuan", L"Yuan chino", L"Китайский юань"},
    {L"US dollar", L"美元", L"美元", L"米ドル", L"미국 달러", L"Dollar américain", L"US-Dollar", L"Dólar estadounidense", L"Доллар США"},
    {L"Taiwan dollar", L"新台币", L"新臺幣", L"台湾ドル", L"대만 달러", L"Dollar taïwanais", L"Taiwan-Dollar", L"Dólar taiwanés", L"Тайваньский доллар"},
    {L"Japanese yen", L"日元", L"日圓", L"日本円", L"일본 엔", L"Yen japonais", L"Japanischer Yen", L"Yen japonés", L"Японская иена"},
    {L"South Korean won", L"韩元", L"韓元", L"韓国ウォン", L"대한민국 원", L"Won sud-coréen", L"Südkoreanischer Won", L"Won surcoreano", L"Южнокорейская вона"},
    {L"Euro", L"欧元", L"歐元", L"ユーロ", L"유로", L"Euro", L"Euro", L"Euro", L"Евро"},
    {L"Russian ruble", L"卢布", L"盧布", L"ロシアルーブル", L"러시아 루블", L"Rouble russe", L"Russischer Rubel", L"Rublo ruso", L"Российский рубль"},
    {L"Hong Kong dollar", L"港币", L"港幣", L"香港ドル", L"홍콩 달러", L"Dollar de Hong Kong", L"Hongkong-Dollar", L"Dólar de Hong Kong", L"Гонконгский доллар"},
    {L"British pound", L"英镑", L"英鎊", L"英ポンド", L"영국 파운드", L"Livre sterling", L"Britisches Pfund", L"Libra esterlina", L"Фунт стерлингов"},
    {L"Canadian dollar", L"加元", L"加幣", L"カナダドル", L"캐나다 달러", L"Dollar canadien", L"Kanadischer Dollar", L"Dólar canadiense", L"Канадский доллар"},
    {L"Australian dollar", L"澳元", L"澳幣", L"豪ドル", L"호주 달러", L"Dollar australien", L"Australischer Dollar", L"Dólar australiano", L"Австралийский доллар"},
    {L"Swiss franc", L"瑞士法郎", L"瑞士法郎", L"スイスフラン", L"스위스 프랑", L"Franc suisse", L"Schweizer Franken", L"Franco suizo", L"Швейцарский франк"},
    {L"Mexican peso", L"墨西哥比索", L"墨西哥披索", L"メキシコペソ", L"멕시코 페소", L"Peso mexicain", L"Mexikanischer Peso", L"Peso mexicano", L"Мексиканское песо"},
    {L"Macanese pataca", L"澳门元", L"澳門元", L"マカオパタカ", L"마카오 파타카", L"Pataca de Macao", L"Macau-Pataca", L"Pataca de Macao", L"Патака Макао"},
    {L"New Zealand dollar", L"新西兰元", L"紐西蘭元", L"ニュージーランドドル", L"뉴질랜드 달러", L"Dollar néo-zélandais", L"Neuseeland-Dollar", L"Dólar neozelandés", L"Новозеландский доллар"},
    {L"Singapore dollar", L"新加坡元", L"新加坡元", L"シンガポールドル", L"싱가포르 달러", L"Dollar de Singapour", L"Singapur-Dollar", L"Dólar de Singapur", L"Сингапурский доллар"},
    {L"Indian rupee", L"印度卢比", L"印度盧比", L"インドルピー", L"인도 루피", L"Roupie indienne", L"Indische Rupie", L"Rupia india", L"Индийская рупия"}
};
static_assert(_countof(codes) == _countof(currencyNames));

inline LPCWSTR CurrencyName(const std::wstring& code) {
    for (size_t i = 0; i < _countof(codes); ++i)
        if (code == codes[i]) return currencyNames[i]();
    return code.c_str();
}

constexpr LPCWSTR Currency(lang::Language language) {
    switch (language) {
    case lang::Language::Simplified: return L"CNY";
    case lang::Language::Traditional: return L"TWD";
    case lang::Language::Japanese: return L"JPY";
    case lang::Language::Korean: return L"KRW";
    case lang::Language::French:
    case lang::Language::German:
    case lang::Language::Spanish: return L"EUR";
    case lang::Language::Russian: return L"RUB";
    default: return L"USD";
    }
}

struct Units {
    LPCWSTR currency;
    bool miles;
};

// Windows display language and Country or region are separate preferences.
inline std::wstring UserRegion() {
    WCHAR region[16]{};
    if (GetUserDefaultGeoName(region, _countof(region)) > 0 && lstrlenW(region) == 2 &&
        wcscmp(region, L"XX")) return region;
    if (GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SISO3166CTRYNAME, region, _countof(region)))
        return region;
    return {};
}

constexpr Units LocalUnits(lang::Language language, std::wstring_view region) {
    using lang::Language;
    if (language == Language::French && region == L"CA") return {L"CAD", false};
    if ((language == Language::French || language == Language::German) && region == L"CH") return {L"CHF", false};
    if (language == Language::Spanish && region == L"MX") return {L"MXN", false};
    if (language == Language::Traditional && region == L"HK") return {L"HKD", false};
    if (language == Language::Traditional && region == L"MO") return {L"MOP", false};
    if (language == lang::Language::English) {
        if (region == L"NZ") return {L"NZD", false};
        if (region == L"SG") return {L"SGD", false};
        if (region == L"IN") return {L"INR", false};
        if (region == L"GB") return {L"GBP", true};
        if (region == L"CA") return {L"CAD", false};
        if (region == L"AU") return {L"AUD", false};
        if (region == L"IE") return {L"EUR", false};
        if (region == L"HK") return {L"HKD", false};
        return {L"USD", true};
    }
    return {Currency(language), false};
}

struct Quote {
    std::wstring fromRate = L"1", toRate = L"1", status, attribution;
    bool available = false;
};

Quote Get(const std::wstring& from, const std::wstring& to);
Quote Historical(const std::wstring& date,const std::wstring& from,const std::wstring& to);
void ResetHistory();
bool HistoryBusy();
std::vector<std::wstring> CachedDays(size_t& bytes);
void RefreshDays();
bool ClearDays();
bool Poll();
void Close();
}
