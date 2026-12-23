#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
using namespace std;

struct Patient { int id, pr; };

static bool moreUrgent(const Patient& a, const Patient& b) {
    return a.pr > b.pr || (a.pr == b.pr && a.id < b.id);
}

struct UnsortedPQ {
    vector<Patient> v;
    void add(Patient p) { v.push_back(p); }
    Patient take() {
        size_t best = 0;
        for (size_t i = 1; i < v.size(); ++i)
            if (moreUrgent(v[i], v[best])) best = i;
        Patient r = v[best];
        v[best] = v.back();
        v.pop_back();
        return r;
    }
};

struct SortedPQ {
    vector<Patient> v;
    void add(Patient p) {
        auto pos = lower_bound(v.begin(), v.end(), p,
            [](const Patient& a, const Patient& b) { return moreUrgent(b, a); });
        v.insert(pos, p);
    }
    Patient take() { Patient r = v.back(); v.pop_back(); return r; }
};

struct HeapPQ {
    vector<Patient> v;
    void add(Patient p) {
        v.push_back(p);
        size_t i = v.size() - 1;
        while (i > 0 && moreUrgent(v[i], v[(i - 1) / 2])) {
            swap(v[i], v[(i - 1) / 2]);
            i = (i - 1) / 2;
        }
    }
    Patient take() {
        Patient r = v[0];
        v[0] = v.back();
        v.pop_back();
        size_t i = 0, n = v.size();
        while (true) {
            size_t l = 2 * i + 1, best = i;
            if (l < n && moreUrgent(v[l], v[best])) best = l;
            if (l + 1 < n && moreUrgent(v[l + 1], v[best])) best = l + 1;
            if (best == i) break;
            swap(v[i], v[best]);
            i = best;
        }
        return r;
    }
};

static UnsortedPQ A;
static SortedPQ B;
static HeapPQ C;
static int nextId = 1;
static Patient treated = { 0, 0 };
static string message = "Press A to add a patient";
static double ms[3] = { 0, 0, 0 };
const int TEST_N = 10000, MAX_SHOWN = 15;

static void addPatient() {
    if ((int)C.v.size() >= MAX_SHOWN) { message = "Waiting room full. Press T to treat."; return; }
    Patient p = { nextId++, rand() % 10 + 1 };
    A.add(p); B.add(p); C.add(p);
    message = "Added P" + to_string(p.id) + " (urgency " + to_string(p.pr) + ")";
}

static void treatPatient() {
    if (C.v.empty()) { message = "No patients waiting"; return; }
    Patient a = A.take(), b = B.take(), c = C.take();
    treated = c;
    bool same = a.id == b.id && b.id == c.id;
    message = "Treating P" + to_string(c.id) + " (urgency " + to_string(c.pr) + ")" +
              (same ? " - all 3 methods agree" : " - MISMATCH");
}

template <class PQ>
static double speed(const vector<Patient>& data) {
    PQ q;
    long long sum = 0;
    auto t0 = chrono::steady_clock::now();
    for (const Patient& p : data) q.add(p);
    for (size_t i = 0; i < data.size(); ++i) sum += q.take().id;
    auto t1 = chrono::steady_clock::now();
    volatile long long sink = sum; (void)sink;
    return chrono::duration<double, milli>(t1 - t0).count();
}

static void speedTest() {
    vector<Patient> data;
    for (int i = 0; i < TEST_N; ++i) data.push_back({ i, rand() });
    ms[0] = speed<UnsortedPQ>(data);
    ms[1] = speed<SortedPQ>(data);
    ms[2] = speed<HeapPQ>(data);
    message = "Speed test done with " + to_string(TEST_N) + " patients";
}

static void text(HDC dc, int x, int y, const string& s) {
    TextOutA(dc, x, y, s.c_str(), (int)s.size());
}

static void box(HDC dc, int l, int t, int r, int b, COLORREF color) {
    SetDCBrushColor(dc, color);
    Rectangle(dc, l, t, r, b);
}

