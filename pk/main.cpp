#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <cmath>
#include <ctime>
#include <cstdio>

#pragma comment(lib, "comctl32.lib")

#define TARIFF_COUNT      3
#define METER_COUNT       5
#define HISTORY_MAX       200

#define ID_EMPLOYEE       1001
#define ID_POINT          1002
#define ID_DAY            1003
#define ID_NIGHT          1004
#define ID_TARIFF         1005
#define IDC_CALC          1006
#define IDC_CLEAR         1007
#define IDC_RESULT        1008
#define IDC_HISTORY       1009
#define IDC_OPENLOG       1010
#define IDC_TAG           1011

#define COLOR_BG          RGB(243, 245, 248)
#define COLOR_CARD        RGB(255, 255, 255)
#define COLOR_LINE        RGB(213, 218, 225)
#define COLOR_TEXT        RGB(33, 39, 49)
#define COLOR_MUTED       RGB(112, 120, 132)
#define COLOR_ACCENT      RGB(28, 104, 92)
#define COLOR_ACCENT_DARK RGB(18, 74, 66)
#define COLOR_ACCENT_HOT  RGB(42, 128, 112)
#define COLOR_OK_BG       RGB(232, 243, 234)
#define COLOR_OK_TEXT     RGB(30, 105, 52)
#define COLOR_FAIL_BG     RGB(250, 236, 236)
#define COLOR_FAIL_TEXT   RGB(163, 42, 42)
#define COLOR_NEUTRAL_BG  RGB(244, 245, 247)

struct TariffInfo
{
    const wchar_t* title;
    double dayRate;
    double nightRate;
    double serviceFee;
};

struct MeterInfo
{
    const wchar_t* code;
    int tariffIndex;
};

static const TariffInfo kTariffs[TARIFF_COUNT] =
{
    { L"Одноставочный", 5.00, 5.00, 120.0 },
    { L"Двухставочный", 6.20, 2.45, 150.0 },
    { L"Зонный",        5.10, 3.30, 200.0 }
};

static const MeterInfo kMeters[METER_COUNT] =
{
    { L"ТУ-11", 0 },
    { L"ТУ-12", 1 },
    { L"ТУ-13", 2 },
    { L"ТУ-14", 2 },
    { L"ТУ-15", 1 }
};

static const double kMarkup = 0.10;
static const double kMinBill = 120.0;
static const wchar_t* kVersion = L"v0.1.0_dev";
static const wchar_t* kJournalFile = L"zhurnal.txt";
static const wchar_t* kHistoryFile = L"istoriya.txt";
static const wchar_t* kSheetFile = L"raschet.txt";

static HFONT gFontBody;
static HFONT gFontLabel;
static HFONT gFontSmall;
static HFONT gFontHead;
static HFONT gFontSub;
static HFONT gFontDial;
static HFONT gFontFixed;

static HBRUSH gBrushBg;
static HBRUSH gBrushCard;
static HBRUSH gBrushOk;
static HBRUSH gBrushFail;

static HWND gEmployee;
static HWND gPoint;
static HWND gDay;
static HWND gNight;
static HWND gTariff;
static HWND gCalc;
static HWND gClear;
static HWND gOpenLog;
static HWND gTag;
static HWND gResult;
static HWND gHistory;

static std::vector<std::wstring> gHistoryLines;
static std::wstring gFolder;
static int gResultMode = 0;
static int gHotButton = 0;
static int gDownButton = 0;

static std::wstring Clip(const std::wstring& raw, size_t max)
{
    size_t begin = 0;
    size_t end = raw.size();

    while (begin < end && (raw[begin] == L' ' || raw[begin] == L'\t' || raw[begin] == L'\r' || raw[begin] == L'\n'))
        begin++;
    while (end > begin && (raw[end - 1] == L' ' || raw[end - 1] == L'\t' || raw[end - 1] == L'\r' || raw[end - 1] == L'\n'))
        end--;

    std::wstring result = raw.substr(begin, end - begin);
    if (result.size() > max)
        result = result.substr(0, max);
    return result;
}

static std::wstring Num(double value)
{
    wchar_t buffer[64];
    double rounded = floor(value + 0.5);
    if (fabs(value - rounded) < 0.005)
        swprintf_s(buffer, 64, L"%d", (int)rounded);
    else
        swprintf_s(buffer, 64, L"%.2f", value);
    return buffer;
}

