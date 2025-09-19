#undef UNICODE
#include <windows.h>
#include <stdio.h>
#include <commctrl.h>
#include "resource.h"

#pragma warning(disable : 4996)

bool Terminate = false;
HWND hMainWnd = 0;
HANDLE hClock = 0;
bool ClockPaused = false;
HFONT hfont;
HBRUSH hBrush;
HANDLE bitImageStop, bitImagePlay;
HICON hIcon;

BOOL CALLBACK MainWndProc(HWND, UINT, WPARAM, LPARAM);

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
	hfont = CreateFont(70, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, FF_SWISS, "Arial");
	hBrush = CreateSolidBrush(RGB(242, 242, 242));
	bitImageStop = (HBITMAP)LoadImage(hInstance, MAKEINTRESOURCE(IDB_STOP), IMAGE_BITMAP, 40, 40, LR_LOADTRANSPARENT);
	bitImagePlay = (HBITMAP)LoadImage(hInstance, MAKEINTRESOURCE(IDB_PLAY), IMAGE_BITMAP, 40, 40, LR_LOADTRANSPARENT);
	hIcon = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(IDI_OS), IMAGE_ICON, 32, 32, 0);
	DialogBox(hInstance, MAKEINTRESOURCE(IDD_MAINDIALOG), NULL, DLGPROC(MainWndProc));
	return 0;
}

DWORD WINAPI ClockThread(LPVOID lpParameter) {
	while (!Terminate) {
		char timestr[9];
		SYSTEMTIME time;
		GetLocalTime(&time);
		sprintf(timestr, "%.2d:%.2d:%.2d", time.wHour, time.wMinute, time.wSecond);
		SetDlgItemText(hMainWnd, IDC_CLOCK, timestr);
		Sleep(250);
	}
	return 0;
}

bool BrowseFileName(HWND Wnd, char* FileName) {
	OPENFILENAME ofn = { 0 };
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = Wnd;
	ofn.lpstrFilter = ("All\0*.*\0");
	ofn.lpstrFile = FileName;
	ofn.nMaxFile = MAX_PATH;
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
	ofn.lpstrDefExt = "exe";

	return GetOpenFileName(&ofn);
}

