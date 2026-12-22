#include "platform.h"
#include <FL/Fl.H>
#include <FL/Fl_Window.H>
#include <FL/Fl_RGB_Image.H>
#include <FL/x.H>
#include <dbus/dbus.h>
#include <X11/Xatom.h>
#include <fcntl.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <time.h>
#include <unistd.h>

namespace {
const char* const kLogin[3] = {"org.freedesktop.login1", "/org/freedesktop/login1", "org.freedesktop.login1.Manager"};
const char* const kConsoleKit[3] = {"org.freedesktop.ConsoleKit", "/org/freedesktop/ConsoleKit/Manager", "org.freedesktop.ConsoleKit.Manager"};

DBusConnection* systemBus() {
    static DBusConnection* bus = NULL;
    if (bus && !dbus_connection_get_is_connected(bus)) {
        dbus_connection_unref(bus);
        bus = NULL;
    }
    if (!bus) {
        bus = dbus_bus_get(DBUS_BUS_SYSTEM, NULL);
        if (bus) dbus_connection_set_exit_on_disconnect(bus, FALSE);
    }
    return bus;
}

DBusMessage* newCall(const char* const svc[3], const char* method) {
    return dbus_message_new_method_call(svc[0], svc[1], svc[2], method);
}

// msg'yi tüketir. Hata olursa NULL döner ve error doldurulur.
DBusMessage* sendOn(DBusConnection* bus, DBusMessage* msg, int timeoutMs, std::string& error) {
    if (!msg || !bus) {
        if (msg) dbus_message_unref(msg);
        error = "Sistem veri yoluna (D-Bus) bağlanılamadı.";
        return NULL;
    }
    DBusError e;
    dbus_error_init(&e);
    DBusMessage* reply = dbus_connection_send_with_reply_and_block(bus, msg, timeoutMs, &e);
    dbus_message_unref(msg);
    if (!reply) {
        error = e.message ? e.message : "Bilinmeyen D-Bus hatası";
        dbus_error_free(&e);
    }
    return reply;
}
DBusMessage* send(DBusMessage* msg, int timeoutMs, std::string& error) {
    return sendOn(systemBus(), msg, timeoutMs, error);
}

DBusConnection* sessionBus() {
    static DBusConnection* bus = NULL;
    if (!bus && getenv("DBUS_SESSION_BUS_ADDRESS")) {
        bus = dbus_bus_get(DBUS_BUS_SESSION, NULL);
        if (bus) dbus_connection_set_exit_on_disconnect(bus, FALSE);
    }
    return bus;
}

const char* const kWho = "Kapanma Zamanlayıcı";
const char* const kWhy = "Bilgisayar uyanık tutuluyor";
int inhibitFd = -1;

// Masaüstlerinin kendi uyku engelleri. Program kapanırsa ya da çökerse masaüstü engeli kendisi kaldırır.
struct Desktop {
    const char* svc[3];
    const char* release;
    bool gnome;     // farklı parametreler alır
    bool display;   // ekran engeli mi, uyku engeli mi
    dbus_uint32_t cookie;
    bool held;
} desktops[] = {
    // GNOME, Cinnamon, MATE, Budgie
    {{"org.gnome.SessionManager", "/org/gnome/SessionManager", "org.gnome.SessionManager"}, "Uninhibit", true, false, 0, false},
    // KDE, Xfce, LXQt
    {{"org.freedesktop.PowerManagement", "/org/freedesktop/PowerManagement/Inhibit", "org.freedesktop.PowerManagement.Inhibit"}, "UnInhibit", false, false, 0, false},
    // Ekran: çoğu masaüstü
    {{"org.freedesktop.ScreenSaver", "/org/freedesktop/ScreenSaver", "org.freedesktop.ScreenSaver"}, "UnInhibit", false, true, 0, false},
};

void releaseDesktop(Desktop& d) {
    if (!d.held) return;
    d.held = false;
    DBusMessage* m = newCall(d.svc, d.release);
    std::string err;
    if (m) dbus_message_append_args(m, DBUS_TYPE_UINT32, &d.cookie, DBUS_TYPE_INVALID);
    if (DBusMessage* r = sendOn(sessionBus(), m, 1000, err)) dbus_message_unref(r);
}

bool inhibitDesktop(Desktop& d, bool display) {
    DBusConnection* bus = sessionBus();
    if (!bus || !dbus_bus_name_has_owner(bus, d.svc[0], NULL)) return false;
    DBusMessage* m = newCall(d.svc, "Inhibit");
    const dbus_uint32_t xid = 0, flags = 4 | (display ? 8 : 0);  // 4: uyku, 8: boşta sayılma
    if (m && d.gnome) dbus_message_append_args(m, DBUS_TYPE_STRING, &kWho, DBUS_TYPE_UINT32, &xid,
                                               DBUS_TYPE_STRING, &kWhy, DBUS_TYPE_UINT32, &flags, DBUS_TYPE_INVALID);
    else if (m) dbus_message_append_args(m, DBUS_TYPE_STRING, &kWho, DBUS_TYPE_STRING, &kWhy, DBUS_TYPE_INVALID);
    std::string err;
    if (DBusMessage* r = sendOn(bus, m, 1000, err)) {
        d.held = dbus_message_get_args(r, NULL, DBUS_TYPE_UINT32, &d.cookie, DBUS_TYPE_INVALID);
        dbus_message_unref(r);
    }
    return d.held;
}
}