static bool ParseAmount(const std::wstring& raw, double& result)
{
    std::wstring text = Clip(raw, 9);
    if (text.empty())
        return false;

    std::wstring clean;
    bool commaSeen = false;
    for (size_t i = 0; i < text.size(); i++)
    {
        wchar_t symbol = text[i];
        if (symbol >= L'0' && symbol <= L'9')
        {
            clean.push_back(symbol);
        }
        else if ((symbol == L',' || symbol == L'.') && !commaSeen)
        {
            commaSeen = true;
            clean.push_back(L'.');
        }
        else
        {
            return false;
        }
    }

    if (clean.empty() || clean == L".")
        return false;

    result = _wtof(clean.c_str());
    return result >= 0.0;
}

static std::wstring TodayText()
{
    time_t now = time(NULL);
    struct tm local;
    localtime_s(&local, &now);
    wchar_t buffer[32];
    swprintf_s(buffer, 32, L"%02d.%02d.%04d", local.tm_mday, local.tm_mon + 1, local.tm_year + 1900);
    return buffer;
}

static std::wstring NowText()
{
    time_t now = time(NULL);
    struct tm local;
    localtime_s(&local, &now);
    wchar_t buffer[16];
    swprintf_s(buffer, 16, L"%02d:%02d", local.tm_hour, local.tm_min);
    return buffer;
}

static std::wstring ShortDayText()
{
    time_t now = time(NULL);
    struct tm local;
    localtime_s(&local, &now);
    wchar_t buffer[16];
    swprintf_s(buffer, 16, L"%02d.%02d", local.tm_mday, local.tm_mon + 1);
    return buffer;
}

static std::wstring UserName()
{
    wchar_t name[128];
    DWORD size = 128;
    if (GetUserNameW(name, &size) && name[0] != 0)
        return name;
    return L"";
}

static std::wstring FolderFile(const wchar_t* file)
{
    return gFolder + L"\\" + file;
}

static void WriteLine(FILE* file, const std::wstring& text)
{
    if (file == NULL)
        return;

    std::wstring line = text + L"\r\n";
    int bytes = WideCharToMultiByte(CP_UTF8, 0, line.c_str(), (int)line.size(), NULL, 0, NULL, NULL);
    if (bytes <= 0)
        return;

    std::string data(bytes, '\0');
    WideCharToMultiByte(CP_UTF8, 0, line.c_str(), (int)line.size(), &data[0], bytes, NULL, NULL);
    fwrite(data.data(), 1, data.size(), file);
}

static void AppendFile(const wchar_t* name, const std::wstring& text)
{
    FILE* file = NULL;
    _wfopen_s(&file, FolderFile(name).c_str(), L"ab");
    if (file == NULL)
        return;
    WriteLine(file, text);
    fclose(file);
}

static void WriteJournal(const std::wstring& kind, const std::wstring& text)
{
    AppendFile(kJournalFile, TodayText() + L" " + NowText() + L" | " + kind + L" | " + text);
}

static std::wstring ReadControlOf(HWND control)
{
    int length = GetWindowTextLengthW(control);
    if (length <= 0)
        return L"";

    std::wstring buffer(length + 1, L'\0');
    GetWindowTextW(control, &buffer[0], length + 1);
    buffer.resize(length);
    return buffer;
}

static std::wstring ReadControl(HWND owner, int id)
{
    return ReadControlOf(GetDlgItem(owner, id));
}

static int CurrentTariff()
{
    int index = (int)SendMessageW(gTariff, CB_GETCURSEL, 0, 0);
    if (index < 0 || index >= TARIFF_COUNT)
        return 2;
    return index;
}

static HFONT LoadFont(int height, int weight, const wchar_t* face, BYTE pitch)
{
    return CreateFontW(height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, pitch, face);
}

static HWND PutText(HWND parent, const wchar_t* text, int x, int y, int width, int height, HFONT font, DWORD flags)
{
    HWND label = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_NOPREFIX | flags,
        x, y, width, height, parent, NULL, NULL, NULL);
    SendMessageW(label, WM_SETFONT, (WPARAM)font, TRUE);
    return label;
}

static HWND PutField(HWND parent, int id, const wchar_t* text, int x, int y, int width, DWORD flags)
{
    HWND field = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text,
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT | flags,
        x, y, width, 28, parent, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageW(field, WM_SETFONT, (WPARAM)gFontBody, TRUE);
    return field;
}

