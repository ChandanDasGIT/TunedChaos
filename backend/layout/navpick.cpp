#include "navpick.h"

#include <cmath>

namespace NavPick {

int nearestButton(double x, const std::vector<double> &centers)
{
    int best = -1;
    double bestDistance = 0;
    for (int i = 0; i < int(centers.size()); ++i) {
        const double distance = std::abs(centers[i] - x);
        if (best < 0 || distance < bestDistance) {
            best = i;
            bestDistance = distance;
        }
    }
    return best;
}

int buttonToOpen(double x, const std::vector<double> &centers, int openIndex)
{
    const int nearest = nearestButton(x, centers);
    return nearest == openIndex ? -1 : nearest;
}

} // namespace NavPick