namespace platform {
void init() {}

float uiScale() {
    fl_open_display();
    const char* dpi = XGetDefault(fl_display, "Xft", "dpi");
    const double s = dpi ? atof(dpi) / 96.0 : 1.0;
    return s > 1.0 && s <= 4.0 ? (float)s : 1.0f;
}

bool acquireSingleInstance() {
    const char* dir = getenv("XDG_RUNTIME_DIR");
    if (!dir || !*dir) dir = getenv("HOME");
    if (!dir || !*dir) return true;
    const std::string path = std::string(dir) + "/.kapanma-zamanlayici.lock";
    // Dosya bilerek açık kalır; süreç bitince kilit kendiliğinden kalkar.
    const int fd = open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);
    return fd < 0 || flock(fd, LOCK_EX | LOCK_NB) == 0;
}

int64_t monotonicMs() {
    struct timespec t;
    if (clock_gettime(CLOCK_BOOTTIME, &t) != 0) clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

Ability canShutdown() {
    std::string err;
    Ability result = No;
    if (DBusMessage* r = send(newCall(kLogin, "CanPowerOff"), 5000, err)) {
        const char* s = "";
        if (dbus_message_get_args(r, NULL, DBUS_TYPE_STRING, &s, DBUS_TYPE_INVALID))
            result = !strcmp(s, "yes") ? Yes : !strcmp(s, "challenge") ? NeedsPassword : No;
        dbus_message_unref(r);
    } else if (DBusMessage* r2 = send(newCall(kConsoleKit, "CanStop"), 5000, err)) {
        dbus_bool_t ok = FALSE;
        dbus_message_get_args(r2, NULL, DBUS_TYPE_BOOLEAN, &ok, DBUS_TYPE_INVALID);
        result = ok ? Yes : No;
        dbus_message_unref(r2);
    }
    return result;
}

bool supportsForce() { return false; }

bool shutdownNow(bool, std::string& error) {
    DBusMessage* m = newCall(kLogin, "PowerOff");
    dbus_bool_t interactive = TRUE;  // gerekirse masaüstü şifre sorabilsin
    if (m) dbus_message_append_args(m, DBUS_TYPE_BOOLEAN, &interactive, DBUS_TYPE_INVALID);
    DBusMessage* r = send(m, 120000, error);
    if (!r) {
        std::string ignored;  // systemd olmayan eski sistemler
        r = send(newCall(kConsoleKit, "Stop"), 30000, ignored);
    }
    if (!r) return false;
    dbus_message_unref(r);
    return true;
}

bool keepAwake(bool system, bool display) {
    static bool nowSystem = false, nowDisplay = false, ok = true;
    system = system || display;
    if (system == nowSystem && display == nowDisplay) return ok;
    nowSystem = system;
    nowDisplay = display;
    if (inhibitFd >= 0) {
        close(inhibitFd);
        inhibitFd = -1;
    }
    const size_t n = sizeof desktops / sizeof desktops[0];
    for (size_t i = 0; i < n; i++) releaseDesktop(desktops[i]);
    ok = true;
    if (!system) return ok;

    ok = false;
    DBusMessage* m = newCall(kLogin, "Inhibit");
    const char *what = "idle", *mode = "block";
    if (m) dbus_message_append_args(m, DBUS_TYPE_STRING, &what, DBUS_TYPE_STRING, &kWho,
                                    DBUS_TYPE_STRING, &kWhy, DBUS_TYPE_STRING, &mode, DBUS_TYPE_INVALID);
    std::string err;
    if (DBusMessage* r = send(m, 2000, err)) {
        if (dbus_message_get_args(r, NULL, DBUS_TYPE_UNIX_FD, &inhibitFd, DBUS_TYPE_INVALID)) ok = true;
        else inhibitFd = -1;
        dbus_message_unref(r);
    }
    for (size_t i = 0; i < n; i++) {
        if (desktops[i].display && !display) continue;
        const bool held = inhibitDesktop(desktops[i], display);
        if (!desktops[i].display) ok = ok || held;
    }
    return ok;
}

bool prefersDark() {
    static const char* const portal[3] = {"org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
                                          "org.freedesktop.portal.Settings"};
    DBusConnection* bus = sessionBus();
    if (!bus || !dbus_bus_name_has_owner(bus, portal[0], NULL)) return false;
    DBusMessage* m = newCall(portal, "Read");
    const char *ns = "org.freedesktop.appearance", *key = "color-scheme";
    if (m) dbus_message_append_args(m, DBUS_TYPE_STRING, &ns, DBUS_TYPE_STRING, &key, DBUS_TYPE_INVALID);
    std::string err;
    DBusMessage* r = sendOn(bus, m, 1000, err);
    if (!r) return false;
    dbus_uint32_t v = 0;
    DBusMessageIter it;
    if (dbus_message_iter_init(r, &it)) {
        while (dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_VARIANT) {  // iç içe variant
            DBusMessageIter sub;
            dbus_message_iter_recurse(&it, &sub);
            it = sub;
        }
        if (dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_UINT32) dbus_message_iter_get_basic(&it, &v);
    }
    dbus_message_unref(r);
    return v == 1;
}

void styleWindow(Fl_Window*, bool) {}  // başlık çubuğunu pencere yöneticisi çizer
bool showOtherInstance() { return false; }
bool hasTray() { return false; }
void trayInit(const char*, void (*)(), void (*)()) {}
void trayText(const char*) {}
void trayRemove() {}

void setIcon(Fl_Window* w) {
    // Güç simgesi: mavi daire, üstü açık beyaz halka ve dik çizgi.
    enum { N = 64 };
    static unsigned char px[N * N * 4];
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            const double dx = x - 31.5, dy = y - 31.5, r = sqrt(dx * dx + dy * dy);
            const bool stem = fabs(dx) < 3 && dy > -20 && dy < 0;
            const bool ring = r > 13 && r < 19 && !(dy < 0 && fabs(dx) < 8);
            const bool white = stem || ring;
            unsigned char* p = px + (y * N + x) * 4;
            p[0] = white ? 255 : 37; p[1] = white ? 255 : 99; p[2] = white ? 255 : 235;
            p[3] = r < 31 ? 255 : 0;
        }
    static Fl_RGB_Image img(px, N, N, 4);
    w->icon(&img);
}

void setOnTop(Fl_Window* w, bool on) {
    if (!w->shown()) return;
    XEvent e;
    memset(&e, 0, sizeof e);
    e.xclient.type = ClientMessage;
    e.xclient.window = fl_xid(w);
    e.xclient.message_type = XInternAtom(fl_display, "_NET_WM_STATE", False);
    e.xclient.format = 32;
    e.xclient.data.l[0] = on ? 1 : 0;
    e.xclient.data.l[1] = XInternAtom(fl_display, "_NET_WM_STATE_ABOVE", False);
    e.xclient.data.l[3] = 1;
    XSendEvent(fl_display, RootWindow(fl_display, fl_screen), False,
               SubstructureRedirectMask | SubstructureNotifyMask, &e);
    XFlush(fl_display);
}
}