static HWND PutButton(HWND parent, int id, const wchar_t* text, int x, int y, int width, int height)
{
    return CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        x, y, width, height, parent, (HMENU)(INT_PTR)id, NULL, NULL);
}

static bool IsActionButton(int id)
{
    return id == IDC_CALC || id == IDC_CLEAR || id == IDC_OPENLOG || id == IDC_TAG;
}

static void PaintButton(const DRAWITEMSTRUCT* item)
{
    bool primary = (item->CtlID == IDC_CALC);
    bool hovered = (gHotButton == (int)item->CtlID);
    bool pushed = (gDownButton == (int)item->CtlID);

    wchar_t caption[96];
    GetWindowTextW(item->hwndItem, caption, 96);

    COLORREF fill;
    COLORREF border;
    COLORREF ink;

    if (primary)
    {
        fill = pushed ? COLOR_ACCENT_DARK : (hovered ? COLOR_ACCENT_HOT : COLOR_ACCENT);
        border = fill;
        ink = RGB(255, 255, 255);
    }
    else
    {
        fill = pushed ? RGB(229, 233, 239) : (hovered ? RGB(238, 242, 247) : COLOR_CARD);
        border = hovered ? RGB(170, 180, 194) : RGB(190, 197, 207);
        ink = COLOR_TEXT;
    }

    HBRUSH fillBrush = CreateSolidBrush(fill);
    HPEN borderPen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldBrush = SelectObject(item->hDC, fillBrush);
    HGDIOBJ oldPen = SelectObject(item->hDC, borderPen);

    RECT box = item->rcItem;
    RoundRect(item->hDC, box.left, box.top, box.right, box.bottom, 8, 8);

    SelectObject(item->hDC, oldPen);
    SelectObject(item->hDC, oldBrush);
    DeleteObject(borderPen);
    DeleteObject(fillBrush);

    RECT text = box;
    if (pushed)
        OffsetRect(&text, 0, 1);

    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, ink);
    SelectObject(item->hDC, gFontBody);
    DrawTextW(item->hDC, caption, -1, &text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    if (item->itemState & ODS_FOCUS)
        DrawFocusRect(item->hDC, &box);
}

static void PaintSheet(HDC dc, int width, int height)
{
    HBRUSH paper = CreateSolidBrush(COLOR_CARD);
    HPEN rule = CreatePen(PS_SOLID, 1, RGB(236, 238, 242));
    HGDIOBJ prevBrush = SelectObject(dc, paper);
    HGDIOBJ prevPen = SelectObject(dc, rule);
    int savedClip = SaveDC(dc);
    if (height > 470)
        IntersectClipRect(dc, 0, 0, width + 1, 470);
    else
        IntersectClipRect(dc, 0, 0, width + 1, 360);
    Rectangle(dc, 0, 0, width + 1, height + 1);

    for (int y = 360; y < height - 50; y += 26)
    {
        MoveToEx(dc, 18, y, NULL);
        LineTo(dc, width - 18, y);
    }

    RestoreDC(dc, savedClip);
    SelectObject(dc, prevPen);
    SelectObject(dc, prevBrush);
    DeleteObject(rule);
    DeleteObject(paper);
}

static bool ReadHistoryFile()
{
    gHistoryLines.clear();

    FILE* file = NULL;
    _wfopen_s(&file, FolderFile(kHistoryFile).c_str(), L"rb");
    if (file == NULL)
        return true;

    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);

    std::wstring text;
    if (size > 0 && size < 262144)
    {
        std::string raw((size_t)size, '\0');
        size_t got = fread(&raw[0], 1, (size_t)size, file);
        raw.resize(got);

        int chars = MultiByteToWideChar(CP_UTF8, 0, raw.data(), (int)raw.size(), NULL, 0);
        if (chars > 0)
        {
            text.resize(chars);
            MultiByteToWideChar(CP_UTF8, 0, raw.data(), (int)raw.size(), &text[0], chars);
        }
    }
    fclose(file);

    std::wstring line;
    for (size_t i = 0; i < text.size(); i++)
    {
        if (text[i] == L'\n')
        {
            if (!line.empty() && line.back() == L'\r')
                line.pop_back();
            gHistoryLines.push_back(line);
            line.clear();
        }
        else
        {
            line.push_back(text[i]);
        }
    }
    if (!line.empty())
        gHistoryLines.push_back(line);

    while (!gHistoryLines.empty() && gHistoryLines.front().empty())
        gHistoryLines.erase(gHistoryLines.begin());

    if ((int)gHistoryLines.size() > HISTORY_MAX)
        gHistoryLines.erase(gHistoryLines.begin(), gHistoryLines.end() - HISTORY_MAX);

    return true;
}

