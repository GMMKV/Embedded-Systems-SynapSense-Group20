#pragma once

//RHYTHMIC_SLOW means a strong, rhythmic movement at 0.5-2.0 Hz (below the seizure band).
//Only counts toward a seizure when it continues an episode that slowed down
//gradually (decided in fsm.cpp); on its own (e.g. walking) it's treated as ACTIVE.
enum Label { STILL, STIFF, ACTIVE, RHYTHMIC, INVALID, RHYTHMIC_SLOW };

struct WindowSummary {
  Label label;
  float domFreqHz;
  float energy;
  float periodicity;
  bool fault;
};
