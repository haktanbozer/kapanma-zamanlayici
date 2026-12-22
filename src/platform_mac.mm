#include "platform.h"
#include <FL/Fl.H>
#include <FL/Fl_Window.H>
#include <FL/x.H>
#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#include <mach/mach_time.h>

static id<NSObject> activity = nil;

namespace platform {
void init() {}
float uiScale() { return 1.0f; }                // Retina ölçeğini macOS yapar
bool acquireSingleInstance() { return true; }   // .app paketini macOS tek kopya açar

int64_t monotonicMs() {
    static mach_timebase_info_data_t tb;
    if (!tb.denom) mach_timebase_info(&tb);
    return (int64_t)((double)mach_continuous_time() * tb.numer / tb.denom / 1e6);
}

Ability canShutdown() { return Yes; }
bool supportsForce() { return false; }

bool shutdownNow(bool, std::string& error) {
    // Apple QA1134: loginwindow'a kapatma olayı. Uygulamalar belgelerini kaydetmeyi sorabilir.
    ProcessSerialNumber psn = {0, kSystemProcess};
    AEDesc target = {typeNull, NULL};
    AppleEvent event = {typeNull, NULL}, reply = {typeNull, NULL};
    OSStatus st = AECreateDesc(typeProcessSerialNumber, &psn, sizeof psn, &target);
    if (st == noErr) st = AECreateAppleEvent(kCoreEventClass, kAEShutDown, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
    if (st == noErr) st = AESendMessage(&event, &reply, kAENoReply, kAEDefaultTimeout);
    AEDisposeDesc(&target);
    AEDisposeDesc(&event);
    AEDisposeDesc(&reply);
    if (st == noErr) return true;
    error = "macOS hata kodu: " + std::to_string((int)st);
    if (st == errAEEventNotPermitted)
        error += "\nSistem Ayarları > Gizlilik ve Güvenlik > Otomasyon bölümünden izin verin.";
    return false;
}

bool keepAwake(bool system, bool display) {
    if (activity) {
        [[NSProcessInfo processInfo] endActivity:activity];
        [activity release];
        activity = nil;
    }
    if (!system && !display) return true;
    // App Nap'in sayacı yavaşlatmasını ve boşta uykuyu önler.
    NSActivityOptions opt = NSActivityUserInitiated;
    if (display) opt |= NSActivityIdleDisplaySleepDisabled;
    activity = [[[NSProcessInfo processInfo] beginActivityWithOptions:opt reason:@"Kapanma Zamanlayıcı açık"] retain];
    return activity != nil;
}

bool prefersDark() {
    return [[[NSUserDefaults standardUserDefaults] stringForKey:@"AppleInterfaceStyle"] isEqualToString:@"Dark"];
}
void styleWindow(Fl_Window*, bool) {}
bool showOtherInstance() { return false; }
bool hasTray() { return false; }
void trayInit(const char*, void (*)(), void (*)()) {}
void trayText(const char*) {}
void trayRemove() {}

void setIcon(Fl_Window*) {}

void setOnTop(Fl_Window* w, bool on) {
    if (!w->shown()) return;
    [(NSWindow*)fl_xid(w) setLevel:on ? NSFloatingWindowLevel : NSNormalWindowLevel];
    if (on) [NSApp activateIgnoringOtherApps:YES];
}
}
