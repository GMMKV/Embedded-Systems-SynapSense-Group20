#include "fsm.h"

//All our constants for what each label is worth, timer counts, boosts, etc.
const int ALERT_THRESHOLD = 30;
const int MAX_SCORE = 40;
const int SCORE_PER_RHYTHMIC = 2;
const int SCORE_PER_STILL = -3;
const int SCORE_PER_ACTIVE = -1;
const int SCORE_PER_INVALID = 0;
const int STIFF_BOOST = 8;
const int STIFFS_NEEDED_FOR_BOOST = 8; //About 10s of tonic stiff windows right before the shaking
const int STIFF_COUNT_MAX = 12; //the count stops here, so it fades within ~12 windows
const int CANCEL_WINDOWS = 10;
const int COOLDOWN_WINDOWS = 50;
const float FOLLOW_RATIO = 0.7f; //a slow window may be at most 30% slower than the last counted one
const float SLOWDOWN_RATIO = 0.6f; //slowdown = recent median <= 60% of early median
const int SLOWDOWN_BONUS = 10; //added once per episode
const int TREND_WINDOWS = 5; //windows in each median

//Confidence (0-100%) sent with the alert. It is made of four parts, each 0-100%,
//added together with these weights (they add up to 1):
const float WEIGHT_RHYTHM_SHARE = 0.30f; //how much of the episode was rhythmic shaking
const float WEIGHT_CLARITY = 0.25f; //how clean the rhythm was (average Per)
const float WEIGHT_SLOWDOWN = 0.30f; //how much the rhythm slowed down
const float WEIGHT_STIFF = 0.15f; //a stiff (tonic) phase came right before the shaking
const float CLARITY_MIN_PER = 0.6f; //Per at the RHYTHMIC limit (PERIODICITY_MIN in labeler.cpp) = 0% clarity; Per 1.0 = 100%
const float FULL_SLOWDOWN_DROP = 0.6f; //a 60% drop in frequency (e.g. 4 Hz -> 1.6 Hz) = 100% slowdown

//For a generalized tonic-clonic seizure, movement is characterized by the body stiffening (tonic phase) 
//and then shaking (clonic phase). The tonic phase is short and the clonic phase is longer. 
//The FSM detects the tonic phase by looking for a small amount of fast shaking (tremors) 
//while the arm is otherwise still. The clonic phase has rhythmic movement that slows
//down over time. We want to detect that slowdown so that we don't confuse a movement
//indicative of a seizure with movement that isn't indicative of a seizure,
//like washing your hands or brushing your teeth. We do this by keeping track
//of the frequency of the first few rhythmic windows and the last few rhythmic windows,
//and if the median frequency of the last few is significantly lower than the median frequency of the first few,
//we can say that a slowdown has occurred.

//For slowdown tracking, during an episode, a RHYTHMIC_SLOW window (0.5-2.0 Hz) counts
//like a RHYTHMIC window if the rhythm slowed down gradually (>= FOLLOW_RATIO of the
//last counted frequency), so a seizure that slows won't be lost. Outside an
//episode, (or after a sudden drop), it counts as ACTIVE, so walking is ignored.
//If the median frequency of the last TREND_WINDOWS rhythmic
//windows drops to <= SLOWDOWN_RATIO of the first TREND_WINDOWS, add
//SLOWDOWN_BONUS to the score once. Clonic seizures slow from ~2-4 Hz to
//~0.5-1.5 Hz; brushing teeth / waving stay steady.

//A slowdown is required for an alert. PRE_ALERT needs score >= ALERT_THRESHOLD
//as well as a detected slowdown. Generalized tonic-clonic seizures slow down during the clonic phase;
//steady rhythms (waving, brushing teeth) never trigger.
//Note: Seizures that don't slow down won't be reported.

enum State { MONITORING, CANDIDATE, PRE_ALERT, ALERT, COOLDOWN };
static signed int score; //Threshold for sending an alert, and the current score.
//The score is increased by rhythmic windows, and decreased by still or active windows.
static unsigned int stiff_count; //The count of consecutive STIFF windows (tonic phase) before the shaking starts.
static int32_t cooldown_timer;
static int32_t cancel_timer;
static State current_state; //This keeps track of the FSM's current state.
static EventRecord current_record; //This is what the FSM reports back when an alert is sent.
//It contains the start time of the episode and the confidence (0-100%).

//Frequency history of the current episode (only rhythmic windows that counted)
static float early_freq[TREND_WINDOWS]; //first TREND_WINDOWS
static float recent_freq[TREND_WINDOWS]; //last TREND_WINDOWS (ring buffer)
static int early_n; //how many values are in early_freq
static int recent_n; //how many values are in recent_freq
static int recent_i; //where the next recent value goes
static float follow_freq; //frequency of the last counted rhythmic window
static bool slowdown_seen;

//Episode statistics for the confidence
static int episode_windows; //all windows of the episode (except INVALID)
static int rhythmic_windows; //windows that counted as rhythmic
static float per_sum; //sum of periodicity over the rhythmic windows
static float slowdown_drop; //how much the frequency dropped when the slowdown was detected (0-1)
static bool stiff_before; //the episode started with the stiff boost

static float median(const float* a, int n) {
  float s[TREND_WINDOWS];
  for (int i = 0; i < n; i++) {
    s[i] = a[i];
  }
  //insertion sort (n <= 5)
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
  episode_windows = 0;
  rhythmic_windows = 0;
  per_sum = 0.0f;
  slowdown_drop = 0.0f;
  stiff_before = false;
}