static void RefreshHistory()
{
    std::wstring text;
    for (size_t i = 0; i < gHistoryLines.size(); i++)
    {
        if (i > 0)
            text += L"\r\n";
        text += gHistoryLines[i];
    }

    SetWindowTextW(gHistory, text.c_str());
    SendMessageW(gHistory, EM_LINESCROLL, 0, 1000);
    SendMessageW(gHistory, EM_SETSEL, (WPARAM)text.size()-1, (LPARAM)-1);
    SendMessageW(gHistory, EM_SCROLLCARET, 0, 0);
}

static void KeepHistoryLine(const std::wstring& row)
{
    AppendFile(kHistoryFile, row);
    ReadHistoryFile();
    RefreshHistory();
}

static void WipeHistory()
{
    FILE* file = NULL;
    _wfopen_s(&file, FolderFile(kHistoryFile).c_str(), L"wb");
    if (file != NULL)
        fclose(file);
    gHistoryLines.clear();
    RefreshHistory();
}

static void ShowResult(const std::wstring& text, int mode)
{
    gResultMode = mode;
    SetWindowTextW(gResult, text.c_str());
    InvalidateRect(gResult, NULL, TRUE);
}

static int TariffForPoint(const std::wstring& point)
{
    for (int i = 0; i < METER_COUNT; i++)
    {
        if (point == kMeters[i].code)
            return kMeters[i].tariffIndex;
    }
    return -1;
}

static std::wstring BillFor(int tariff, double day, double night)
{
    const TariffInfo& info = kTariffs[tariff];
    double bill = info.serviceFee + (day * info.dayRate + night * info.nightRate) * (1.0 + kMarkup);
    if (bill < kMinBill)
        bill = kMinBill;
    return Num(floor(bill));
}

static void Reject(const std::wstring& reason, HWND field)
{
    ShowResult(L"Ввод не принят: " + reason, 2);
    if (field != NULL)
    {
        SetFocus(field);
        SendMessageW(field, EM_SETSEL, 0, -1);
    }
    WriteJournal(L"Отказ", reason);
}

static void RunCalculation(HWND window)
{
    std::wstring employee = Clip(ReadControl(window, ID_EMPLOYEE), 40);
    std::wstring point = Clip(ReadControl(window, ID_POINT), 12);
    std::wstring dayText = ReadControl(window, ID_DAY);
    std::wstring nightText = ReadControl(window, ID_NIGHT);
    double day = 0.0;
    double night = 0.0;

    if (employee.empty())
    {
        employee = UserName();
        SetWindowTextW(gEmployee, employee.c_str());
    }

    if (point.empty())
    {
        Reject(L"укажите точку учёта", gPoint);
        return;
    }

    if (Clip(dayText, 9).empty() || !ParseAmount(dayText, day))
    {
        Reject(L"проверьте расход днём", gDay);
        return;
    }

    if (Clip(nightText, 9).empty() || !ParseAmount(nightText, night))
    {
        Reject(L"проверьте расход ночью", gNight);
        return;
    }

    int tariff = CurrentTariff();
    int byPoint = TariffForPoint(point);

    if (byPoint < 0)
    {
        Reject(L"точка " + point + L" не найдена", gPoint);
        return;
    }

    if (byPoint != tariff)
    {
        ShowResult(L"Ввод не принят: точка " + point + L" работает по тарифу «" + kTariffs[byPoint].title + L"»", 2);
        SetFocus(gPoint);
        WriteJournal(L"Отказ", point + L" — выбран другой тариф");
        return;
    }

    std::wstring amount = BillFor(tariff, day, night);
    std::wstring bill = L"Счёт за электроэнергию: " + amount;
    ShowResult(bill, 1);
    SendMessageW(window, WM_NEXTDLGCTL, (WPARAM)gCalc, TRUE);

    std::wstring row = ShortDayText() + L"  " + NowText() + L"   " + employee + L"   " + point
        + L"   " + Num(day) + L" / " + Num(night) + L"   " + bill;
    KeepHistoryLine(row);

    AppendFile(kSheetFile, TodayText() + L" | " + NowText() + L" | " + employee + L" | " + point
        + L" | " + kTariffs[tariff].title + L" | " + Num(day) + L" | " + Num(night) + L" | " + bill);
    WriteJournal(L"Расчёт", point + L", " + Num(day) + L", " + Num(night) + L" — " + bill);
}

