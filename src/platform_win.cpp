#include "platform.h"
#include <FL/Fl.H>
#include <FL/Fl_Window.H>
#include <FL/x.H>
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>

namespace {
bool enableShutdownPrivilege() {
    HANDLE token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) return false;
    TOKEN_PRIVILEGES tp;
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    bool ok = LookupPrivilegeValue(NULL, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid) &&
              AdjustTokenPrivileges(token, FALSE, &tp, 0, NULL, NULL) &&
              GetLastError() == ERROR_SUCCESS;  // ERROR_NOT_ALL_ASSIGNED: yetki yok
    CloseHandle(token);
    return ok;
}

const wchar_t* const kTrayClass = L"KapanmaZamanlayiciSimge";
enum { WM_TRAY = WM_APP + 1, WM_REVEAL, CMD_SHOW = 1, CMD_QUIT };
HWND trayWnd = NULL;
NOTIFYICONDATAW tray;
UINT taskbarCreated = 0;
void (*trayShow)() = NULL;
void (*trayQuit)() = NULL;

void setTip(const char* s) {
    if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, tray.szTip, 64)) tray.szTip[63] = 0;
}

LRESULT CALLBACK trayProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_REVEAL || (msg == WM_TRAY && LOWORD(lp) == WM_LBUTTONUP)) {
        trayShow();
        return 0;
    }
    if (msg == WM_TRAY && LOWORD(lp) == WM_RBUTTONUP) {
        HMENU m = CreatePopupMenu();
        AppendMenuW(m, MF_STRING, CMD_SHOW, L"G\x00F6ster");
        AppendMenuW(m, MF_STRING, CMD_QUIT, L"\x00C7\x0131k");
        POINT p;
        GetCursorPos(&p);
        SetForegroundWindow(h);  // menü dışarı tıklanınca kapansın
        const int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, p.x, p.y, 0, h, NULL);
        PostMessage(h, WM_NULL, 0, 0);
        DestroyMenu(m);
        if (cmd == CMD_SHOW) trayShow();
        if (cmd == CMD_QUIT) trayQuit();
        return 0;
    }
    if (taskbarCreated && msg == taskbarCreated) Shell_NotifyIconW(NIM_ADD, &tray);  // Gezgin yeniden başladı
    return DefWindowProcW(h, msg, wp, lp);
}
}

