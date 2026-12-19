#pragma once

#include <vector>

namespace NavPick {

// The navigation bar button a finger let go at `x` lands on: the one whose
// centre (`centers`, along the bar) is nearest. -1 when there are none.
int nearestButton(double x, const std::vector<double> &centers);

// The button to press after a drag along the bar let go at `x`: the nearest
// one, unless that is the open one (`openIndex`, -1: none), which stays as it is (-1).
int buttonToOpen(double x, const std::vector<double> &centers, int openIndex);

} // namespace NavPick
