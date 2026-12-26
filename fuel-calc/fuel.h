#pragma once
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>

struct FuelRecord {
	std::wstring mileage;
	std::wstring amount;
	std::wstring date, vehicle, historical;
	std::wstring clock, rateInfo;
	std::wstring currency, stamp;
	std::wstring sourceReading,sourceVehicle;
	std::wstring startDate,sourceAmount,rateValue;
	int includedDays=1,totalDays=1;
	bool explicitUnit=false, miles=false, zoned=false;
	int line=0;
	bool reset=false;
	const std::wstring& DisplayAmount() const { return historical.empty()?amount:historical; }
};

extern std::vector<FuelRecord> g_records;
bool ApplyHistory(const std::wstring& from,const std::wstring& to,bool current=false);
void ShowHistoryCache(HWND owner);
void ExportResults(HWND owner,const std::wstring& source,const std::wstring& rateInfo,bool privacy=false,bool numeric=false);
void ShowFleet(HWND owner,bool rates);

// 在 main.cpp 中也会定义这些 HWND
extern HWND g_hListData;

// 功能函数
void ImportCSV(HWND hWnd, void (*onImported)(HWND, LPCWSTR, bool), LPCWSTR dropped = nullptr, bool preview = false);
void ReviewCSV(HWND owner, bool errorsOnly, void (*onReparsed)(HWND, LPCWSTR, bool));
bool HasCsvIssues();
bool ValidDropPath(std::wstring_view path);
std::wstring ExactCell(size_t index, int column);
const std::wstring& ExactSummary();
void OpenCsvFolder(HWND hWnd);
void CalculateAvg(HWND hWnd);
void FreeRecords();
bool AddToListView(HWND hListView, const std::vector<FuelRecord>& records);
bool SetDisplayRate(HWND list, const std::wstring& currency, const std::wstring& toRate, const std::wstring& fromRate, bool miles = false, bool sourceMiles = false);
std::wstring AmountHeading();
