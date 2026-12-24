#pragma once
#include <windows.h>
#include <string>
#include <vector>

struct FuelRecord {
	std::wstring mileage;
	std::wstring amount;
};

extern std::vector<FuelRecord> g_records;

// 在 main.cpp 中也会定义这些 HWND
extern HWND g_hListData;

// 功能函数
void ImportCSV(HWND hWnd);
void OpenCsvFolder(HWND hWnd);
void CalculateAvg(HWND hWnd);
void FreeRecords();
bool AddToListView(HWND hListView, const std::vector<FuelRecord>& records);
