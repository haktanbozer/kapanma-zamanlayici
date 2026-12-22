#include "countdown.h"
#include "draw.h"
#include "platform.h"
#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Int_Input.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/time.h>
#endif

static const char* const kTitle = "Kapanma Zamanlayıcı";
static float gScale = 1.0f;
static int S(int v) { return (int)(v * gScale + 0.5f); }

struct Theme {
    Fl_Color bg, card, soft, text, muted, accent, onAccent, danger, warnBg;
    Fl_Color page;  // o anki zemin: normalde bg, uyarıda warnBg
};
static Theme T;
static void setTheme(bool dark) {
    if (dark) {
        T.bg = fl_rgb_color(24, 26, 32);      T.card = fl_rgb_color(35, 38, 47);
        T.soft = fl_rgb_color(54, 58, 71);    T.text = fl_rgb_color(238, 240, 245);
        T.muted = fl_rgb_color(162, 168, 182); T.accent = fl_rgb_color(110, 150, 255);
        T.onAccent = fl_rgb_color(14, 20, 40); T.danger = fl_rgb_color(255, 118, 112);
        T.warnBg = fl_rgb_color(52, 28, 32);
    } else {
        T.bg = fl_rgb_color(242, 244, 248);   T.card = fl_rgb_color(255, 255, 255);
        T.soft = fl_rgb_color(227, 231, 239); T.text = fl_rgb_color(24, 28, 38);
        T.muted = fl_rgb_color(94, 101, 117); T.accent = fl_rgb_color(52, 97, 235);
        T.onAccent = fl_rgb_color(255, 255, 255); T.danger = fl_rgb_color(200, 38, 38);
        T.warnBg = fl_rgb_color(255, 235, 234);
    }
    T.page = T.bg;
}

// Yuvarlak köşeli düğme. Radyo türünde seçili olan vurgulanır.
class Button : public Fl_Button {
public:
    enum Kind { Primary, Soft, Segment };
    Button(int x, int y, int w, int h, const char* l, Kind kind, const Fl_Color* back, int size = 14, int radius = 10)
        : Fl_Button(S(x), S(y), S(w), S(h), l), kind_(kind), back_(back), radius_(radius) {
        labelsize(S(size));
        if (kind == Segment) type(FL_RADIO_BUTTON);
    }
    int handle(int e) {
        if (e == FL_ENTER || e == FL_LEAVE) redraw();
        const int r = Fl_Button::handle(e);
        return e == FL_ENTER || e == FL_LEAVE ? 1 : r;
    }
    void draw() {
        const bool chosen = kind_ == Segment && value();
        Fl_Color fill = kind_ == Primary ? T.accent : kind_ == Soft ? T.soft : chosen ? T.card : *back_;
        const Fl_Color fg = kind_ == Primary ? T.onAccent : kind_ == Segment && !chosen ? T.muted : T.text;
        if (kind_ != Segment && value()) fill = fl_color_average(fill, T.text, 0.82f);
        else if (kind_ != Segment && Fl::belowmouse() == this) fill = fl_color_average(fill, T.text, 0.92f);
        draw::Bitmap b(x(), y(), w(), h(), *back_);
        b.roundRect(0, 0, w(), h(), S(radius_), fill);
        if (Fl::focus() == this)
            b.roundRect(S(2), S(2), w() - 2 * S(2), h() - 2 * S(2), S(radius_ - 2), fg, 1.5f * gScale);
        b.show();
        fl_font(FL_HELVETICA_BOLD, labelsize());
        fl_color(fg);
        fl_draw(label(), x(), y(), w(), h(), FL_ALIGN_CENTER);
    }
private:
    const Kind kind_;
    const Fl_Color* back_;
    const int radius_;
};

