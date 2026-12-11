#pragma once

// RHYTHMIC_SLOW: strong, rhythmic movement at 0.5-1.8 Hz (below the seizure band).
// It only counts toward a seizure when it continues an episode that slowed down
// gradually (decided in fsm.cpp); on its own (e.g. walking) it's treated as ACTIVE.
enum Label { STILL, STIFF, ACTIVE, RHYTHMIC, INVALID, RHYTHMIC_SLOW };

struct WindowSummary {
  Label label; //Should I do labelling?
  float domFreqHz;
  float energy;
  float periodicity;
  bool  fault;
};