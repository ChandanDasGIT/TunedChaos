#pragma once

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// The navigation bar's choices, for frontend/layout (`LayoutWrap` singleton).
class layoutWrap : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(LayoutWrap)
    QML_SINGLETON

public:
    using QObject::QObject;

    // The button to press after a drag along the bar let go at `x` (index into
    // `centers`), -1: none (also when it is the open one, `openIndex`).
    Q_INVOKABLE int buttonToOpen(qreal x, const QVariantList &centers, int openIndex) const;
};
