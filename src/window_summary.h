#pragma once

enum Label { STILL, STIFF, ACTIVE, RHYTHMIC, INVALID };

struct WindowSummary {
  Label label; //Should I do labelling?
  float domFreqHz;
  float energy;
  float periodicity;
  bool  fault;
};