#include "fsm.h"
const int ALERT_THRESHOLD = 30;
const int MAX_SCORE = 40;
const int SCORE_PER_RHYTHMIC = 2;
const int SCORE_PER_STILL = -3;
const int SCORE_PER_ACTIVE = -1;
const int SCORE_PER_INVALID = 0;
const int STIFF_BOOST = 8;
const int STIFFS_NEEDED_FOR_BOOST = 8;
const int CANCEL_WINDOWS = 10;
const int COOLDOWN_WINDOWS = 50;

// Slowdown tracking:
//   true  = (a) follow: during an episode, a RHYTHMIC_SLOW window (0.5-1.8 Hz) counts
//           like RHYTHMIC if the rhythm slowed down gradually (>= FOLLOW_RATIO of the
//           last counted frequency), so a seizure that slows isn't lost;
//           (b) boost: if the median frequency of the last TREND_WINDOWS rhythmic
//           windows drops to <= SLOWDOWN_RATIO of the first TREND_WINDOWS, add
//           SLOWDOWN_BONUS to the score once. Clonic seizures slow from ~2-4 Hz to
//           ~0.5-1.5 Hz; brushing teeth / waving stay steady.
//   false = off: RHYTHMIC_SLOW is treated as ACTIVE everywhere (earlier behaviour).
const bool  SLOWDOWN_TRACKING = true;
const float FOLLOW_RATIO   = 0.7f;  // a slow window may be at most 30% slower than the last counted one
const float SLOWDOWN_RATIO = 0.6f;  // slowdown = recent median <= 60% of early median
const int   SLOWDOWN_BONUS = 10;    // added once per episode
const int   TREND_WINDOWS  = 5;     // windows in each median

// Require slowdown:
//   true  = PRE_ALERT needs score >= ALERT_THRESHOLD AND a detected slowdown.
//           Generalized tonic-clonic seizures slow down during the clonic phase;
//           steady rhythms (waving, brushing teeth) never trigger.
//           Note: a seizure that does NOT slow down is never reported.
//   false = score >= ALERT_THRESHOLD alone is enough (slowdown only adds the bonus).
//   Needs SLOWDOWN_TRACKING = true (otherwise slowdowns are never detected).
const bool  REQUIRE_SLOWDOWN = true;

enum State { MONITORING, CANDIDATE, PRE_ALERT, ALERT, COOLDOWN };
static signed int score;
static unsigned int stiff_count;
static int32_t cooldown_timer;
static int32_t cancel_timer;
static State current_state;
static EventRecord current_record;

// Frequency history of the current episode (only rhythmic windows that counted)
static float early_freq[TREND_WINDOWS];    // first TREND_WINDOWS
static float recent_freq[TREND_WINDOWS];   // last TREND_WINDOWS (ring buffer)
static int   early_n;                      // how many values are in early_freq
static int   recent_n;                     // how many values are in recent_freq
static int   recent_i;                     // where the next recent value goes
static float follow_freq;                  // frequency of the last counted rhythmic window
static bool  slowdown_seen;

static float median(const float* a, int n) {
    float s[TREND_WINDOWS];
    for (int i = 0; i < n; i++) {
        s[i] = a[i];
    }
    // insertion sort (n <= 5)
    for (int i = 1; i < n; i++) {
        for (int j = i; j > 0 && s[j] < s[j - 1]; j--) {
            float t = s[j];
            s[j] = s[j - 1];
            s[j - 1] = t;
        }
    }
    if (n % 2 == 1) {
        return s[n / 2];
    }
    else {
        return 0.5f * (s[n / 2 - 1] + s[n / 2]);
    }
}

static void episode_reset() {
    early_n = 0;
    recent_n = 0;
    recent_i = 0;
    follow_freq = 0.0f;
    slowdown_seen = false;
}

static void episode_add(float freq) {
    if (early_n < TREND_WINDOWS) {
        early_freq[early_n] = freq;
        early_n++;
    }
    recent_freq[recent_i] = freq;
    recent_i = (recent_i + 1) % TREND_WINDOWS;
    if (recent_n < TREND_WINDOWS) {
        recent_n++;
    }
    follow_freq = freq;
}

