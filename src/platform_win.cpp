#include "platform.h"
#include <FL/Fl.H>
#include <FL/Fl_Window.H>
#include <FL/x.H>
#include <windows.h>
#include <shellapi.h>
#include <wtsapi32.h>
#include <stdio.h>
#include <string.h>
#include <vector>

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

// Ekran kilitliyse (ya da ekran koruyucu/kullanıcı değiştirme ekranı açıksa) true.
bool screenLocked() {
    HDESK d = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
    if (!d) return true;
    wchar_t name[64] = L"";
    DWORD size;
    const bool normal = GetUserObjectInformationW(d, UOI_NAME, name, sizeof name, &size) && !lstrcmpiW(name, L"Default");
    CloseDesktop(d);
    return !normal;
}

bool otherUserLoggedOn() {
    DWORD own = 0, n = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &own);
    WTS_SESSION_INFOW* list = NULL;
    if (!WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &list, &n)) return false;
    bool found = false;
    for (DWORD i = 0; i < n && !found; i++) {
        if (list[i].SessionId == own) continue;
        wchar_t* user = NULL;
        DWORD bytes = 0;
        if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, list[i].SessionId, WTSUserName, &user, &bytes)) {
            found = user && user[0];
            WTSFreeMemory(user);
        }
    }
    WTSFreeMemory(list);
    return found;
}

struct EndQuery {
    std::vector<HWND> asked;
    bool refused;
    std::string who;
};

BOOL CALLBACK askWindow(HWND w, LPARAM param) {
    EndQuery& q = *(EndQuery*)param;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid == GetCurrentProcessId() || IsHungAppWindow(w)) return TRUE;  // donmuş uygulama yanıt veremez
    DWORD_PTR answer = TRUE;
    SetLastError(0);
    const LRESULT sent = SendMessageTimeoutW(w, WM_QUERYENDSESSION, 0, 0, SMTO_NORMAL, 5000, &answer);
    if (!sent && !IsWindow(w)) return TRUE;
    // Yanıt gelmemesi genellikle "Kaydedilsin mi?" sorusudur. Yetkimizin yetmediği
    // pencerelerden yalnızca görünür olanlar engel sayılır.
    const bool refused = sent ? !answer : GetLastError() != ERROR_ACCESS_DENIED || IsWindowVisible(w);
    if (sent) q.asked.push_back(w);
    if (!refused) return TRUE;
    q.refused = true;
    wchar_t title[128] = L"";
    char utf8[400] = "";
    GetWindowTextW(w, title, 128);
    WideCharToMultiByte(CP_UTF8, 0, title, -1, utf8, sizeof utf8, NULL, NULL);
    q.who = utf8;
    return FALSE;
}

// Açık uygulamalara oturumun kapanıp kapanamayacağını sorar.
bool appsAllowShutdown(std::string& who) {
    EndQuery q;
    q.refused = false;
    EnumWindows(askWindow, (LPARAM)&q);
    if (!q.refused) return true;
    DWORD_PTR ignored;  // vazgeçildiğini bildir
    for (size_t i = 0; i < q.asked.size(); i++)
        SendMessageTimeoutW(q.asked[i], WM_ENDSESSION, FALSE, 0, SMTO_ABORTIFHUNG, 500, &ignored);
    who = q.who;
    return false;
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
    if (!enableShutdownPrivilege()) {
        error = "Bu hesabın bilgisayarı kapatma izni yok.";
        return false;
    }
    if (!force && otherUserLoggedOn()) {
        error = "Bu bilgisayarda başka bir kullanıcının oturumu açık. İşleri kaybolmasın diye kapatılmadı.";
        return false;
    }
    // Uygulamalara biz sorarız: Windows, ayarına göre itirazı beklemeden kapatabilir.
    if (!force) {
        std::string who;
        if (!appsAllowShutdown(who)) {
            error = "Kaydedilmemiş iş olabilir, bu yüzden kapatılmadı: " + (who.empty() ? "adsız pencere" : who);
            return false;
        }
        // Ekran kilitliyken Windows zorlamasız isteğe "başarılı" der ama kapatmaz.
        // İtiraz eden olmadığı için burada zorlamak güvenlidir.
        force = screenLocked();
    }
    if (ExitWindowsEx(EWX_POWEROFF | (force ? EWX_FORCE : EWX_FORCEIFHUNG),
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
