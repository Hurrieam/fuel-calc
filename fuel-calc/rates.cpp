#include "rates.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Web.Http.h>
#include <winrt/Windows.Networking.Connectivity.h>
#include <cmath>
#include <ctime>
#include <algorithm>
#include <chrono>
#include <map>
#include <set>

#pragma comment(lib, "windowsapp.lib")

namespace fx {
using namespace winrt::Windows;
using Json = Data::Json::JsonObject;
using Request = Foundation::IAsyncOperationWithProgress<winrt::hstring, Web::Http::HttpProgress>;
static constexpr LPCWSTR key = L"Software\\FuelCalc";
static constexpr LPCWSTR endpoints[] = {
    L"https://open.er-api.com/v6/latest/CNY",
    L"https://registry.npmmirror.com/@fawazahmed0/currency-api/latest/files/v1/currencies/cny.json"
};
static size_t source;
static Request request{nullptr};
static Json rates{nullptr};
static time_t updated, nextAttempt;
static ULONGLONG started;
static ULONGLONG checkConnectionAt;
static bool loaded, cached, mirrorRates;

static double ReadRate(const Json& table, LPCWSTR code) {
    const double n = table.GetNamedNumber(code);
    if (!std::isfinite(n) || n <= 0 || n > 1e8) throw winrt::hresult_invalid_argument();
    return n;
}

// The mirror supplies a calendar date, without a time or timezone.
static time_t MirrorDate(std::wstring_view date) {
    using namespace std::chrono;
    if (date.size() != 10 || date[4] != L'-' || date[7] != L'-') return 0;
    int parts[3]{};
    for (size_t i = 0; i < date.size(); ++i) {
        if (i == 4 || i == 7) continue;
        if (date[i] < L'0' || date[i] > L'9') return 0;
        auto& part = parts[i < 4 ? 0 : i < 7 ? 1 : 2];
        part = part * 10 + (date[i] - L'0');
    }
    const year_month_day day = year(parts[0]) / parts[1] / parts[2];
    if (!day.ok() || parts[0] < 1970 || parts[0] > 3000) return 0;
    return system_clock::to_time_t(sys_days(day));
}

// Both formats can be read from the cache, including older installations.
static bool Accept(const winrt::hstring& body, bool fromCache) {
    try {
        if (body.size() > 32768) return false;
        const auto root = Json::Parse(body);
        const bool mirror = fromCache ? root.HasKey(L"cny") : source == 1;
        Json table;
        double stamp;
        if (mirror) {
            stamp = static_cast<double>(MirrorDate(root.GetNamedString(L"date")));
            const auto data = root.GetNamedObject(L"cny");
            for (auto code : codes) {
                std::wstring lower(code);
                for (auto& ch : lower) ch += L'a' - L'A';
                table.SetNamedValue(code, Data::Json::JsonValue::CreateNumberValue(ReadRate(data, lower.c_str())));
            }
        } else {
            if (root.GetNamedString(L"result") != L"success" || root.GetNamedString(L"base_code") != L"CNY") return false;
            table = root.GetNamedObject(L"rates");
            for (auto code : codes) ReadRate(table, code);
            stamp = root.GetNamedNumber(L"time_last_update_unix");
        }
        const auto now = time(nullptr);
        if (ReadRate(table, L"CNY") != 1 || !(stamp > 0 && stamp >= updated && stamp <= now + 3600)) return false;
        if (!fromCache && now - stamp > 2 * 86400) return false;
        rates = table;
        mirrorRates = mirror;
        updated = static_cast<time_t>(stamp);
        cached = fromCache;
        nextAttempt = (std::max)(updated + 86400, fromCache ? time_t{} : time(nullptr) + 3600);
        return true;
    } catch (const winrt::hresult_error&) {
        return false;
    }
}

static Request Fetch(LPCWSTR url) {
    return Web::Http::HttpClient().GetStringAsync(Foundation::Uri(url));
}

static bool Begin(size_t first, Request (*fetch)(LPCWSTR)) {
    for (source = first; source < _countof(endpoints); ++source) {
        try {
            started = GetTickCount64();
            request = fetch(endpoints[source]);
            if (request) return true;
        } catch (const winrt::hresult_error&) {}
    }
    return false;
}

static bool Connected() {
    using namespace Networking::Connectivity;
    try {
        const auto profile = NetworkInformation::GetInternetConnectionProfile();
        // A local network may still provide access through a proxy.
        return profile && profile.GetNetworkConnectivityLevel() != NetworkConnectivityLevel::None;
    } catch (const winrt::hresult_error&) {
        return true; // If the OS cannot tell, try the actual endpoints.
    }
}

static bool CheckConnection(bool (*connected)()) {
    checkConnectionAt = connected() ? 0 : GetTickCount64() + 5000;
    return !checkConnectionAt;
}

static void Start(bool (*connected)()) {
    if (!loaded) {
        loaded = true;
        WCHAR data[32769] = {};
        DWORD bytes = sizeof(data);
        if (RegGetValue(HKEY_CURRENT_USER, key, L"Rates", RRF_RT_REG_SZ, nullptr, data, &bytes) == ERROR_SUCCESS)
            Accept(winrt::hstring(data), true);
    }
    if (request || time(nullptr) < nextAttempt || !CheckConnection(connected)) return;
    nextAttempt = time(nullptr) + 60;
    Begin(0, Fetch);
}

static void Save(const winrt::hstring& body) {
    RegSetKeyValue(HKEY_CURRENT_USER, key, L"Rates", REG_SZ, body.c_str(),
        static_cast<DWORD>((body.size() + 1) * sizeof(WCHAR)));
}

static bool PollRequest(Request (*fetch)(LPCWSTR), void (*save)(const winrt::hstring&)) {
    if (!request) return false;
    try {
        const auto status = request.Status();
        if (status == Foundation::AsyncStatus::Started) {
            if (GetTickCount64() - started < 8000) return false;
            request.Cancel();
        } else if (status == Foundation::AsyncStatus::Completed) {
            const auto body = request.GetResults();
            if (Accept(body, false)) {
                save(body);
                request = nullptr;
                return true;
            }
        }
    } catch (const winrt::hresult_error&) {}
    request = nullptr;
    // Keep the UI in the fetching state until the last attempt finishes.
    return !Begin(source + 1, fetch);
}

static std::map<std::wstring,Json> archive;
static std::map<std::wstring,std::wstring> origins;
static LPCWSTR historyKey=L"Software\\FuelCalc\\HistoryV1";
static std::set<std::wstring> pending,failed;
static Request daily{nullptr};
static ULONGLONG dailyStart;
static bool alternate;
void ResetHistory() {
    try { if(daily) daily.Cancel(); } catch(const winrt::hresult_error&) {}
    daily=nullptr; pending.clear(); failed.clear(); alternate=false;
}
bool HistoryBusy(){return !pending.empty();}
std::vector<std::wstring> CachedDays(size_t& bytes) {
    bytes=0;
    std::vector<std::wstring> dates;
    HKEY handle{};
    if(RegOpenKeyExW(HKEY_CURRENT_USER,historyKey,0,KEY_QUERY_VALUE,&handle)!=ERROR_SUCCESS) return dates;
    for(DWORD i=0;;++i) {
        WCHAR name[64]{};
        DWORD length=_countof(name),size=0,type=0;
        auto status=RegEnumValueW(handle,i,name,&length,nullptr,&type,nullptr,&size);
        if(status==ERROR_MORE_DATA) continue;
        if(status!=ERROR_SUCCESS) break;
        if(type==REG_SZ && MirrorDate(name)) {dates.emplace_back(name);bytes+=size;}
    }
    RegCloseKey(handle);
    std::sort(dates.begin(),dates.end());
    return dates;
}
void RefreshDays() {
    size_t bytes;
    for(auto& day:CachedDays(bytes)) {failed.erase(day); pending.insert(day);}
}
bool ClearDays() {
    ResetHistory();
    archive.clear(); origins.clear();
    size_t bytes;
    bool ok=true;
    for(auto& day:CachedDays(bytes))
        if(RegDeleteKeyValueW(HKEY_CURRENT_USER,historyKey,day.c_str())!=ERROR_SUCCESS) ok=false;
    return ok;
}
static bool StoreDay(const std::wstring& day,const winrt::hstring& body,bool backup=false,bool disk=false) {
    try {
        if(body.size()>32768) return false;
        auto root=Json::Parse(body);
        if(root.GetNamedString(L"date")!=day.c_str()) return false;
        auto table=root.GetNamedObject(L"cny");
        if(ReadRate(table,L"cny")!=1) return false;
        bool usable=false;
        for(auto code:codes) {
            std::wstring lower(code);
            for(auto& ch:lower) ch+=32;
            if(lower!=L"cny" && table.HasKey(lower)) { ReadRate(table,lower.c_str()); usable=true; }
        }
        if(!usable) return false;
        archive.insert_or_assign(day,table);
        origins[day]=std::wstring(backup?L"currency-api.pages.dev":L"cdn.jsdelivr.net")+(disk?L" • cache":L"");
        return true;
    } catch(const winrt::hresult_error&) {return false;}
}
static bool SaveDay(const std::wstring& day,const winrt::hstring& body,bool backup,LPCWSTR path=historyKey) {
    if(!StoreDay(day,body,backup)) return false;
    const std::wstring data=std::wstring(backup?L"1":L"0")+body.c_str();
    RegSetKeyValueW(HKEY_CURRENT_USER,path,day.c_str(),REG_SZ,data.c_str(),static_cast<DWORD>((data.size()+1)*sizeof(WCHAR)));
    return true;
}
static bool LoadDay(const std::wstring& day,LPCWSTR path=historyKey) {
    DWORD bytes=0;
    if(RegGetValueW(HKEY_CURRENT_USER,path,day.c_str(),RRF_RT_REG_SZ,nullptr,nullptr,&bytes)!=ERROR_SUCCESS ||
        bytes<6 || bytes>32770*sizeof(WCHAR)) return false;
    std::wstring data(bytes/sizeof(WCHAR)+1,0);
    if(RegGetValueW(HKEY_CURRENT_USER,path,day.c_str(),RRF_RT_REG_SZ,nullptr,data.data(),&bytes)!=ERROR_SUCCESS ||
        (data[0]!=L'0' && data[0]!=L'1')) return false;
    return StoreDay(day,winrt::hstring(data.c_str()+1),data[0]==L'1',true);
}
Quote Historical(const std::wstring& day,const std::wstring& from,const std::wstring& to) {
    Quote q;
    if(!MirrorDate(day) || MirrorDate(day)>time(nullptr)) return q;
    if(!archive.contains(day) && !LoadDay(day)) { if(!failed.contains(day)) pending.insert(day); return q; }
    auto number=[&](std::wstring code) {
        for(auto& ch:code) ch+=32;
        WCHAR text[64]; swprintf_s(text,L"%.15g",ReadRate(archive.at(day),code.c_str()));
        return std::wstring(text);
    };
    try { q.fromRate=number(from); q.toRate=number(to); q.attribution=origins.at(day); q.available=true; }
    catch(const winrt::hresult_error&) {}
    return q;
}
static bool PollHistory() {
    if(pending.empty()) return false;
    static std::wstring day;
    bool ok=false;
    try {
        if(!daily) {
            day=*pending.begin();
            if(!Connected()) {failed.insert(pending.begin(),pending.end()); pending.clear(); alternate=false; return true;}
            const auto url=alternate ? L"https://"+day+L".currency-api.pages.dev/v1/currencies/cny.json" :
                L"https://cdn.jsdelivr.net/npm/@fawazahmed0/currency-api@"+day+L"/v1/currencies/cny.json";
            dailyStart=GetTickCount64(); daily=Fetch(url.c_str()); return false;
        }
        if(daily.Status()==Foundation::AsyncStatus::Started) {
            if(GetTickCount64()-dailyStart<8000) return false;
            daily.Cancel();
        } else if(daily.Status()==Foundation::AsyncStatus::Completed) ok=SaveDay(day,daily.GetResults(),alternate);
    } catch(const winrt::hresult_error&) {}
    daily=nullptr;
    if(!ok && !alternate){alternate=true; return false;}
    if(!ok) failed.insert(day);
    alternate=false; pending.erase(day);
    return pending.empty();
}
bool Poll() {
    if(PollHistory()) return true;
    if (checkConnectionAt && GetTickCount64() >= checkConnectionAt)
        return CheckConnection(Connected);
    const bool finished = PollRequest(Fetch, Save);
    if (finished && source == _countof(endpoints) && !CheckConnection(Connected))
        nextAttempt = 0;
    return finished;
}

// Currency API (CC0), CNY table on 2026-12-25, in the same order as codes.
// Keep this snapshot separate from the writable cache and refresh schedule.
static double BuiltInRate(const std::wstring& code) {
    static constexpr double snapshot[] = {
        1, 0.14960141, 4.93353212, 24.22656928, 199.57869779, 0.13977586, 12.27513171,
        1.17246799, 0.11700214, 0.21461123, 0.22956161, 0.12910451, 2.96886379,
        1.20764203, 0.27743934, 0.19435159, 13.89838193
    };
    static_assert(_countof(snapshot) == _countof(codes));
    for (size_t i = 0; i < _countof(codes); ++i)
        if (code == codes[i]) return snapshot[i];
    return 0;
}

static Quote GetQuote(const std::wstring& from, const std::wstring& to, bool (*connected)()) {
    Quote q;
    if (from == to) {
        q.available = true;
        return q;
    }
    Start(connected);
    const bool builtIn = !rates;
    const double a = builtIn ? BuiltInRate(from) : ReadRate(rates, from.c_str());
    const double b = builtIn ? BuiltInRate(to) : ReadRate(rates, to.c_str());
    if (!a || !b) return q;
    WCHAR value[64];
    swprintf_s(value, L"%.15g", a);
    q.fromRate = value;
    swprintf_s(value, L"%.15g", b);
    q.toRate = value;
    WCHAR date[16] = L"2026-12-25";
    if (!builtIn) {
        tm utc = {};
        gmtime_s(&utc, &updated);
        wcsftime(date, _countof(date), L"%Y-%m-%d", &utc);
    }
    swprintf_s(value, L"1 %s ≈ %.7g %s", from.c_str(), b / a, to.c_str());
    q.status = lang::FormatNumbers(value) + L"  ·  " + date;
    q.attribution = builtIn || mirrorRates ? L"Currency API" : L"Rates by ExchangeRate-API";
    if (builtIn) q.attribution = std::wstring(lang::builtIn()) + L"  ·  " + q.attribution;
    else if (cached || time(nullptr) >= updated + 86400) q.status += std::wstring(L"  ·  ") + lang::cached();
    q.available = true;
    return q;
}

Quote Get(const std::wstring& from, const std::wstring& to) {
    return GetQuote(from, to, Connected);
}

void Close() {
    ResetHistory(); archive.clear(); origins.clear();
    try { if (request) request.Cancel(); } catch (const winrt::hresult_error&) {}
    request = nullptr;
    rates = nullptr;
}
}
