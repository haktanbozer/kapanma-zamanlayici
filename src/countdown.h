// Geri sayım mantığı. Arayüzden ve işletim sisteminden bağımsızdır; saat dışarıdan verilir.
#ifndef COUNTDOWN_H
#define COUNTDOWN_H
#include <stdint.h>

struct Now {
    int64_t mono;  // geriye gitmeyen saat, uykuda geçen süreyi de sayar (ms)
    int64_t wall;  // 1970'ten beri geçen süre (ms)
};

class Countdown {
public:
    enum State { Idle, Running, Warning, Fired };
    static const int64_t kWarnMs = 60 * 1000;  // son uyarı süresi
    static const int64_t kGapMs = 5 * 1000;    // bundan uzun boşluk: uyku ya da saat değişikliği

    Countdown() : state_(Idle), wallMode_(false), target_(0), lastMono_(0) {}

    void startAfter(int64_t durationMs, Now now) { begin(false, now.mono + durationMs, now); }
    void startAt(int64_t wallTargetMs, Now now) { begin(true, wallTargetMs, now); }
    void cancel() { state_ = Idle; }

    // Geri sayımı uzatır; uyarı ekranındaysa normal geri sayıma döner.
    void postpone(int64_t ms) {
        if (state_ != Running && state_ != Warning) return;
        target_ += ms;
        state_ = Running;
    }

    // Düzenli çağrılır. Fired yalnızca tam bir uyarı süresinden sonra döner.
    State tick(Now now) {
        const bool gap = now.mono - lastMono_ > kGapMs;
        lastMono_ = now.mono;
        if (state_ == Running) {
            const int64_t left = remaining(now);
            if (left <= kWarnMs) {
                // Süre uykudayken dolduysa hemen kapatma, uyarıyı baştan ver.
                wallMode_ = false;
                target_ = now.mono + (left < kWarnMs - kGapMs ? kWarnMs : left);
                state_ = Warning;
            }
        } else if (state_ == Warning) {
            if (gap) target_ = now.mono + kWarnMs;
            else if (remaining(now) <= 0) state_ = Fired;
        }
        return state_;
    }

    int64_t remaining(Now now) const {
        if (state_ == Idle || state_ == Fired) return 0;
        return target_ - (wallMode_ ? now.wall : now.mono);
    }
    int64_t wallDeadline(Now now) const { return now.wall + remaining(now); }
    State state() const { return state_; }

private:
    void begin(bool wallMode, int64_t target, Now now) {
        wallMode_ = wallMode;
        target_ = target;
        lastMono_ = now.mono;
        state_ = Running;
    }
    State state_;
    bool wallMode_;
    int64_t target_;
    int64_t lastMono_;
};
#endif