// True once per episode, the first time the recent rhythm is clearly slower
static bool slowdown_detected() {
    if (slowdown_seen || early_n < TREND_WINDOWS || recent_n < TREND_WINDOWS) {
        return false;
    }
    float early = median(early_freq, early_n);
    float recent = median(recent_freq, recent_n);
    if (recent > SLOWDOWN_RATIO * early) {
        return false;
    }
    slowdown_seen = true;
    Serial.print("[FSM] Slowdown detected: ");
    Serial.print(early, 2);
    Serial.print(" Hz -> ");
    Serial.print(recent, 2);
    Serial.println(" Hz");
    return true;
}

void fsm_init(bool reset_reason) {
    score = 0;
    stiff_count = 0;
    cooldown_timer = COOLDOWN_WINDOWS;
    cancel_timer = CANCEL_WINDOWS;
    if (reset_reason) {
        current_state = State::COOLDOWN;
    }
    else {
        current_state = State::MONITORING;
    }
    episode_reset();
}

EventRecord fsm_last_event_record() {
    return current_record;
}

FSMEvent fsm_update(const WindowSummary& summary, bool button_pressed, uint32_t now_ms) {
    // A slow rhythm only counts while following an episode that slowed gradually
    Label label = summary.label;
    if (label == RHYTHMIC_SLOW) {
        if (SLOWDOWN_TRACKING) {
            bool following = current_state == CANDIDATE &&
                             summary.domFreqHz >= FOLLOW_RATIO * follow_freq;
            if (following) {
                label = RHYTHMIC;
            }
            else {
                label = ACTIVE;
            }
        }
        else {
            label = ACTIVE;
        }
    }

    switch (current_state) {
        case MONITORING:
            if (label == RHYTHMIC) {
                score = SCORE_PER_RHYTHMIC;
                if (stiff_count >= STIFFS_NEEDED_FOR_BOOST) {
                    score += STIFF_BOOST;
                }
                stiff_count = 0;
                current_record.start_time_ms = now_ms;
                episode_reset();
                episode_add(summary.domFreqHz);
                current_state = CANDIDATE;
            }
            else if (label == STIFF) {
                stiff_count += 1;
            }
            else if (label == ACTIVE || label == STILL) {
                stiff_count = 0;
            }
            // INVALID: change nothing, so a sensor glitch doesn't erase the count
            break;

        case CANDIDATE:
            if (label == RHYTHMIC) {
                score += SCORE_PER_RHYTHMIC;
                if (SLOWDOWN_TRACKING) {
                    episode_add(summary.domFreqHz);
                    if (slowdown_detected()) {
                        score += SLOWDOWN_BONUS;
                    }
                }
            }
            else if (label == ACTIVE) {
                score += SCORE_PER_ACTIVE;
            }
            else if (label == STILL) {
                score += SCORE_PER_STILL;
            }

            // Cap the score, so a long steady rhythm (e.g. 2 min of brushing) doesn't
            // build up a huge score that takes ages to fall back to 0 afterwards.
            if (score > MAX_SCORE) {
                score = MAX_SCORE;
            }

            bool slowdown_ok;
            if (REQUIRE_SLOWDOWN) {
                slowdown_ok = slowdown_seen;
            }
            else {
                slowdown_ok = true;
            }

            if (score >= ALERT_THRESHOLD && slowdown_ok) {
                cancel_timer = CANCEL_WINDOWS;
                current_state = PRE_ALERT;
                return EVT_PRE_ALERT;
            }
            else if (score <= 0) {
                current_state = MONITORING;
            }
            break;

        case PRE_ALERT:
            if (button_pressed) {
                cooldown_timer = COOLDOWN_WINDOWS;
                current_state = COOLDOWN;
                return EVT_CANCELLED;
            }
            else if (cancel_timer <= 0) {
                current_state = ALERT;
                current_record.confidence = score;
                return EVT_SEND_ALERT;
            }
            cancel_timer -= 1;
            break;

        case ALERT:
            cooldown_timer = COOLDOWN_WINDOWS;
            current_state = COOLDOWN;
            break;

        case COOLDOWN:
            // Serial.println(cooldown_timer);
            if (cooldown_timer <= 0) {
                current_state = MONITORING;
                return EVT_COOLDOWN_DONE;
            }
            cooldown_timer -= 1;
            score = 0;
            stiff_count = 0;
            break;

        default:
            break;
    }
    return EVT_NONE;
}
