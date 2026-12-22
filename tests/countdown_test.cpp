#include "../src/countdown.h"
#include <stdio.h>

static int failed = 0;
#define CHECK(c) do { if (!(c)) { printf("HATA satır %d: %s\n", __LINE__, #c); failed++; } } while (0)

static Now at(int64_t s, int64_t wallShift = 0) { Now n = {s * 1000, (1000000 + s + wallShift) * 1000}; return n; }
// from..to arasında her saniye tick; Fired olursa o saniyeyi, olmazsa -1 döner.
static int64_t run(Countdown& c, int64_t from, int64_t to, int64_t shift = 0) {
    for (int64_t t = from; t <= to; t++) if (c.tick(at(t, shift)) == Countdown::Fired) return t;
    return -1;
}

int main() {
    { Countdown c; c.startAfter(3600000, at(0));                   // tam 1 saatte
      CHECK(run(c, 1, 3539) == -1); CHECK(c.state() == Countdown::Running);
      c.tick(at(3540)); CHECK(c.state() == Countdown::Warning);
      CHECK(run(c, 3541, 4000) == 3600); }
    { Countdown c; c.startAfter(60000, at(0)); CHECK(run(c, 1, 200) == 60); }   // en kısa süre
    { Countdown c; c.startAfter(600000, at(0)); run(c, 1, 100); c.cancel();     // iptal
      CHECK(run(c, 101, 2000) == -1); CHECK(c.state() == Countdown::Idle); }
    { Countdown c; c.startAfter(600000, at(0)); run(c, 1, 570);                 // uyarıda erteleme
      CHECK(c.state() == Countdown::Warning); c.postpone(600000);
      CHECK(c.state() == Countdown::Running); CHECK(run(c, 571, 5000) == 1200); }
    { Countdown c; c.startAfter(600000, at(0)); run(c, 1, 100);                 // uykuda süre doldu
      CHECK(c.tick(at(9000)) == Countdown::Warning); CHECK(run(c, 9001, 9999) == 9060); }
    { Countdown c; c.startAfter(600000, at(0)); run(c, 1, 580);                 // uyarı sırasında uyku
      CHECK(c.tick(at(9000)) == Countdown::Warning); CHECK(run(c, 9001, 9999) == 9060); }
    { Countdown c; c.startAfter(600000, at(0));                                 // sistem saati değişti: süre modu etkilenmez
      CHECK(run(c, 1, 300, 0) == -1); CHECK(run(c, 301, 2000, 86400) == 600); }
    { Countdown c; Now n = at(0); c.startAt(n.wall + 600000, n);                // belirli saat
      CHECK(run(c, 1, 2000) == 600); }
    { Countdown c; Now n = at(0); c.startAt(n.wall + 600000, n); run(c, 1, 100);// saat ileri alındı: yine tam uyarı
      CHECK(run(c, 101, 2000, 86400) == 161); }
    { Countdown c; Now n = at(0); c.startAt(n.wall + 600000, n); run(c, 1, 100);// saat 100 sn geri alındı
      CHECK(run(c, 101, 2000, -100) == 700); }
    { Countdown c; Now n = at(0); c.startAt(n.wall + 20000, n); CHECK(run(c, 1, 200) == 61); } // çok yakın saat
    { Countdown c; c.postpone(1000); CHECK(c.state() == Countdown::Idle); }
    if (!failed) puts("Tüm testler geçti");
    return failed != 0;
}