//Records one rhythmic window of the episode
static void episode_add(float freq, float periodicity) {
  episode_windows++;
  rhythmic_windows++;
  per_sum += periodicity;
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

//True once per episode, the first time the recent rhythm is clearly slower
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
  slowdown_drop = 1.0f - recent / early;
  Serial.print("[FSM] Slowdown detected: ");
  Serial.print(early, 2);
  Serial.print(" Hz -> ");
  Serial.print(recent, 2);
  Serial.println(" Hz");
  return true;
}

//Limits x to 0..1
static float clamp01(float x) {
  if (x < 0.0f) {
    return 0.0f;
  }
  if (x > 1.0f) {
    return 1.0f;
  }
  return x;
}

//Confidence of the current episode, 0-100%. Also prints how it was made up.
static float confidence_percent() {
  float rhythm_share = 0.0f;
  if (episode_windows > 0) {
    rhythm_share = (float)rhythmic_windows / episode_windows;
  }

  float clarity = 0.0f;
  if (rhythmic_windows > 0) {
    float avg_per = per_sum / rhythmic_windows;
    clarity = clamp01((avg_per - CLARITY_MIN_PER) / (1.0f - CLARITY_MIN_PER));
  }

  float slowdown = clamp01(slowdown_drop / FULL_SLOWDOWN_DROP);

  float stiff = 0.0f;
  if (stiff_before) {
    stiff = 1.0f;
  }

  float total = WEIGHT_RHYTHM_SHARE * rhythm_share + WEIGHT_CLARITY * clarity + WEIGHT_SLOWDOWN * slowdown + WEIGHT_STIFF * stiff;

  Serial.print("[FSM] Confidence ");
  Serial.print((int)(100.0f * total + 0.5f));
  Serial.print("%: rhythmic ");
  Serial.print((int)(100.0f * rhythm_share + 0.5f));
  Serial.print("%, clarity ");
  Serial.print((int)(100.0f * clarity + 0.5f));
  Serial.print("%, slowdown ");
  Serial.print((int)(100.0f * slowdown + 0.5f));
  Serial.print("%, stiff phase ");
  if (stiff_before) {
    Serial.println("yes");
  }
  else {
    Serial.println("no");
  }
  return 100.0f * total;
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
  //A slow rhythm only counts while following an episode that slowed gradually
  Label label = summary.label;
  if (label == RHYTHMIC_SLOW) {
    bool following = current_state == CANDIDATE && summary.domFreqHz >= FOLLOW_RATIO * follow_freq;
    if (following) {
      label = RHYTHMIC;
    }
    else {
      label = ACTIVE;
    }
  }

  switch (current_state) {
    case MONITORING:
      if (label == RHYTHMIC) {
        score = SCORE_PER_RHYTHMIC;
        current_record.start_time_ms = now_ms;
        episode_reset();
        episode_add(summary.domFreqHz, summary.periodicity);
        if (stiff_count >= STIFFS_NEEDED_FOR_BOOST) {
          score += STIFF_BOOST;
          stiff_before = true;
          Serial.print("[FSM] Stiff phase before shaking -> +");
          Serial.println(STIFF_BOOST);
        }
        stiff_count = 0;
        current_state = CANDIDATE;
      }
      else if (label == STIFF) {
        if (stiff_count < STIFF_COUNT_MAX) {
          stiff_count += 1;
        }
      }
      else if (label == ACTIVE || label == STILL) {
        //Count down instead of resetting: the change from stiff to shaking
        //often gives a window or two of ACTIVE that shouldn't erase it.
        if (stiff_count > 0) {
          stiff_count -= 1;
        }
      }
      //INVALID: change nothing, so a sensor glitch doesn't erase the count
      break;

    case CANDIDATE:
      if (label == RHYTHMIC) {
        score += SCORE_PER_RHYTHMIC;
        episode_add(summary.domFreqHz, summary.periodicity);
        if (slowdown_detected()) {
          score += SLOWDOWN_BONUS;
        }
      }
      else if (label == ACTIVE) {
        score += SCORE_PER_ACTIVE;
        episode_windows++;
      }
      else if (label == STILL) {
        score += SCORE_PER_STILL;
        episode_windows++;
      }
      else if (label == STIFF) {
        //A stiff arm isn't shaking: lower the score like ACTIVE, so an
        //accidental episode ends. Keep counting the stiffness, so the
        //shaking that follows starts a fresh episode with the stiff boost.
        score += SCORE_PER_ACTIVE;
        episode_windows++;
        if (stiff_count < STIFF_COUNT_MAX) {
          stiff_count += 1;
        }
      }

      //Cap the score, so a long steady rhythm (e.g. 2 min of brushing) doesn't
      //build up a huge score that takes ages to fall back to 0 afterwards.
      if (score > MAX_SCORE) {
        score = MAX_SCORE;
      }

      if (score >= ALERT_THRESHOLD && slowdown_seen) {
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
        current_record.confidence = confidence_percent();
        return EVT_SEND_ALERT;
      }
      cancel_timer -= 1;
      break;

    case ALERT:
      cooldown_timer = COOLDOWN_WINDOWS;
      current_state = COOLDOWN;
      break;

    case COOLDOWN:
      //Serial.println(cooldown_timer);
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
