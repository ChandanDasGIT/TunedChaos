#include "wrapper/albumart/albumartprovider.h"

#include "wrapper/albumart/covercontroller.h"

#include "backend/library/metadata/metadata.h"
#include "backend/common/coverfetch.h"

#include <QGuiApplication>
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QPainter>
#include <QQuickItem>
#include <QQuickWindow>
#include <QUrl>

#include <cmath>
#include <future>
#include <tuple>

namespace {

// Corner radius as a fraction of the cover's side.
constexpr qreal CornerRadius = 0.04;

// Center-crops to a square, scales to fit `requested`, and rounds the corners
// (or cuts a circle), so QML can show it as a plain Image on any renderer.
QImage roundedSquare(const QImage &image, const QSize &requested, bool circle, bool sharp)
{
    const int side = qMin(image.width(), image.height());
    QImage square = image.copy((image.width() - side) / 2, (image.height() - side) / 2, side, side);
    if (requested.isValid() && (side > requested.width() || side > requested.height())) {
        const int target = qMin(requested.width(), requested.height());
        square = square.scaled(target, target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }

    if (sharp)
        return square;

    QImage rounded(square.size(), QImage::Format_ARGB32_Premultiplied);
    rounded.fill(Qt::transparent);
    QPainter painter(&rounded);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QBrush(square));
    const qreal radius = square.width() * (circle ? 0.5 : CornerRadius);
    painter.drawRoundedRect(QRectF(rounded.rect()), radius, radius);
    return rounded;
}

// A cover filling a space of this width / height, its bottom dissolving along a
// gentle wave: truly transparent, so whatever is behind it flows up into it.
QImage riverCover(const QImage &square, qreal aspect)
{
    const int side = square.width();
    const int width = aspect < 1 ? qMax(1, int(side * aspect)) : side;
    const int height = aspect < 1 ? side : qMax(1, int(side / aspect));
    QImage image = square.copy((side - width) / 2, (side - height) / 2, width, height)
                       .convertToFormat(QImage::Format_ARGB32_Premultiplied);

    const qreal fade = height * 0.26;
    const qreal wave = height * 0.035;
    const int first = qMax(0, height - int(fade + 2 * wave) - 1);
    for (int y = first; y < height; ++y) {
        auto *line = reinterpret_cast<uchar *>(image.scanLine(y));
        for (int x = 0; x < width; ++x) {
            const qreal along = qreal(x) / width;
            const qreal edge = height - wave * (1 + 0.7 * std::sin(along * 9.0) + 0.3 * std::sin(along * 19.0 + 1.0));
            const qreal t = qBound(0.0, (edge - y) / fade, 1.0);
            const qreal alpha = t * t * (3 - 2 * t);
            for (int byte = 0; byte < 4; ++byte)
                line[x * 4 + byte] = uchar(line[x * 4 + byte] * alpha);
        }
    }
    return image;
}


// "No cover": a 1x1 transparent image (a null image would make Qt log a warning).
QImage noCover()
{
    QImage image(1, 1, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    return image;
}

// The cover for an image://albumart id, as QML asked for it (on the queue's thread).
QImage loadCover(const QString &id, const QSize &requestedSize)
{
    // "?r=<n>" after the encoded path only makes QML ask again once a cover was found;
    // "round=1" there asks for a circle (artists).
    const bool circle = id.section(QLatin1Char('?'), 1).contains(QLatin1String("round=1"));
    // "square=1": no rounded corners (a cover reaching the screen's edges).
    const QString query = id.section(QLatin1Char('?'), 1);
    const bool sharp = query.contains(QLatin1String("square=1"));
    // "river=<width / height in thousandths>": see riverCover().
    const int river = query.section(QLatin1String("river="), 1).section(QLatin1Char('&'), 0, 0).toInt();
    // "player=1": the player's own covers (CoverFetch gets those larger)
    const bool player = query.contains(QLatin1String("player=1"));
    const QString path = QUrl::fromPercentEncoding(id.section(QLatin1Char('?'), 0, 0).toUtf8());

    QImage image;
    if (path.startsWith(QLatin1String("https://"))) {
        // YouTube thumbnail
        const HttpResponse response = CoverFetch::get(path.toStdString(), 15000, player);
        if (response.ok())
            image.loadFromData(reinterpret_cast<const uchar *>(response.body.data()), qsizetype(response.body.size()));
    } else {
        const std::vector<unsigned char> data = CoverController::coverBytes(path.toStdString()); // embedded or found
        if (!data.empty())
            image.loadFromData(data.data(), qsizetype(data.size()));
    }
    if (image.isNull()) {
        image = noCover();
    } else {
        image = roundedSquare(image, requestedSize, circle, sharp);
        if (river > 0)
            image = riverCover(image, river / 1000.0);
    }

    return image;
}

// An id or a picture's source with its percent-encoding undone, so both read alike.
QString plainKey(const QString &id)
{
    return QUrl::fromPercentEncoding(id.toUtf8());
}

// Where the pictures showing these covers are (GUI thread): the best place of
// each cover's pictures, on screen before off screen, then the highest.
std::vector<CoverQueue::Place> placesOf(const std::vector<std::string> &keys)
{
    std::vector<CoverQueue::Place> places(keys.size());
    QHash<QString, std::vector<size_t>> wanted;
    for (size_t i = 0; i < keys.size(); ++i)
        wanted[plainKey(QString::fromStdString(keys[i]))].push_back(i);

    for (QWindow *topLevel : QGuiApplication::topLevelWindows()) {
        auto *window = qobject_cast<QQuickWindow *>(topLevel);
        if (!window || !window->contentItem())
            continue;
        const QRectF windowRect(QPointF(0, 0), window->size());
        std::vector<QQuickItem *> stack{window->contentItem()};
        while (!stack.empty()) {
            QQuickItem *item = stack.back();
            stack.pop_back();
            const QList<QQuickItem *> children = item->childItems();
            stack.insert(stack.end(), children.begin(), children.end());
            if (!item->inherits("QQuickImageBase"))
                continue;
            const QUrl source = item->property("source").toUrl();
            if (source.scheme() != QLatin1String("image") || source.host() != QLatin1String("albumart"))
                continue;
            const auto it = wanted.constFind(
                plainKey(source.toString(QUrl::RemoveScheme | QUrl::RemoveAuthority | QUrl::FullyEncoded).mid(1)));
            if (it == wanted.constEnd())
                continue;

            const QRectF full = item->mapRectToScene(item->boundingRect());
            QRectF seen = full & windowRect;
            for (QQuickItem *parent = item->parentItem(); parent && !seen.isEmpty(); parent = parent->parentItem()) {
                if (parent->clip())
                    seen &= parent->mapRectToScene(parent->boundingRect());
            }
            CoverQueue::Place place;
            place.known = true;
            place.onScreen = window->isVisible() && item->isVisible() && !seen.isEmpty();
            place.top = full.top();
            place.left = full.left();
            for (const size_t i : *it) {
                const CoverQueue::Place &now = places[i];
                if (!now.known || std::make_tuple(!place.onScreen, place.top, place.left)
                                      < std::make_tuple(!now.onScreen, now.top, now.left))
                    places[i] = place;
            }
        }
    }
    return places;
}

class AlbumArtResponse : public QQuickImageResponse
{
public:
    QQuickTextureFactory *textureFactory() const override
    {
        QMutexLocker lock(&m_mutex);
        return QQuickTextureFactory::textureFactoryForImage(m_image);
    }

    void cancel() override
    {
        std::shared_ptr<CoverQueue> queue;
        uint64_t job;
        {
            QMutexLocker lock(&m_mutex);
            queue = m_queue.lock();
            job = m_job;
        }
        if (queue && job)
            queue->cancel(job);
    }

    void queued(const std::shared_ptr<CoverQueue> &queue, uint64_t job)
    {
        QMutexLocker lock(&m_mutex);
        m_queue = queue;
        m_job = job;
    }

    // Once, from any thread; Qt deletes the response after this.
    void deliver(const QImage &image)
    {
        {
            QMutexLocker lock(&m_mutex);
            m_image = image;
        }
        emit finished();
    }

private:
    mutable QMutex m_mutex;
    QImage m_image;
    std::weak_ptr<CoverQueue> m_queue;
    uint64_t m_job = 0;
};

} // namespace

AlbumArtProvider::AlbumArtProvider()
    : m_closing(std::make_shared<std::atomic<bool>>(false))
{
    // The queue asks the GUI thread where the pictures are, waiting until it
    // answers or the app closes.
    m_queue = std::make_shared<CoverQueue>([closing = m_closing](const std::vector<std::string> &keys) {
        auto answer = std::make_shared<std::promise<std::vector<CoverQueue::Place>>>();
        std::future<std::vector<CoverQueue::Place>> places = answer->get_future();
        QMetaObject::invokeMethod(qApp, [keys, answer] { answer->set_value(placesOf(keys)); }, Qt::QueuedConnection);
        while (places.wait_for(std::chrono::milliseconds(50)) != std::future_status::ready) {
            if (*closing)
                return std::vector<CoverQueue::Place>();
        }
        return places.get();
    });
}

AlbumArtProvider::~AlbumArtProvider()
{
    *m_closing = true;
    m_queue.reset();
}

QQuickImageResponse *AlbumArtProvider::requestImageResponse(const QString &id, const QSize &requestedSize)
{
    auto *response = new AlbumArtResponse;
    const bool player = id.section(QLatin1Char('?'), 1).contains(QLatin1String("player=1"));
    const uint64_t job = m_queue->add(
        id.toStdString(), player, [response, id, requestedSize] { response->deliver(loadCover(id, requestedSize)); },
        [response] { response->deliver(noCover()); });
    // (Qt deletes a response later on this thread, so it's still here even if
    // the job already ran.)
    response->queued(m_queue, job);
    return response;
}