static COLORREF urgencyColor(int pr) {
    return pr >= 8 ? RGB(240, 110, 110) : pr >= 4 ? RGB(250, 200, 90) : RGB(120, 200, 140);
}

static void circle(HDC dc, int x, int y, int rad, COLORREF color) {
    SetDCBrushColor(dc, color);
    Ellipse(dc, x - rad, y - rad, x + rad, y + rad);
}

static void card(HDC dc, int l, int t, int r, int b, COLORREF color) {
    SetDCBrushColor(dc, color);
    RoundRect(dc, l, t, r, b, 16, 16);
}

static void patient(HDC dc, int x, int y, const Patient& p) {
    circle(dc, x + 26, y + 9, 9, RGB(240, 200, 165));
    card(dc, x + 4, y + 17, x + 48, y + 51, urgencyColor(p.pr));
    text(dc, x + 13, y + 18, "P" + to_string(p.id));
    text(dc, x + 13, y + 33, "U:" + to_string(p.pr));
}

static void room(HDC dc) {
    card(dc, 955, 85, 1170, 500, RGB(225, 242, 240));
    text(dc, 1005, 95, "TREATMENT ROOM");

    box(dc, 985, 130, 1140, 215, RGB(30, 40, 50));
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(80, 240, 120));
    HGDIOBJ old = SelectObject(dc, pen);
    POINT beat[] = { {990,175},{1020,175},{1030,150},{1042,200},{1052,175},
                     {1085,175},{1095,155},{1105,195},{1113,175},{1135,175} };
    if (treated.id) Polyline(dc, beat, 10);
    else { MoveToEx(dc, 990, 175, nullptr); LineTo(dc, 1135, 175); }
    SelectObject(dc, old);
    DeleteObject(pen);

    circle(dc, 1110, 280, 18, RGB(240, 200, 165));
    card(dc, 1086, 298, 1134, 385, RGB(255, 255, 255));
    box(dc, 1106, 315, 1114, 339, RGB(220, 50, 60));
    box(dc, 1098, 323, 1122, 331, RGB(220, 50, 60));
    box(dc, 1092, 385, 1106, 440, RGB(60, 80, 120));
    box(dc, 1114, 385, 1128, 440, RGB(60, 80, 120));

    box(dc, 975, 390, 1080, 405, RGB(200, 210, 220));
    box(dc, 980, 405, 988, 440, RGB(110, 120, 130));
    box(dc, 1067, 405, 1075, 440, RGB(110, 120, 130));
    box(dc, 975, 355, 985, 390, RGB(110, 120, 130));
    if (treated.id) {
        circle(dc, 1000, 375, 13, RGB(240, 200, 165));
        card(dc, 1012, 364, 1078, 392, urgencyColor(treated.pr));
        text(dc, 995, 455, "Patient P" + to_string(treated.id));
        text(dc, 995, 473, "Urgency " + to_string(treated.pr));
    } else text(dc, 1010, 460, "Bed is free");
}