// Başlık, açıklama ve sağda aç/kapa anahtarı. Satırın tamamı tıklanır.
class Switch : public Fl_Button {
public:
    Switch(int y, const char* title, const char* hint) : Fl_Button(S(34), S(y), S(312), S(44), title), hint_(hint) {
        type(FL_TOGGLE_BUTTON);
    }
    void hint(const char* h) { if (h != hint_) { hint_ = h; redraw(); } }
    void draw() {
        const bool on = value() && active();
        draw::Bitmap b(x(), y(), w(), h(), T.card);
        const float sw = S(40), sh = S(22), sx = w() - sw - S(8), sy = (h() - sh) / 2, knob = sh - S(6);
        b.roundRect(sx, sy, sw, sh, sh / 2, on ? T.accent : T.soft);
        b.roundRect(on ? sx + sw - knob - S(3) : sx + S(3), sy + S(3), knob, knob, knob / 2, on ? T.onAccent : T.muted);
        if (Fl::focus() == this) b.roundRect(1, 1, w() - 2, h() - 2, S(8), T.accent, 1.5f * gScale);
        b.show();
        fl_font(FL_HELVETICA, S(14));
        fl_color(active() ? T.text : T.muted);
        fl_draw(label(), x() + S(8), y() + S(4), w(), S(20), FL_ALIGN_LEFT);
        fl_font(FL_HELVETICA, S(11));
        fl_color(T.muted);
        fl_draw(hint_, x() + S(8), y() + S(23), w(), S(16), FL_ALIGN_LEFT);
    }
private:
    const char* hint_;
};

class Card : public Fl_Box {
public:
    Card(int x, int y, int w, int h, const Fl_Color* fill) : Fl_Box(S(x), S(y), S(w), S(h)), fill_(fill) {}
    void draw() {
        draw::Bitmap b(x(), y(), w(), h(), T.page);
        b.roundRect(0, 0, w(), h(), S(14), *fill_);
        b.show();
    }
private:
    const Fl_Color* fill_;
};

class Ring : public Fl_Box {
public:
    Ring(int x, int y, int size) : Fl_Box(S(x), S(y), S(size), S(size)), part_(1), color_(0) {}
    void set(float part, Fl_Color c) { part_ = part; color_ = c; redraw(); }
    void draw() {
        const float width = S(12);
        draw::Bitmap b(x(), y(), w(), h(), T.page);
        b.ring(w() / 2.0f - width / 2 - 1, width, part_, T.soft, color_);
        b.show();
    }
private:
    float part_;
    Fl_Color color_;
};

// Tıklanınca ya da Tab ile gelince içeriğin tümünü seçer; yazılan sayı eskisinin yerine geçer.
class NumberInput : public Fl_Int_Input {
public:
    NumberInput(int x, int y, int w, int h) : Fl_Int_Input(x, y, w, h) {}
    int handle(int event) {
        const int r = Fl_Int_Input::handle(event);
        if (event == FL_FOCUS || event == FL_RELEASE) position(size(), 0);
        return r;
    }
};

// (-) 01 (+) biçiminde sayı alanı; elle de yazılabilir.
class Stepper : public Fl_Group {
public:
    Stepper(int x, int y, int step) : Fl_Group(S(x), S(y), S(138), S(44)), max_(99), step_(step),
        minus_(x, y + 3, 38, 38, "\xE2\x88\x92", Button::Soft, &T.card, 18, 19),
        input_(S(x + 44), S(y), S(50), S(44)),
        plus_(x + 100, y + 3, 38, 38, "+", Button::Soft, &T.card, 18, 19) {
        input_.box(FL_FLAT_BOX);
        input_.color(T.card);
        input_.textsize(S(30));
        input_.textcolor(T.text);
        input_.cursor_color(T.accent);
        input_.selection_color(T.accent);
        input_.maximum_size(2);
        input_.when(FL_WHEN_CHANGED);
        input_.callback(changed, this);
        minus_.callback(down, this);
        plus_.callback(up, this);
        end();
    }
    int get() const {
        const int v = atoi(input_.value());
        return v < 0 ? 0 : v > max_ ? max_ : v;
    }
    void set(int v) {
        char b[16];
        snprintf(b, sizeof b, "%02d", v);
        input_.value(b);
    }
    void limit(int max) { max_ = max; set(get()); }

private:
    static void changed(Fl_Widget*, void* p) { ((Stepper*)p)->do_callback(); }
    static void down(Fl_Widget*, void* p) { ((Stepper*)p)->move(-1); }
    static void up(Fl_Widget*, void* p) { ((Stepper*)p)->move(1); }
    void move(int dir) {
        // Adımın katlarına yuvarla, sınırda başa sar.
        const int v = get();
        int n = dir > 0 ? (v / step_ + 1) * step_ : (v + step_ - 1) / step_ * step_ - step_;
        if (n > max_) n = 0;
        if (n < 0) n = max_ / step_ * step_;
        set(n);
        do_callback();
    }
    int max_, step_;
    Button minus_;
    NumberInput input_;
    Button plus_;
};