namespace platform {
void init() {
    const bool vistaOrLater = LOBYTE(LOWORD(GetVersion())) >= 6;
    Fl::set_font(FL_HELVETICA, vistaOrLater ? " Segoe UI" : " Tahoma");
    Fl::set_font(FL_HELVETICA_BOLD, vistaOrLater ? "BSegoe UI" : "BTahoma");
}

float uiScale() {
    HDC dc = GetDC(NULL);
    const int dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(NULL, dc);
    return dpi > 96 ? dpi / 96.0f : 1.0f;
}

bool acquireSingleInstance() {
    // Tanıtıcı bilerek kapatılmaz; süreç bitince Windows bırakır.
    CreateMutexW(NULL, FALSE, L"Local\\KapanmaZamanlayici");
    return GetLastError() != ERROR_ALREADY_EXISTS;
}

int64_t monotonicMs() {
    // GetTickCount64 XP'de yok. 32 bitlik sayaç 49,7 günde başa döndüğü için farklar toplanır.
    static DWORD last = GetTickCount();
    static int64_t total = 0;
    const DWORD t = GetTickCount();
    total += (DWORD)(t - last);
    last = t;
    return total;
}

Ability canShutdown() { return enableShutdownPrivilege() ? Yes : No; }
bool supportsForce() { return true; }

bool shutdownNow(bool force, std::string& error) {
    if (enableShutdownPrivilege() &&
        ExitWindowsEx(EWX_POWEROFF | (force ? EWX_FORCE : EWX_FORCEIFHUNG),
                      SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_MINOR_OTHER | SHTDN_REASON_FLAG_PLANNED))
        return true;
    char buf[64];
    snprintf(buf, sizeof buf, "Windows hata kodu: %lu", GetLastError());
    error = buf;
    return false;
}

bool keepAwake(bool system, bool display) {
    return SetThreadExecutionState(ES_CONTINUOUS | (system || display ? ES_SYSTEM_REQUIRED : 0) |
                                   (display ? ES_DISPLAY_REQUIRED : 0)) != 0;
}

bool prefersDark() {
    // Windows 10 öncesinde bu değer yoktur; açık tema kullanılır.
    HKEY key;
    DWORD light = 1, size = sizeof light, type = 0;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    const LONG r = RegQueryValueExW(key, L"AppsUseLightTheme", NULL, &type, (BYTE*)&light, &size);
    RegCloseKey(key);
    return r == ERROR_SUCCESS && type == REG_DWORD && light == 0;
}

void styleWindow(Fl_Window* w, bool dark) {
    // dwmapi XP'de yok, bu yüzden çalışırken yüklenir. 20 = DWMWA_USE_IMMERSIVE_DARK_MODE
    if (!dark || !w->shown() || LOBYTE(LOWORD(GetVersion())) < 6) return;
    typedef HRESULT (WINAPI *SetAttr)(HWND, DWORD, LPCVOID, DWORD);
    static HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    static SetAttr set = dwm ? (SetAttr)(void*)GetProcAddress(dwm, "DwmSetWindowAttribute") : NULL;
    BOOL on = TRUE;
    if (set) set(fl_xid(w), 20, &on, sizeof on);
}

bool showOtherInstance() {
    HWND other = FindWindowW(kTrayClass, NULL);
    if (!other) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(other, &pid);
    AllowSetForegroundWindow(pid);
    return PostMessage(other, WM_REVEAL, 0, 0) != 0;
}

bool hasTray() { return trayWnd != NULL; }

void trayInit(const char* title, void (*onShow)(), void (*onQuit)()) {
    trayShow = onShow;
    trayQuit = onQuit;
    WNDCLASSW wc;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = trayProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = kTrayClass;
    RegisterClassW(&wc);
    HWND h = CreateWindowW(kTrayClass, L"", 0, 0, 0, 0, 0, NULL, NULL, wc.hInstance, NULL);
    if (!h) return;
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    memset(&tray, 0, sizeof tray);
    tray.cbSize = NOTIFYICONDATAW_V2_SIZE;  // XP ile uyumlu boyut
    tray.hWnd = h;
    tray.uID = 1;
    tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    tray.uCallbackMessage = WM_TRAY;
    tray.hIcon = (HICON)LoadImage(wc.hInstance, MAKEINTRESOURCE(1), IMAGE_ICON,
                                  GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    setTip(title);
    if (Shell_NotifyIconW(NIM_ADD, &tray)) trayWnd = h;
}

void trayText(const char* text) {
    if (!trayWnd) return;
    wchar_t old[64];
    memcpy(old, tray.szTip, sizeof old);
    setTip(text);
    if (memcmp(old, tray.szTip, sizeof old)) Shell_NotifyIconW(NIM_MODIFY, &tray);
}

void trayRemove() {
    if (trayWnd) Shell_NotifyIconW(NIM_DELETE, &tray);
    trayWnd = NULL;
}

void setIcon(Fl_Window*) {
    HINSTANCE h = GetModuleHandle(NULL);
    HICON big = (HICON)LoadImage(h, MAKEINTRESOURCE(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    HICON small_ = (HICON)LoadImage(h, MAKEINTRESOURCE(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    Fl_Window::default_icons(big, small_);
}

void setOnTop(Fl_Window* w, bool on) {
    if (!w->shown()) return;
    SetWindowPos(fl_xid(w), on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (on) FlashWindow(fl_xid(w), TRUE);
}
}
