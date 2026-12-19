#include "layoutWrap.h"

#include "backend/layout/navpick.h"

int layoutWrap::buttonToOpen(qreal x, const QVariantList &centers, int openIndex) const
{
    std::vector<double> points;
    points.reserve(centers.size());
    for (const QVariant &center : centers)
        points.push_back(center.toDouble());
    return NavPick::buttonToOpen(x, points, openIndex);
}
