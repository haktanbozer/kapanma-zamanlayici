// MinGW'nin iş parçacığı kütüphanesi Vista ile gelen GetTickCount64'ü içe aktarır;
// bu tek satır yüzünden program XP'de açılmazdı. İçe aktarma burada karşılanır.
// Yalnızca kütüphanenin zaman aşımlı beklemeleri kullanır, geri sayım kullanmaz.
#include <windows.h>
extern "C" {
static ULONGLONG WINAPI tick64() { return GetTickCount(); }
extern void* const imp_tick64 __asm__("__imp__GetTickCount64@0");
void* const imp_tick64 = (void*)tick64;
}