void startProcess(HWND wnd) {
	HANDLE procHandle;
	char buf[100];
	GetDlgItemText(wnd, IDC_COMMANDLINE, buf, 100);
	STARTUPINFO si;
	ZeroMemory(&si, sizeof(si));
	si.cb = sizeof(si);

	PROCESS_INFORMATION pi;
	ZeroMemory(&pi, sizeof(pi));

	if (CreateProcess(NULL, buf, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
		CloseHandle(pi.hProcess);
		CloseHandle(pi.hThread);
	}
}

unsigned __int64 SystemTimeToInt(SYSTEMTIME Time) {
	FILETIME ft;
	SystemTimeToFileTime(&Time, &ft);
	ULARGE_INTEGER fti;
	fti.HighPart = ft.dwHighDateTime;
	fti.LowPart = ft.dwLowDateTime;
	return fti.QuadPart;
}

DWORD WINAPI ScheduleThread(LPVOID lpParameter) {
	SYSTEMTIME time{}, currentTime;
	char timestr[9];

	SendDlgItemMessage(hMainWnd, IDC_TIME, DTM_GETSYSTEMTIME, 0, (LPARAM)&time);
	unsigned __int64 inputTimeInt = SystemTimeToInt(time);

	while (!Terminate) {
		GetLocalTime(&currentTime);
		unsigned __int64 currentTimeInt = SystemTimeToInt(currentTime);
		if (currentTimeInt >= inputTimeInt) {
			break;
		}
		Sleep(10);
	}
	sprintf(timestr, "%.2d:%.2d:%.2d", time.wHour, time.wMinute, time.wSecond);
	int index = SendDlgItemMessage(hMainWnd, IDC_TIMELIST, LB_FINDSTRINGEXACT, -1, (LPARAM)timestr);
	if (index != LB_ERR && !Terminate) {
		startProcess(hMainWnd);
		SendDlgItemMessage(hMainWnd, IDC_TIMELIST, LB_DELETESTRING, index, 0);
	}
	return 0;
}

void pauseClock(HWND wnd) {
	if (!ClockPaused) {
		SuspendThread(hClock);
		ClockPaused = true;
		SendDlgItemMessage(wnd, IDC_PAUSE, BM_SETIMAGE, IMAGE_BITMAP, (LPARAM)bitImagePlay);
	}
	else {
		ResumeThread(hClock);
		ClockPaused = false;
		SendDlgItemMessage(wnd, IDC_PAUSE, BM_SETIMAGE, IMAGE_BITMAP, (LPARAM)bitImageStop);
	}
	InvalidateRect(GetDlgItem(wnd, IDC_CLOCK), NULL, TRUE);
}

void addTimeToList(HWND wnd) {
	SYSTEMTIME time{}, currentTime;
	char timestr[9];

	SendDlgItemMessage(wnd, IDC_TIME, DTM_GETSYSTEMTIME, 0, (LPARAM)&time);
	GetLocalTime(&currentTime);

	unsigned __int64 inputTimeInt = SystemTimeToInt(time);
	unsigned __int64 currentTimeInt = SystemTimeToInt(currentTime);

	if (inputTimeInt > currentTimeInt) {
		sprintf(timestr, "%.2d:%.2d:%.2d", time.wHour, time.wMinute, time.wSecond);
		SendDlgItemMessage(wnd, IDC_TIMELIST, LB_ADDSTRING, 0, (LPARAM)timestr);
		HANDLE hSchedule = CreateThread(NULL, 0, ScheduleThread, NULL, 0, NULL);
		if (hSchedule != NULL) {
			CloseHandle(hSchedule);
		}
	}
}

void removeTimeFromList(HWND wnd) {
	int Pos = SendDlgItemMessage(wnd, IDC_TIMELIST, LB_GETCURSEL, 0, 0);
	SendDlgItemMessage(wnd, IDC_TIMELIST, LB_DELETESTRING, Pos, 0);
}

void programInterface(HWND wnd) {
	SendDlgItemMessage(wnd, IDC_CLOCK, WM_SETFONT, (WPARAM)hfont, TRUE);
	SendDlgItemMessage(wnd, IDC_PAUSE, BM_SETIMAGE, IMAGE_BITMAP, (LPARAM)bitImageStop);
	SendMessage(wnd, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
	SendMessage(wnd, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);

}

BOOL CALLBACK MainWndProc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam) {
	switch (Msg) {
	case WM_INITDIALOG:
	{
		programInterface(hWnd);
		char filename[MAX_PATH] = "notepad.exe";
		SetDlgItemText(hWnd, IDC_COMMANDLINE, filename);
	}
	hMainWnd = hWnd;
	hClock = CreateThread(NULL, 0, ClockThread, NULL, 0, NULL);
	return TRUE;
	case WM_CTLCOLORSTATIC:
	{
		HDC hdcStatic = (HDC)wParam;
		HWND hMain = (HWND)lParam;
		SetBkColor(hdcStatic, RGB(242, 242, 242));
		if (hMain == GetDlgItem(hMainWnd, IDC_CLOCK)) {
			if (ClockPaused) {
				SetTextColor(hdcStatic, RGB(255, 0, 0));
			}
			else {
				SetTextColor(hdcStatic, RGB(0, 255, 0));
			}
		}
		return (INT_PTR)hBrush;
	}
	case WM_COMMAND:
		switch (LOWORD(wParam)) {
		case IDC_PAUSE:
			pauseClock(hWnd);
			return TRUE;
		case IDC_ADD:
			addTimeToList(hWnd);
			return TRUE;
		case IDC_DELETE:
			removeTimeFromList(hWnd);
			return TRUE;
		case IDC_BROWSE:
		{
			char filename[MAX_PATH] = "";
			if (BrowseFileName(hWnd, filename))
			{
				SetDlgItemText(hWnd, IDC_COMMANDLINE, filename);
			}
		}
		return TRUE;
		case IDOK:
			DestroyWindow(hWnd);
			return TRUE;
		}
		return FALSE;
	case WM_DESTROY:
		Terminate = true;
		Sleep(500);
		CloseHandle(hClock);
		DeleteObject(hfont);
		DeleteObject(hBrush);
		DeleteObject(bitImageStop);
		DeleteObject(bitImagePlay);
		PostQuitMessage(0);
		return TRUE;
	}
	return FALSE;
}