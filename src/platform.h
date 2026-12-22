// İşletim sistemine özgü işlemler. Her sistem için bir platform_*.cpp/.mm dosyası vardır.
#ifndef PLATFORM_H
#define PLATFORM_H
#include <stdint.h>
#include <string>

class Fl_Window;

namespace platform {
enum Ability { Yes, NeedsPassword, No };

void init();                    // pencere açılmadan önce: yazı tipi vb.
float uiScale();                // 1.0 = %100
bool acquireSingleInstance();   // başka kopya çalışıyorsa false
int64_t monotonicMs();          // uykuda geçen süreyi de sayar
Ability canShutdown();
bool supportsForce();
// İstek işletim sistemine iletildiyse true. Olmazsa error doldurulur.
bool shutdownNow(bool force, std::string& error);
// Boşta uykuyu (system) ve ekranın kapanmasını (display) önler. Sistem kabul etmezse false.
bool keepAwake(bool system, bool display);
bool prefersDark();             // sistem koyu tema mı kullanıyor
void styleWindow(Fl_Window* w, bool dark);  // show() sonrası: başlık çubuğu rengi
bool showOtherInstance();       // çalışan kopyanın penceresini öne getirir

// Saatin yanındaki simge; yalnızca Windows'ta vardır.
bool hasTray();
void trayInit(const char* title, void (*onShow)(), void (*onQuit)());
void trayText(const char* text);
void trayRemove();
void setIcon(Fl_Window* w);     // show() öncesi
void setOnTop(Fl_Window* w, bool on);
}
#endif
