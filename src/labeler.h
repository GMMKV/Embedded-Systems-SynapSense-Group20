#pragma once
#include "feature_types.h"    // Features
#include "window_summary.h"   // Label

// Label one window from its features. Never returns STIFF (rule not defined yet).
Label label_window(const Features& f);
