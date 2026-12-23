# Kapanma Zamanlayıcı

Bilgisayarı seçtiğiniz süre sonunda ya da belirli bir saatte kapatan, açık kaldığı sürece de uyumasını önleyen küçük bir program. Windows XP'den 11'e ve Linux'ta çalışır.

![Kurulum ekranı, geri sayım ve son uyarı](docs/ekran.png)

## Özellikler

- **Süre sonra** (ör. 1 saat) veya **belirli saatte** (ör. 23:00) kapatma
- Son 60 saniyede öne gelen uyarı: iptal et ya da 10 dakika ertele
- **Uyanık tut:** program açıkken bilgisayar kendiliğinden uykuya geçmez
- Açık ve koyu tema
- İnternete bağlanmaz, yönetici yetkisi istemez, arka plan servisi kurmaz

## İndirme

Tüm sürümler: [Releases](../../releases)

| Sistem | Dosya |
|---|---|
| Windows XP SP3, Vista, 7, 8, 8.1, 10, 11 | [KapanmaZamanlayici.exe](https://github.com/haktanbozer/kapanma-zamanlayici/releases/download/v1.0.0/KapanmaZamanlayici.exe) |
| Debian, Ubuntu, Mint, Pardus (64 bit) | [kapanma-zamanlayici_1.0.0_amd64.deb](https://github.com/haktanbozer/kapanma-zamanlayici/releases/download/v1.0.0/kapanma-zamanlayici_1.0.0_amd64.deb) |
| Diğer Linux dağıtımları (64 bit, glibc 2.17+) | [kapanma-zamanlayici-1.0.0-linux-x86_64.tar.gz](https://github.com/haktanbozer/kapanma-zamanlayici/releases/download/v1.0.0/kapanma-zamanlayici-1.0.0-linux-x86_64.tar.gz) |
| macOS 10.13+ (Intel ve Apple Silicon) | [KapanmaZamanlayici-macos.zip](https://github.com/haktanbozer/kapanma-zamanlayici/releases/download/v1.0.0/KapanmaZamanlayici-macos.zip) |

**Windows:** Kurulum yoktur, dosyaya çift tıklayın. Program imzasız olduğu için Windows ilk açılışta uyarı gösterebilir.

**Debian/Ubuntu:**

```bash
sudo apt install ./kapanma-zamanlayici_1.0.0_amd64.deb
```

**macOS:** Zip dosyasını açıp uygulamayı **Uygulamalar** klasörüne taşıyın. Program imzasız olduğu için macOS ilk açılışta engeller; **Sistem Ayarları > Gizlilik ve Güvenlik** bölümünden **Yine de Aç**'ı seçin.

## Kullanım

1. Süreyi ya da saati seçin.
2. **Başlat**'a basın.
3. Vazgeçerseniz **İptal et**'e basın.

| Seçenek | Ne yapar? | Başlangıçta |
|---|---|---|
| Uyanık tut | Program açık olduğu sürece uykuyu önler. Kapalıyken uyku yalnızca geri sayım boyunca önlenir. | Açık |
| Ekran da açık kalsın | Ekranın kapanmasını da önler | Kapalı |
| Zorla kapat (yalnızca Windows) | Kaydedilmemiş belgeleri beklemez; **kaydedilmemiş işler kaybolur** | Kapalı |

Komut satırı seçenekleri:

| Seçenek | Ne yapar? |
|---|---|
| `--test` | Her şeyi çalıştırır ama bilgisayarı kapatmaz |
| `--light`, `--dark` | Sistem ayarı yerine açık ya da koyu temayı kullanır |

## Bilinmesi gerekenler

- **Uykuda dolan süre:** Bilgisayar uyanınca hemen kapanmaz, 60 saniyelik uyarı baştan başlar.
- **Pencereyi kapatmak:** Geri sayım sürerken program ne yapılacağını sorar. Windows'ta saatin yanındaki simgede çalışmayı sürdürebilir. Linux ve macOS'ta pencereyi küçültün.
- **Kaydedilmemiş belgeler:** Windows'ta program kapatmadan önce açık uygulamalara sorar; biri itiraz ederse bilgisayarı kapatmaz ve hangisi olduğunu gösterir. Kesin kapanması gerekiyorsa işlerinizi kaydedip **Zorla kapat**'ı açın. Linux, uygulamalara sormadan kapanır.
- **Kilitli ekran:** Windows'ta ekran kilitliyken de kapanır.
- **Birden çok kullanıcı:** Windows'ta başka bir kullanıcının oturumu açıksa, **Zorla kapat** seçili değilken kapatmaz.
- **Engellenmeyenler:** Kapağı kapatma, güç düğmesi, elle uyutma ve pilin bitmesi. Pilde çalışan bazı yeni Windows dizüstüleri de yine uyuyabilir.

## Test durumu

Sanal makinelerde, gerçek kapanma dahil denendi:

| Sistem | Arayüz | Uyku engeli | Gerçek kapanma |
|---|---|---|---|
| Windows Server 2022 ve 2025 (Windows 10/11 ailesi) | ✓ | ✓ | ✓ (ekran kilitliyken de) |
| ReactOS 0.4.15 (XP/2003 uyumlu) | ✓ | Sistem desteklemiyor | ✓ |
| Ubuntu 24.04 | ✓ | ✓ | ✓ |
| macOS 15 | ✓ | ✓ | ✓ |

Gerçek XP, Vista, 7 ve 8 ile fiziksel bilgisayarlarda henüz denenmedi. Sorun görürseniz [Issues](../../issues) bölümüne yazabilirsiniz.

## Derleme

FLTK kaynağı depoda olduğu için ayrıca indirilmez.

**Linux** (Debian/Ubuntu):

```bash
sudo apt install g++ cmake pkg-config libdbus-1-dev libx11-dev libxft-dev libxext-dev libxinerama-dev libxcursor-dev libxrender-dev libxfixes-dev
```

```bash
cmake -S . -B build && cmake --build build -j4 && ./build/countdown_test
```

**Windows** (Linux üzerinde çapraz derleme, `g++-mingw-w64-i686` gerekir):

```bash
cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=packaging/mingw-xp.cmake && cmake --build build-win -j4
```

```bash
tests/check_xp_imports.sh build-win/KapanmaZamanlayici.exe
```

İkinci komut, programın XP'de bulunmayan işlevleri kullanmadığını denetler.

Linux programı, derlendiği sistemden daha eski dağıtımlarda çalışmayabilir. `dist` içindeki sürüm bu yüzden Zig 0.13 ile `x86_64-linux-gnu.2.17` hedefine derlendi. Paketleri `packaging/make_linux.sh` üretir.

## Proje yapısı

| Yol | İçerik |
|---|---|
| `src/main.cpp`, `src/draw.h` | Arayüz ve çizim |
| `src/countdown.h` | Geri sayım mantığı, sistemden bağımsız |
| `src/platform_*` | Her sistemin kapatma ve uyku işlemleri |
| `tests/` | Sayaç testleri ve XP uyumluluk denetimi |
| `packaging/` | Simge, paketleme ve derleme ayarları |

## Lisans

Bu projenin kodu [MIT lisansı](LICENSE) ile dağıtılır.

Arayüz, [FLTK](https://www.fltk.org) 1.3.8 üzerine kuruludur. FLTK kendi lisansına tabidir (LGPL 2, statik bağlama istisnasıyla); kaynağı ve lisansı `third_party/fltk-1.3.8.tar.gz` içindedir.