static void draw(HDC dc) {
    box(dc, 0, 0, 1200, 700, RGB(240, 245, 250));
    box(dc, -1, -1, 1200, 32, RGB(25, 95, 160));
    box(dc, 918, 5, 938, 25, RGB(255, 255, 255));
    box(dc, 925, 8, 931, 22, RGB(220, 40, 50));
    box(dc, 921, 12, 935, 18, RGB(220, 40, 50));
    SetTextColor(dc, RGB(255, 255, 255));
    text(dc, 20, 7, "HOSPITAL EMERGENCY PATIENT MANAGEMENT");
    SetTextColor(dc, RGB(30, 40, 55));
    card(dc, 8, 88, 945, 170, RGB(255, 255, 255));
    card(dc, 8, 170, 945, 250, RGB(255, 255, 255));
    card(dc, 8, 250, 945, 512, RGB(255, 255, 255));
    card(dc, 8, 518, 1170, 650, RGB(255, 255, 255));
    room(dc);
    text(dc, 20, 38, "A = Add   T = Treat   R = Add 5   C = Clear   B = Speed test");
    text(dc, 20, 62, message);

    text(dc, 20, 92, "A) Unsorted list (arrival order)");
    for (size_t i = 0; i < A.v.size(); ++i) patient(dc, 20 + (int)i * 60, 115, A.v[i]);
    text(dc, 20, 172, "B) Sorted list (most urgent on the right)");
    for (size_t i = 0; i < B.v.size(); ++i) patient(dc, 20 + (int)i * 60, 195, B.v[i]);

    text(dc, 20, 252, "C) Binary heap (most urgent on top)");
    int px[MAX_SHOWN], py[MAX_SHOWN];
    for (int i = 0; i < (int)C.v.size(); ++i) {
        int level = 0;
        while ((1 << (level + 1)) <= i + 1) ++level;
        int slots = 1 << level, pos = i + 1 - slots;
        px[i] = 20 + (2 * pos + 1) * 900 / (2 * slots);
        py[i] = 272 + level * 60;
        if (i > 0) {
            int par = (i - 1) / 2;
            MoveToEx(dc, px[par], py[par] + 51, nullptr);
            LineTo(dc, px[i], py[i]);
        }
        patient(dc, px[i] - 26, py[i], C.v[i]);
    }

    text(dc, 20, 525, "Speed test: time in milliseconds (shorter is better)");
    const char* names[3] = { "Unsorted list", "Sorted list", "Binary heap" };
    double top = max({ ms[0], ms[1], ms[2], 0.001 });
    for (int i = 0; i < 3; ++i) {
        int y = 552 + i * 30;
        text(dc, 20, y, names[i]);
        if (ms[i] > 0) {
            int w = max(3, (int)(ms[i] / top * 650));
            box(dc, 150, y, 150 + w, y + 20, RGB(90, 150, 230));
            text(dc, 160 + w, y, to_string(ms[i]).substr(0, to_string(ms[i]).find('.') + 3));
        }
    }
}

static LRESULT CALLBACK wndProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_KEYDOWN) {
        if (wp == 'A') addPatient();
        if (wp == 'T') treatPatient();
        if (wp == 'R') for (int i = 0; i < 5; ++i) addPatient();
        if (wp == 'C') { A.v.clear(); B.v.clear(); C.v.clear(); nextId = 1; treated = { 0, 0 }; message = "Cleared"; }
        if (wp == 'B') speedTest();
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    }
    if (m == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC screen = BeginPaint(w, &ps);
        HDC dc = CreateCompatibleDC(screen);
        HBITMAP bmp = CreateCompatibleBitmap(screen, 1200, 700);
        HGDIOBJ old = SelectObject(dc, bmp);
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SetBkMode(dc, TRANSPARENT);
        HFONT font = CreateFontA(17, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
            0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        HGDIOBJ oldFont = SelectObject(dc, font);
        draw(dc);
        BitBlt(screen, 0, 0, 1200, 700, dc, 0, 0, SRCCOPY);
        SelectObject(dc, oldFont);
        DeleteObject(font);
        SelectObject(dc, old);
        DeleteObject(bmp);
        DeleteDC(dc);
        EndPaint(w, &ps);
        return 0;
    }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(w, m, wp, lp);
}

int main() {
    srand((unsigned)time(nullptr));
    WNDCLASSA wc = {};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "HospitalPQ";
    wc.hCursor = LoadCursorA(nullptr, (LPCSTR)IDC_ARROW);
    RegisterClassA(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r = { 0, 0, 1180, 660 };
    AdjustWindowRect(&r, style, FALSE);
    CreateWindowExA(0, "HospitalPQ", "Hospital Emergency Queue", style | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
        nullptr, nullptr, wc.hInstance, nullptr);

    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return 0;
}
