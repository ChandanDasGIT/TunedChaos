#pragma once

#include "backend/albumart/coverqueue.h"

#include <QQuickAsyncImageProvider>

#include <atomic>
#include <memory>

// Serves cover art to QML as image://albumart/<percent-encoded file path or
// https:// thumbnail URL (YouTube tracks)>; "player=1" in the query marks the
// player's own covers. Covers come back square with rounded corners. They load
// one at a time in CoverQueue's order, which it gets from where each cover's
// picture is in the window; a 1x1 transparent image means "no cover".
class AlbumArtProvider : public QQuickAsyncImageProvider
{
public:
    AlbumArtProvider();
    ~AlbumArtProvider() override;

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

private:
    std::shared_ptr<std::atomic<bool>> m_closing;
    std::shared_ptr<CoverQueue> m_queue; // (responses hold it weakly: they may outlive it)
};
