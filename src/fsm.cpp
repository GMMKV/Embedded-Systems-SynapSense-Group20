#include "fsm.h"
const int ALERT_THRESHOLD = 30;
const int MAX_SCORE = 40;
const int SCORE_PER_RHYTHMIC = 2;
const int SCORE_PER_STILL = -3;
const int SCORE_PER_ACTIVE = -1;
const int SCORE_PER_INVALID = 0;
const int STIFF_BOOST = 8;
const int STIFFS_NEEDED_FOR_BOOST = 8;
const int CANCEL_WINDOW_SECONDS = 10;
const int COOLDOWN_SECONDS = 30;

enum State { MONITORING, CANDIDATE, PRE_ALERT, ALERT, COOLDOWN };
static signed int score;
static unsigned int stiff_count;
static int32_t cooldown_timer;
static int32_t cancel_timer;
static State current_state;
static EventRecord current_record;

void fsm_init() {
    score = 0;
    stiff_count = 0;
    cooldown_timer = COOLDOWN_SECONDS;
    cancel_timer = CANCEL_WINDOW_SECONDS;
    current_state = State::MONITORING;
}

EventRecord fsm_last_event_record() {
    return current_record;
}

FSMEvent fsm_update(const WindowSummary& summary, bool button_pressed, uint32_t now_ms) {
    switch(current_state) {
        case MONITORING:
            if (summary.label == RHYTHMIC) {
                score = SCORE_PER_RHYTHMIC;
                if (stiff_count >= STIFFS_NEEDED_FOR_BOOST) {
                    score += STIFF_BOOST;
                }
                stiff_count = 0;
                current_record.start_time_ms = now_ms; 
                current_state = CANDIDATE;
            }
            else if (summary.label == STIFF) {
                stiff_count += 1;
            }
            else if (summary.label == ACTIVE || summary.label == STILL) {
                stiff_count = 0;
            }
            // INVALID: change nothing, so a sensor glitch doesn't erase the count
            break;
        case CANDIDATE:
            if (summary.label == RHYTHMIC) {
                score+=SCORE_PER_RHYTHMIC;
            }
            else if (summary.label == ACTIVE) {
                score+=SCORE_PER_ACTIVE;
            }
            else if (summary.label == STILL) {
                score+=SCORE_PER_STILL;
            }
            if (score >= ALERT_THRESHOLD) {
                cancel_timer = CANCEL_WINDOW_SECONDS;
                current_state = PRE_ALERT;
                return EVT_PRE_ALERT;
            }
            else if (score <= 0) {
                current_state = MONITORING;
            }
            break;
        case PRE_ALERT:
            if (cancel_timer <= 0) {
                current_state = ALERT;
                current_record.confidence = score;
                return EVT_SEND_ALERT;
            }
            else if (button_pressed) {
                cooldown_timer = COOLDOWN_SECONDS;
                current_state = COOLDOWN;
                return EVT_CANCELLED;
            }
            cancel_timer-=1;
            break;
        case ALERT:
            current_state = COOLDOWN;
            break;
        case COOLDOWN:
            cooldown_timer = COOLDOWN_SECONDS;
            if (cooldown_timer <= 0) {
                current_state = MONITORING;
            }
            cooldown_timer-=1;
            score = 0;
            stiff_count = 0;
            break;
        default:
            break;
    }
    return EVT_NONE;
}