static void ClearForm()
{
    WipeHistory();
    ShowResult(L"История пуста", 0);
    WriteJournal(L"Очистка", L"история на форме очищена");
}

static LRESULT CALLBACK MainProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
    {
        gFontBody = LoadFont(17, FW_NORMAL, L"Segoe UI", DEFAULT_PITCH | FF_SWISS);
        gFontLabel = LoadFont(16, FW_NORMAL, L"Segoe UI", DEFAULT_PITCH | FF_SWISS);
        gFontSmall = LoadFont(14, FW_NORMAL, L"Segoe UI", DEFAULT_PITCH | FF_SWISS);
        gFontHead = LoadFont(30, FW_SEMIBOLD, L"Segoe UI", DEFAULT_PITCH | FF_SWISS);
        gFontSub = LoadFont(16, FW_NORMAL, L"Segoe UI", DEFAULT_PITCH | FF_SWISS);
        gFontDial = LoadFont(22, FW_SEMIBOLD, L"Segoe UI", DEFAULT_PITCH | FF_SWISS);
        gFontFixed = LoadFont(15, FW_NORMAL, L"Consolas", FIXED_PITCH | FF_MODERN);

        gBrushBg = CreateSolidBrush(COLOR_BG);
        gBrushCard = CreateSolidBrush(COLOR_CARD);
        gBrushOk = CreateSolidBrush(COLOR_OK_BG);
        gBrushFail = CreateSolidBrush(COLOR_FAIL_BG);

        PutText(window, L"Энергосбыт «Фаза»", 22, 14, 420, 38, gFontHead, SS_LEFT);
        PutText(window, L"Расчёт счёта за электроэнергию", 24, 52, 420, 20, gFontSub, SS_LEFT);
        PutText(window, kVersion, 380, 16, 120, 20, gFontSmall, SS_RIGHT);

        PutText(window, L"Сотрудник", 24, 94, 140, 20, gFontLabel, SS_LEFT);
        gEmployee = PutField(window, ID_EMPLOYEE, UserName().c_str(), 168, 90, 240, 0);

        PutText(window, L"Точка учёта", 24, 132, 140, 20, gFontLabel, SS_LEFT);
        gPoint = PutField(window, ID_POINT, L"ТУ-14", 168, 128, 240, ES_UPPERCASE);

        PutText(window, L"Расход днём, кВт·ч", 24, 170, 150, 20, gFontLabel, SS_LEFT);
        gDay = PutField(window, ID_DAY, L"100", 168, 166, 112, ES_NUMBER);

        PutText(window, L"Расход ночью, кВт·ч", 24, 208, 150, 20, gFontLabel, SS_LEFT);
        gNight = PutField(window, ID_NIGHT, L"40", 168, 204, 112, ES_NUMBER);

        PutText(window, L"Тариф", 24, 246, 140, 20, gFontLabel, SS_LEFT);
        gTariff = CreateWindowExW(0, L"COMBOBOX", NULL, WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
            188, 242, 220, 220, window, (HMENU)ID_TARIFF, NULL, NULL);
        for (int i = 0; i < TARIFF_COUNT; i++)
            SendMessageW(gTariff, CB_ADDSTRING, 0, (LPARAM)kTariffs[i].title);
        SendMessageW(gTariff, CB_SETCURSEL, 2, 0);
        SendMessageW(gTariff, WM_SETFONT, (WPARAM)gFontBody, TRUE);

        gCalc = PutButton(window, IDC_CALC, L"Рассчитать", 188, 286, 124, 36);
        gClear = PutButton(window, IDC_CLEAR, L"Очистить", 304, 286, 104, 36);

        gResult = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE | SS_NOPREFIX,
            24, 334, 384, 40, window, (HMENU)IDC_RESULT, NULL, NULL);
        SendMessageW(gResult, WM_SETFONT, (WPARAM)gFontDial, TRUE);
        SetWindowTextW(gResult, L"Заполните поля и нажмите «Рассчитать»");

        PutText(window, L"История расчётов", 24, 388, 200, 20, gFontLabel, SS_LEFT);
        gOpenLog = PutButton(window, IDC_OPENLOG, L"Журнал", 330, 384, 78, 24);
        gTag = PutButton(window, IDC_TAG, L"Метка", 250, 384, 74, 24);

        gHistory = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_TABSTOP,
            24, 412, 384, 120, window, (HMENU)IDC_HISTORY, NULL, NULL);
        SendMessageW(gHistory, WM_SETFONT, (WPARAM)gFontFixed, TRUE);

        PutText(window, L"Домабаев А. · группа 9/3-РПО-24/4 · пара 23", 24, 540, 300, 18, gFontSmall, SS_LEFT);

        ReadHistoryFile();
        RefreshHistory();
        return 0;
    }

    case WM_SIZE:
    {
        int width = LOWORD(lParam);
        int height = HIWORD(lParam);
        int fieldWidth = width - 48 - 168;
        int historyHeight = height - 412 - 62;

        if (fieldWidth < 120)
            fieldWidth = 120;
        if (historyHeight < 60)
            historyHeight = 60;

        SetWindowPos(gEmployee, NULL, 0, 0, fieldWidth, 28, SWP_NOMOVE | SWP_NOZORDER);
        SetWindowPos(gPoint, NULL, 0, 0, fieldWidth, 28, SWP_NOMOVE | SWP_NOZORDER);
        SetWindowPos(gTariff, NULL, width - 48 - 220, 242, 220, 220, SWP_NOZORDER);

        SetWindowPos(gClear, NULL, width - 48 - 104, 286, 104, 36, SWP_NOZORDER);
        SetWindowPos(gCalc, NULL, width - 48 - 240, 286, 124, 36, SWP_NOZORDER);

        SetWindowPos(gResult, NULL, 0, 0, width - 48, 40, SWP_NOMOVE | SWP_NOZORDER);

        SetWindowPos(gOpenLog, NULL, width - 48 - 78, 384, 78, 24, SWP_NOZORDER);
        SetWindowPos(gTag, NULL, width - 48 - 158, 384, 74, 24, SWP_NOZORDER);
        SetWindowPos(gHistory, NULL, 0, 0, width - 48, historyHeight, SWP_NOMOVE | SWP_NOZORDER);
        return 0;
    }

    case WM_GETMINMAXINFO:
    {
        MINMAXINFO* limits = (MINMAXINFO*)lParam;
        limits->ptMinTrackSize.x = 560;
        limits->ptMinTrackSize.y = 660;
        return 0;
    }

    case WM_PAINT:
    {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        RECT client;
        GetClientRect(window, &client);

        RECT right = client;
        right.right = 36;
        FillRect(dc, &right, gBrushBg);

        RECT shell = client;
        shell.right -= 36;
        HBRUSH edge = CreateSolidBrush(COLOR_LINE);
        HPEN edgePen = CreatePen(PS_SOLID, 1, COLOR_LINE);
        HGDIOBJ oldBrush = SelectObject(dc, edge);
        HGDIOBJ oldPen = SelectObject(dc, edgePen);
        RoundRect(dc, shell.left, shell.top, shell.right - 1, shell.bottom - 1, 14, 14);
        SelectObject(dc, oldPen);
        SelectObject(dc, oldBrush);
        DeleteObject(edgePen);
        DeleteObject(edge);

        PaintSheet(dc, shell.right - 1, shell.bottom - 1);

        HPEN accent = CreatePen(PS_SOLID, 3, COLOR_ACCENT);
        oldPen = SelectObject(dc, accent);
        MoveToEx(dc, 24, 60, NULL);
        LineTo(dc, 94, 60);
        SelectObject(dc, oldPen);
        DeleteObject(accent);

        EndPaint(window, &paint);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_CTLCOLORSTATIC:
    {
        HDC dc = (HDC)wParam;
        HWND control = (HWND)lParam;

        if (control == gResult)
        {
            if (gResultMode == 2)
            {
                SetBkColor(dc, COLOR_FAIL_BG);
                SetTextColor(dc, COLOR_FAIL_TEXT);
                return (LRESULT)gBrushFail;
            }
            if (gResultMode == 1)
            {
                SetBkColor(dc, COLOR_OK_BG);
                SetTextColor(dc, COLOR_OK_TEXT);
                return (LRESULT)gBrushOk;
            }
            SetBkColor(dc, COLOR_NEUTRAL_BG);
            SetTextColor(dc, COLOR_MUTED);
            return (LRESULT)gBrushCard;
        }

        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, COLOR_TEXT);
        return (LRESULT)gBrushCard;
    }

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    {
        HDC dc = (HDC)wParam;
        SetBkColor(dc, RGB(255, 255, 255));
        SetTextColor(dc, COLOR_TEXT);
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    }

    case WM_DRAWITEM:
    {
        DRAWITEMSTRUCT* item = (DRAWITEMSTRUCT*)lParam;
        if (item->CtlType == ODT_BUTTON)
        {
            PaintButton(item);
            return TRUE;
        }
        break;
    }

    case WM_MOUSEMOVE:
    {
        POINT spot = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        HWND under = ChildWindowFromPointEx(window, spot, CWP_SKIPINVISIBLE | CWP_SKIPDISABLED);
        int id = under ? GetDlgCtrlID(under) : 0;
        if (!IsActionButton(id))
            id = 0;

        if (id != gHotButton)
        {
            int previous = gHotButton;
            gHotButton = id;
            HWND old = GetDlgItem(window, previous);
            HWND fresh = GetDlgItem(window, gHotButton);
            if (old != NULL)
                InvalidateRect(old, NULL, TRUE);
            if (fresh != NULL)
                InvalidateRect(fresh, NULL, TRUE);

            TRACKMOUSEEVENT track = { sizeof(track), TME_LEAVE, window, 0 };
            TrackMouseEvent(&track);
        }
        break;
    }

    case WM_MOUSELEAVE:
        gHotButton = 0;
        InvalidateRect(gCalc, NULL, TRUE);
        InvalidateRect(gClear, NULL, TRUE);
        InvalidateRect(gOpenLog, NULL, TRUE);
        InvalidateRect(gTag, NULL, TRUE);
        break;

    case WM_COMMAND:
    {
        int id = LOWORD(wParam);
        int event = HIWORD(wParam);

        if (id == IDC_CALC && event == BN_CLICKED)
        {
            RunCalculation(window);
            return 0;
        }
        if (id == IDC_CLEAR && event == BN_CLICKED)
        {
            ClearForm();
            return 0;
        }
        if (id == IDC_OPENLOG && event == BN_CLICKED)
        {
            ShellExecuteW(NULL, L"open", FolderFile(kJournalFile).c_str(), NULL, NULL, SW_SHOWNORMAL);
            return 0;
        }
        if (id == IDC_TAG && event == BN_CLICKED)
        {
            std::wstring note = L"Версия программы " + std::wstring(kVersion) + L" сохранена в ветке dev";
            ShowResult(note, 0);
            WriteJournal(L"Метка", note);
            return 0;
        }
        if (id == ID_DAY || id == ID_NIGHT)
        {
            if (event == EN_SETFOCUS)
                SendMessageW((HWND)lParam, EM_SETSEL, 0, -1);
            return 0;
        }
        break;
    }

    case WM_CLOSE:
        WriteJournal(L"Закрытие", L"программа закрыта");
        DestroyWindow(window);
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(window, message, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int showMode)
{
    SetProcessDPIAware();

    wchar_t module[MAX_PATH];
    DWORD length = GetModuleFileNameW(NULL, module, MAX_PATH);
    wchar_t* cut = (length > 0) ? wcsrchr(module, L'\\') : NULL;
    if (cut != NULL)
        *cut = 0;
    gFolder = module;

    INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&controls);

    WNDCLASSEXW windowClass = { sizeof(windowClass) };
    windowClass.lpfnWndProc = MainProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursor(NULL, IDC_ARROW);
    windowClass.hbrBackground = NULL;
    windowClass.lpszClassName = L"FazaSbytDesk";
    windowClass.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    if (!RegisterClassExW(&windowClass))
        return 1;

    WriteJournal(L"Запуск", L"форма открыта, версия " + std::wstring(kVersion));

    HWND window = CreateWindowExW(0, windowClass.lpszClassName, L"Энергосбыт «Фаза» — расчёт счёта",
        WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 600, 760, NULL, NULL, instance, NULL);
    if (window == NULL)
        return 1;

    ShowWindow(window, showMode);
    UpdateWindow(window);

    MSG message;
    while (GetMessageW(&message, NULL, 0, 0) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 0;
}
