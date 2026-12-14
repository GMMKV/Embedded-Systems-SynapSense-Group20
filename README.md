# Embedded-Systems-SynapSense-Group20

## FSM (src/fsm.cpp)

### Tonic and clonic phases
For a generalized tonic-clonic seizure, movement is characterized by the body stiffening (tonic phase)
and then shaking (clonic phase). The tonic phase is short and the clonic phase is longer.
The FSM detects the tonic phase by looking for a small amount of fast shaking (tremors)
while the arm is otherwise still. The clonic phase has rhythmic movement that slows
down over time. We want to detect that slowdown so that we don't confuse a movement
indicative of a seizure with movement that isn't indicative of a seizure,
like washing your hands or brushing your teeth. We do this by keeping track
of the frequency of the first few rhythmic windows and the last few rhythmic windows,
and if the median frequency of the last few is significantly lower than the median frequency of the first few,
we can say that a slowdown has occurred.

### Slowdown tracking
During an episode, a RHYTHMIC_SLOW window (0.5-2.0 Hz) counts like a RHYTHMIC window
if the rhythm slowed down gradually (>= FOLLOW_RATIO of the last counted frequency),
so a seizure that slows won't be lost. Outside an episode (or after a sudden drop),
it counts as ACTIVE, so walking is ignored.

If the median frequency of the last TREND_WINDOWS rhythmic windows drops to
<= SLOWDOWN_RATIO of the first TREND_WINDOWS, SLOWDOWN_BONUS is added to the score once.
Clonic seizures slow from ~2-4 Hz to ~0.5-1.5 Hz; brushing teeth / waving stay steady.

### A slowdown is required for an alert
PRE_ALERT needs score >= ALERT_THRESHOLD as well as a detected slowdown.
Generalized tonic-clonic seizures slow down during the clonic phase;
steady rhythms (waving, brushing teeth) never trigger.

Note: Seizures that don't slow down won't be reported.

### Confidence
The confidence (0-100%) sent with the alert is made of four parts, each 0-100%,
added together with these weights (they add up to 1):

| Part | Weight | Meaning |
|---|---|---|
| Rhythm share | 0.30 | how much of the episode was rhythmic shaking |
| Clarity | 0.25 | how clean the rhythm was (average Per): Per 0.6 (the RHYTHMIC limit) = 0%, Per 1.0 = 100% |
| Slowdown | 0.30 | how much the rhythm slowed down: a 60% drop in frequency (e.g. 4 Hz -> 1.6 Hz) = 100% |
| Stiff phase | 0.15 | a stiff (tonic) phase came right before the shaking |

### Stiff count
In MONITORING, each STIFF window adds 1 to the stiff count (max 12), and each ACTIVE/STILL
window subtracts 1 instead of resetting it, because the change from stiff to shaking often
gives a window or two of ACTIVE that shouldn't erase it. INVALID changes nothing, so a sensor
glitch doesn't erase the count. If the count is >= 8 when the first RHYTHMIC window arrives,
the episode starts with +8.

In CANDIDATE, a STIFF window lowers the score like ACTIVE, so an accidental episode ends,
and keeps counting the stiffness, so the shaking that follows starts a fresh episode with
the stiff boost.

### Score cap
The score is capped at MAX_SCORE so a long steady rhythm (e.g. 2 min of brushing) doesn't
build up a huge score that takes ages to fall back to 0 afterwards.