static Now nowTime() {
    Now n;
    n.mono = platform::monotonicMs();
#ifdef _WIN32
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    n.wall = (int64_t)((((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime) / 10000) - 11644473600000LL;
#else
    struct timeval tv;
    gettimeofday(&tv, NULL);
    n.wall = (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
#endif
    return n;
}

static struct tm localTm(int64_t wallMs) {
    const time_t t = (time_t)(wallMs / 1000);
    struct tm* p = localtime(&t);
    struct tm zero;
    memset(&zero, 0, sizeof zero);
    return p ? *p : zero;
}

// Bir sonraki SS:DD anı; geçmişse ertesi gün.
static int64_t nextOccurrence(int hour, int minute, int64_t wallNow) {
    for (int day = 0; day < 2; day++) {
        struct tm t = localTm(wallNow);
        t.tm_mday += day;
        t.tm_hour = hour;
        t.tm_min = minute;
        t.tm_sec = 0;
        t.tm_isdst = -1;
        const int64_t r = (int64_t)mktime(&t) * 1000;
        if (r > wallNow) return r;
    }
    return wallNow + 24LL * 3600 * 1000;
}

static std::string clockText(int64_t wallMs, int64_t wallNow) {
    const struct tm t = localTm(wallMs), n = localTm(wallNow), next = localTm(wallNow + 24LL * 3600 * 1000);
    char b[64];
    if (t.tm_yday == n.tm_yday) snprintf(b, sizeof b, "%02d:%02d", t.tm_hour, t.tm_min);
    else if (t.tm_yday == next.tm_yday) snprintf(b, sizeof b, "yarın %02d:%02d", t.tm_hour, t.tm_min);
    else snprintf(b, sizeof b, "%02d.%02d.%d %02d:%02d", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900, t.tm_hour, t.tm_min);
    return b;
}

class App {
public:
    explicit App(bool test) : test_(test), total_(1), sheetYes_(NULL), sheetNo_(NULL) {
        const bool force = platform::supportsForce();
        const int startY = 274 + (force ? 3 : 2) * 44 + 26, H = startY + 52 + 28;
        win_ = new Fl_Double_Window(S(380), S(H));
        win_->callback(onClose, this);

        setup_ = page(H);
        new Card(24, 20, 332, 44, &T.soft);
        mode_[0] = new Button(28, 24, 162, 36, "Süre sonra", Button::Segment, &T.soft);
        mode_[1] = new Button(190, 24, 162, 36, "Belirli saatte", Button::Segment, &T.soft);
        for (int i = 0; i < 2; i++) mode_[i]->callback(onMode, this);
        mode_[0]->setonly();

        new Card(24, 78, 332, 134, &T.card);
        text(38, 88, 138, 20, "Saat", 12, T.muted);
        text(204, 88, 138, 20, "Dakika", 12, T.muted);
        hours_ = new Stepper(38, 112, 1);
        mins_ = new Stepper(204, 112, 5);
        hours_->callback(onChange, this);
        mins_->callback(onChange, this);
        preview_ = text(38, 172, 304, 26, "", 14, T.text);
        for (int i = 0; i < 4; i++) {
            preset_[i] = new Button(24 + i * 85, 224, 77, 36, "", Button::Soft, &T.page, 13, 18);
            preset_[i]->callback(onPreset, (long)i);
        }

        new Card(24, 274, 332, (force ? 3 : 2) * 44 + 12, &T.card);
        awake_ = new Switch(280, "Uyanık tut", "");
        display_ = new Switch(324, "Ekran da açık kalsın", "Film veya sunum için");
        force_ = new Switch(368, "Zorla kapat", "Kaydedilmemiş işler kaybolur");
        if (!force) force_->hide();
        awake_->value(1);
        awake_->callback(onAwake, this);
        display_->callback(onAwake, this);
        start_ = new Button(24, startY, 332, 52, "Başlat", Button::Primary, &T.page, 17, 14);
        start_->callback(onStart, this);
        setup_->end();

        run_ = page(H);
        head_ = text(24, 16, 332, 28, "", 17, T.text);
        ring_ = new Ring(70, 80, 240);
        big_ = text(80, 164, 220, 54, "", 40, T.text);
        big_->labelfont(FL_HELVETICA_BOLD);
        sub_ = text(90, 218, 200, 24, "", 14, T.muted);
        note_ = text(24, 44, 332, 22, "", 13, T.muted);
        Button* later = new Button(24, startY - 56, 332, 46, "10 dk ertele", Button::Soft, &T.page, 15, 14);
        later->callback(onPostpone, this);
        Button* cancel = new Button(24, startY, 332, 52, "İptal et", Button::Primary, &T.page, 17, 14);
        cancel->callback(onCancel, this);
        run_->end();

        sheet_ = page(H);
        new Card(24, 90, 332, 236, &T.card);
        sheetTitle_ = text(40, 108, 300, 30, "", 17, T.text);
        sheetTitle_->labelfont(FL_HELVETICA_BOLD);
        sheetText_ = text(40, 142, 300, 66, "", 13, T.muted);
        sheetA_ = new Button(40, 218, 300, 42, "", Button::Primary, &T.card, 14, 12);
        sheetB_ = new Button(40, 268, 300, 42, "", Button::Soft, &T.card, 14, 12);
        sheetA_->callback(onSheetA, this);
        sheetB_->callback(onSheetB, this);
        sheet_->end();

        text(0, H - 24, 380, 18, test_ ? "TEST MODU: bilgisayar kapatılmaz" : "", 11, T.danger);
        win_->end();
        self() = this;
        setMode();
        view(setup_);
        setWarning(false);
        applyAwake();
        platform::setIcon(win_);
    }
    void show(int argc, char** argv, bool dark) {
        dark_ = dark;
        win_->show(argc, argv);
        platform::styleWindow(win_, dark_);
        platform::trayInit(kTitle, onTrayShow, onTrayQuit);
        Fl::add_timeout(1.0, onTimer, this);
    }

private:
    typedef void (App::*Action)();
    static App*& self() { static App* a = NULL; return a; }
    static App* app(void* p) { return (App*)p; }
    static Fl_Group* page(int h) { return new Fl_Group(0, 0, S(380), S(h) - S(26)); }
    static Fl_Box* text(int x, int y, int w, int h, const char* t, int size, Fl_Color c) {
        Fl_Box* b = new Fl_Box(S(x), S(y), S(w), S(h), t);
        b->labelsize(S(size));
        b->labelcolor(c);
        b->align(FL_ALIGN_CENTER | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
        return b;
    }
    static void setText(Fl_Widget* w, const std::string& s) {
        if (w->label() && s == w->label()) return;  // değişmeyeni yeniden çizme
        w->copy_label(s.c_str());
        w->window() ? w->window()->redraw() : w->redraw();
    }
    static void setTitle(Fl_Window* w, const std::string& s) {
        if (!w->label() || s != w->label()) w->copy_label(s.c_str());
    }

    bool clockMode() const { return mode_[1]->value() != 0; }
    bool counting() const { return count_.state() == Countdown::Running || count_.state() == Countdown::Warning; }

    void view(Fl_Group* g) {
        Fl_Group* all[3] = {setup_, run_, sheet_};
        for (int i = 0; i < 3; i++) all[i] == g ? all[i]->show() : all[i]->hide();
        win_->redraw();
    }
    void home() { view(counting() ? run_ : setup_); }

    // Pencere içi soru/uyarı. Geri sayım bu sırada işlemeye devam eder.
    void ask(const std::string& title, const std::string& msg, const char* a, Action yes, const char* b, Action no) {
        setText(sheetTitle_, title);
        setText(sheetText_, msg);
        sheetA_->label(a);
        sheetB_->label(b ? b : "");
        b ? sheetB_->show() : sheetB_->hide();
        sheetYes_ = yes;
        sheetNo_ = no;
        view(sheet_);
        sheetA_->take_focus();
    }
    static void onSheetA(Fl_Widget*, void* p) { App* a = app(p); (a->*(a->sheetYes_))(); }
    static void onSheetB(Fl_Widget*, void* p) { App* a = app(p); (a->*(a->sheetNo_))(); }

    void setMode() {
        static const char* const durations[4] = {"30 dk", "1 saat", "2 saat", "3 saat"};
        static const char* const clocks[4] = {"22:00", "23:00", "00:00", "01:00"};
        const bool clock = clockMode();
        for (int i = 0; i < 4; i++) preset_[i]->label(clock ? clocks[i] : durations[i]);
        const struct tm t = localTm(nowTime().wall + 3600 * 1000);
        hours_->limit(clock ? 23 : 99);
        mins_->limit(59);
        hours_->set(clock ? t.tm_hour : 1);
        mins_->set(clock ? t.tm_min : 0);
        win_->redraw();
        refresh();
    }
    static void onMode(Fl_Widget*, void* p) { app(p)->setMode(); }
    static void onPreset(Fl_Widget*, long i) {
        static const int durations[4] = {30, 60, 120, 180}, clocks[4] = {22 * 60, 23 * 60, 0, 60};
        App* a = self();
        const int m = a->clockMode() ? clocks[i] : durations[i];
        a->hours_->set(m / 60);
        a->mins_->set(m % 60);
        a->refresh();
    }
    static void onChange(Fl_Widget*, void* p) { app(p)->refresh(); }
    static void onAwake(Fl_Widget*, void* p) { app(p)->applyAwake(); }

    // Anahtar açıkken program boyunca, kapalıyken yalnızca geri sayım sürerken uyku önlenir.
    void applyAwake() {
        const bool on = awake_->value() != 0;
        on ? display_->activate() : display_->deactivate();
        const bool ok = platform::keepAwake(on || counting(), on && display_->value());
        awake_->hint(!on ? "Yalnızca geri sayım sürerken uyku önlenir"
                     : ok ? "Program açıkken bilgisayar uyumaz" : "Bu sistemde uyku önlenemedi");
        display_->redraw();
    }

    static void onStart(Fl_Widget*, void* p) {
        App* a = app(p);
        if (!a->clockMode() && a->hours_->get() * 60 + a->mins_->get() == 0) return;
        const platform::Ability can = a->test_ ? platform::Yes : platform::canShutdown();
        if (can == platform::No)
            a->ask("Kapatma izni yok", "Bu hesap bilgisayarı kapatamıyor. Geri sayım başlatılmadı.", "Tamam", &App::home, NULL, NULL);
        else if (can == platform::NeedsPassword)
            a->ask("Şifre gerekebilir", "Sistem, kapanma anında şifre isteyebilir. Başında olmazsanız bilgisayar kapanmayabilir.",
                   "Vazgeç", &App::home, "Yine de başlat", &App::begin);
        else a->begin();
    }
    void begin() {
        const int h = hours_->get(), m = mins_->get();
        const Now now = nowTime();
        if (clockMode()) count_.startAt(nextOccurrence(h, m, now.wall), now);
        else count_.startAfter((int64_t)(h * 60 + m) * 60 * 1000, now);
        total_ = std::max<int64_t>(1, count_.remaining(now));
        applyAwake();
        view(run_);
        update();
    }
    static void onCancel(Fl_Widget*, void* p) { app(p)->stop(); }
    static void onPostpone(Fl_Widget*, void* p) {
        App* a = app(p);
        a->count_.postpone(10 * 60 * 1000);
        a->total_ = std::max(a->total_, a->count_.remaining(nowTime()));
        a->setWarning(false);
        a->update();
    }

    static void onClose(Fl_Widget*, void* p) { app(p)->close(); }
    void close() {
        if (!counting()) { quit(); return; }
        if (platform::hasTray())
            ask("Geri sayım sürüyor", "Program saatin yanındaki simgede çalışmayı sürdürebilir.",
                "Arka planda sürdür", &App::hideToTray, "İptal et ve çık", &App::quit);
        else
            ask("Geri sayım sürüyor", "Çıkarsanız zamanlanmış kapanma iptal olur. Sürmesi için pencereyi küçültün.",
                "Geri dön", &App::home, "İptal et ve çık", &App::quit);
    }
    void hideToTray() { home(); win_->hide(); }
    void quit() {
        platform::keepAwake(false, false);
        platform::trayRemove();
        exit(0);
    }
    void reveal() {
        win_->show();
        platform::styleWindow(win_, dark_);
    }
    static void onTrayShow() { self()->reveal(); }
    static void onTrayQuit() {
        if (self()->counting()) self()->reveal();
        self()->close();
    }
    static void onTimer(void* p) {
        App* a = app(p);
        a->update();
        // Bir sonraki tam saniyede uyan.
        const int64_t left = a->count_.remaining(nowTime());
        Fl::repeat_timeout(left > 0 ? (left % 1000) / 1000.0 + 0.01 : 1.0, onTimer, a);
    }

    void stop() {
        count_.cancel();
        setWarning(false);
        applyAwake();
        view(setup_);
        platform::trayText(kTitle);
        refresh();
    }
    void setWarning(bool on) {
        T.page = on ? T.warnBg : T.bg;
        win_->color(T.page);
        big_->labelcolor(on ? T.danger : T.text);
        platform::setOnTop(win_, on);
        win_->redraw();
    }

    void refresh() {  // kurulum ekranı
        const int h = hours_->get(), m = mins_->get();
        const Now now = nowTime();
        const bool valid = clockMode() || h * 60 + m > 0;
        const int64_t at = clockMode() ? nextOccurrence(h, m, now.wall) : now.wall + (int64_t)(h * 60 + m) * 60000;
        setText(preview_, valid ? "Kapanış: " + clockText(at, now.wall) : "En az 1 dakika seçin");
        setTitle(win_, kTitle);
    }

    void update() {
        const Countdown::State before = count_.state();
        if (before == Countdown::Idle) { refresh(); return; }
        if (before == Countdown::Fired) return;
        const Now now = nowTime();
        const Countdown::State s = count_.tick(now);
        if (s == Countdown::Fired) { fire(); return; }
        const bool warn = s == Countdown::Warning;
        if (warn && before != s) {
            view(run_);  // açık bir soru varsa uyarı onun önüne geçer
            reveal();    // simge durumundan ya da saatin yanından geri getirir
            setWarning(true);
            fl_beep();
        }
        const int64_t ms = count_.remaining(now), left = (ms + 999) / 1000;
        char b[32];
        snprintf(b, sizeof b, "%02d:%02d:%02d", (int)(left / 3600), (int)(left / 60 % 60), (int)(left % 60));
        setText(big_, b);
        setTitle(win_, std::string(b) + " - " + kTitle);
        const std::string at = clockText(count_.wallDeadline(now), now.wall);
        platform::trayText(("Kapanış: " + at).c_str());
        setText(head_, warn ? "Bilgisayar kapanmak üzere!" : "Bilgisayar kapanacak");
        setText(sub_, at);
        setText(note_, warn ? "Açık belgelerinizi şimdi kaydedin." : "Geri sayım sürerken bilgisayar uyumaz.");
        const float part = (float)ms / (warn ? (int64_t)Countdown::kWarnMs : total_);
        ring_->set(std::min(1.0f, std::max(0.0f, part)), warn ? T.danger : T.accent);
    }

    void fire() {
        setText(big_, "00:00:00");
        setText(head_, "Kapatılıyor…");
        ring_->set(0, T.danger);
        Fl::flush();
        platform::keepAwake(false, false);  // kendi uyku engelimiz kapanmayı geciktirmesin
        std::string err;
        const bool ok = test_ || platform::shutdownNow(force_->value() != 0, err);
        stop();
        if (test_) ask("Test tamamlandı", "Gerçek kullanımda bilgisayar şimdi kapanacaktı.", "Tamam", &App::home, NULL, NULL);
        else if (!ok) ask("Bilgisayar kapatılamadı", err, "Tamam", &App::home, NULL, NULL);
    }

    const bool test_;
    bool dark_;
    int64_t total_;
    Action sheetYes_, sheetNo_;
    Countdown count_;
    Fl_Double_Window* win_;
    Fl_Group *setup_, *run_, *sheet_;
    Button *mode_[2], *preset_[4], *start_, *sheetA_, *sheetB_;
    Stepper *hours_, *mins_;
    Switch *awake_, *display_, *force_;
    Ring* ring_;
    Fl_Box *preview_, *head_, *big_, *sub_, *note_, *sheetTitle_, *sheetText_;
};

int main(int argc, char** argv) {
    bool test = false;
    int theme = -1;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--test")) test = true;
        else if (!strcmp(argv[i], "--dark")) theme = 1;
        else if (!strcmp(argv[i], "--light")) theme = 0;
    }

    platform::init();
    gScale = platform::uiScale();
    const bool dark = theme < 0 ? platform::prefersDark() : theme == 1;
    setTheme(dark);
    Fl::scheme("gtk+");

    if (!platform::acquireSingleInstance()) {
        if (!platform::showOtherInstance()) {
            fl_message_title_default(kTitle);
            fl_close = "Tamam";
            fl_alert("Kapanma Zamanlayıcı zaten çalışıyor.");
        }
        return 1;
    }
    App app(test);
    app.show(1, argv, dark);  // FLTK komut satırı seçeneklerini işlemesin
    // Süresiz bekleme (Fl::wait() ya da 1e20), Windows'ta pencere gizliyken hemen döner ve
    // işlemciyi meşgul eder. Sonlu süre bunu önler; zamanlayıcılar yine tam vaktinde çalışır.
    for (;;) Fl::wait(60);  // çıkış App::quit ile
}
