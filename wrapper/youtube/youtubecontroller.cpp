#include "wrapper/youtube/youtubecontroller.h"

#include "wrapper/files/files.h"
#include "backend/library/track/track.h"
#include "backend/youtube/linklibrary/linklibrary.h"
#include "backend/youtube/streamresolver/streamresolver.h"
#include "backend/youtube/ytdlp/ytdlp.h"
#include "backend/youtube/ytmatcher/ytmatcher.h"
#include "backend/youtube/ytmusicclient/ytmusicclient.h"
#include "wrapper/playlist/playlistcontroller.h"
#include "wrapper/settings/settingscontroller.h"
#include "wrapper/youtube/ytdlpmanager.h"
#include "wrapper/youtube/ytmetadatacontroller.h"

#include <QColor>
#include <QJSEngine>
#include <QStandardPaths>

namespace {

QVariantMap toVariant(const YtSong &song)
{
    QStringList artists;
    for (const std::string &artist : song.artists)
        artists << QString::fromStdString(artist);
    return {
        {QStringLiteral("videoId"), QString::fromStdString(song.videoId)},
        {QStringLiteral("title"), QString::fromStdString(song.title)},
        {QStringLiteral("artists"), artists.join(QStringLiteral(", "))},
        {QStringLiteral("album"), QString::fromStdString(song.album)},
        {QStringLiteral("duration"), qint64(song.durationMs)},
        {QStringLiteral("thumbnail"), QString::fromStdString(song.thumbnailUrl)},
    };
}

QVariantList toVariantList(const std::vector<YtSong> &songs)
{
    QVariantList list;
    for (const YtSong &song : songs)
        list.append(toVariant(song));
    return list;
}

YtSong fromVariant(const QVariantMap &map)
{
    YtSong song;
    song.videoId = map.value(QStringLiteral("videoId")).toString().toStdString();
    song.title = map.value(QStringLiteral("title")).toString().toStdString();
    for (const QString &artist : map.value(QStringLiteral("artists")).toString().split(QStringLiteral(", "), Qt::SkipEmptyParts))
        song.artists.push_back(artist.toStdString());
    song.album = map.value(QStringLiteral("album")).toString().toStdString();
    song.durationMs = map.value(QStringLiteral("duration")).toLongLong();
    song.thumbnailUrl = map.value(QStringLiteral("thumbnail")).toString().toStdString();
    return song;
}

::Track trackFromMap(const QVariantMap &map)
{
    ::Track track;
    track.videoId = map.value(QStringLiteral("videoId")).toString().toStdString();
    track.path = StreamResolver::pathFor(track.videoId);
    track.title = map.value(QStringLiteral("title")).toString().toStdString();
    track.artist = map.value(QStringLiteral("artists")).toString().toStdString();
    track.album = map.value(QStringLiteral("album")).toString().toStdString();
    track.durationMs = map.value(QStringLiteral("duration")).toLongLong();
    track.thumbnailUrl = map.value(QStringLiteral("thumbnail")).toString().toStdString();
    return track;
}

QVariantList toCards(const std::vector<YtCollection> &items)
{
    QVariantList list;
    for (const YtCollection &item : items) {
        list.append(QVariantMap{
            {QStringLiteral("browseId"), QString::fromStdString(item.browseId)},
            {QStringLiteral("title"), QString::fromStdString(item.title)},
            {QStringLiteral("subtitle"), QString::fromStdString(item.subtitle)},
            {QStringLiteral("thumbnail"), QString::fromStdString(item.thumbnailUrl)},
        });
    }
    return list;
}

QVariantList toShelves(const std::vector<YtShelf> &shelves)
{
    QVariantList list;
    for (const YtShelf &shelf : shelves) {
        list.append(QVariantMap{
            {QStringLiteral("title"), QString::fromStdString(shelf.title)},
            {QStringLiteral("items"), toCards(shelf.items)},
            {QStringLiteral("songs"), toVariantList(shelf.songs)},
        });
    }
    return list;
}

QString errorText(const char *what)
{
    return QObject::tr("Couldn't reach YouTube Music (%1). Check your connection.").arg(QLatin1String(what));
}

} // namespace

YouTubeController::YouTubeController(PlaylistController *playlist, SettingsController *settings, QObject *parent)
    : QObject(parent)
    , m_playlist(playlist)
    , m_settings(settings)
    , m_ytDlp(new YtDlpManager(this))
{
    Q_ASSERT(!s_instance);
    s_instance = this;
    m_pool.setMaxThreadCount(3);

    const QString dir = Files::dataDir();
    m_links = std::make_unique<LinkLibrary>((dir + QStringLiteral("/savedlinks.tsv")).toStdString(),
                                            (dir + QStringLiteral("/savedplaylists.tsv")).toStdString());
    m_links->load();

    connect(m_playlist, &PlaylistController::moreWanted, this, &YouTubeController::fetchMore);
    connect(m_settings, &SettingsController::ytCookiesBrowserChanged, this, [this] {
        m_librarySongs.clear();
        m_libraryError.clear();
        emit libraryChanged();
        emit signedInChanged();
    });

    // The newest yt-dlp there is, kept up to date
    connect(m_ytDlp, &YtDlpManager::changed, this, &YouTubeController::availabilityChanged);
    m_ytDlp->start();
}

bool YouTubeController::available() const { return m_ytDlp->available(); }
QString YouTubeController::ytDlpVersion() const { return m_ytDlp->version(); }
QString YouTubeController::ytDlpSource() const { return m_ytDlp->source(); }
QString YouTubeController::ytDlpStatus() const { return m_ytDlp->status(); }
bool YouTubeController::ytDlpBusy() const { return m_ytDlp->busy(); }
bool YouTubeController::ytDlpCanUpdate() const { return YtDlpManager::canUpdate(); }

void YouTubeController::updateYtDlp()
{
    m_ytDlp->checkForUpdate();
}

::Track YouTubeController::trackFromSong(const QVariantMap &song)
{
    return trackFromMap(song);
}

YouTubeController::~YouTubeController()
{
    m_pool.waitForDone(); // no task may post to a destroyed object
    s_instance = nullptr;
}

YouTubeController *YouTubeController::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

// Runs `work` on the pool and hands its result to `done` on the GUI thread.
template<typename Work, typename Done>
void YouTubeController::runAsync(Work work, Done done)
{
    m_pool.start([this, work = std::move(work), done = std::move(done)]() mutable {
        auto result = work();
        QMetaObject::invokeMethod(this, [done = std::move(done), result = std::move(result)]() mutable {
            done(result);
        }, Qt::QueuedConnection);
    });
}

bool YouTubeController::signedIn() const
{
    return !m_settings->ytCookiesBrowser().isEmpty();
}

QVariantList YouTubeController::savedSongs() const
{
    return toVariantList(m_links->songs());
}

QVariantList YouTubeController::savedPlaylists() const
{
    QVariantList list;
    for (const LinkLibrary::Playlist &p : m_links->playlists()) {
        list.append(QVariantMap{
            {QStringLiteral("id"), QString::fromStdString(p.id)},
            {QStringLiteral("title"), QString::fromStdString(p.title)},
            {QStringLiteral("count"), int(p.songs.size())},
            {QStringLiteral("thumbnail"), QString::fromStdString(p.thumbnailUrl)},
        });
    }
    return list;
}

QString YouTubeController::savedOpenId() const
{
    const LinkLibrary::Playlist *p = m_links->findPlaylist(m_savedOpenId.toStdString());
    return p ? QString::fromStdString(p->id) : QString();
}

QString YouTubeController::savedOpenTitle() const
{
    const LinkLibrary::Playlist *p = m_links->findPlaylist(m_savedOpenId.toStdString());
    return p ? QString::fromStdString(p->title) : QString();
}

QVariantList YouTubeController::savedOpenSongs() const
{
    const LinkLibrary::Playlist *p = m_links->findPlaylist(m_savedOpenId.toStdString());
    return p ? toVariantList(p->songs) : QVariantList();
}

void YouTubeController::search(const QString &query, const QString &kind)
{
    const QString q = query.trimmed();
    const int generation = ++m_searchGeneration;
    m_searchKind = kind == QLatin1String("albums") || kind == QLatin1String("artists") ? kind : QStringLiteral("songs");
    m_searchError.clear();
    m_searchResults.clear();
    m_searchCards.clear();
    if (q.isEmpty()) {
        m_searching = false;
        emit searchChanged();
        return;
    }
    m_searching = true;
    emit searchChanged();

    if (m_searchKind != QLatin1String("songs")) {
        const bool artists = m_searchKind == QLatin1String("artists");
        runAsync([q, artists] { return YtMusicClient::searchCollections(q.toStdString(), artists); },
                 [this, generation](const std::optional<std::vector<YtCollection>> &cards) {
                     if (generation != m_searchGeneration)
                         return;
                     m_searching = false;
                     m_searchCards = cards ? toCards(*cards) : QVariantList();
                     m_searchError = cards ? QString() : errorText("search");
                     emit searchChanged();
                 });
        return;
    }
    runAsync([q] { return YtMusicClient::searchSongs(q.toStdString()); },
             [this, generation](const std::optional<std::vector<YtSong>> &songs) {
                 if (generation != m_searchGeneration)
                     return; // a newer search is running
                 m_searching = false;
                 m_searchResults = songs ? toVariantList(*songs) : QVariantList();
                 m_searchError = songs ? QString() : errorText("search");
                 emit searchChanged();
             });
}

void YouTubeController::loadHome()
{
    const int generation = ++m_homeGeneration;
    m_homeLoading = true;
    m_homeError.clear();
    emit homeChanged();

    runAsync([] { return YtMusicClient::home(); },
             [this, generation](const std::optional<std::vector<YtShelf>> &shelves) {
                 if (generation != m_homeGeneration)
                     return;
                 m_homeLoading = false;
                 m_homeShelves = shelves ? toShelves(*shelves) : QVariantList();
                 m_homeError = shelves ? QString() : errorText("home");
                 emit homeChanged();
             });
}

void YouTubeController::loadTrending()
{
    const int generation = ++m_trendingGeneration;
    m_trendingLoading = true;
    m_trendingError.clear();
    emit trendingChanged();

    runAsync([] { return YtMusicClient::trending(); },
             [this, generation](const std::optional<YtTrending> &trending) {
                 if (generation != m_trendingGeneration)
                     return;
                 const YtTrending shown = trending.value_or(YtTrending{});
                 m_trendingLoading = false;
                 m_trendingError = trending ? QString() : QString::fromStdString(YtMusicClient::errorMessage("trending"));
                 m_trendingTitle = QString::fromStdString(shown.title);
                 m_trendingSongs = toVariantList(shown.songs);
                 emit trendingChanged();
             });
}

void YouTubeController::loadMoods()
{
    const int generation = ++m_moodsGeneration;
    m_moodsLoading = true;
    m_moodsError.clear();
    emit moodsChanged();

    runAsync([] { return YtMusicClient::moods(); },
             [this, generation](const std::optional<std::vector<YtMoodGroup>> &groups) {
                 if (generation != m_moodsGeneration)
                     return;
                 m_moodsLoading = false;
                 m_moodsError = groups ? QString() : QString::fromStdString(YtMusicClient::errorMessage("moods & genres"));
                 m_moodGroups.clear();
                 for (const YtMoodGroup &group : groups.value_or(std::vector<YtMoodGroup>{})) {
                     QVariantList moods;
                     for (const YtMood &mood : group.moods)
                         moods.append(QVariantMap{{QStringLiteral("title"), QString::fromStdString(mood.title)},
                                                  {QStringLiteral("params"), QString::fromStdString(mood.params)},
                                                  {QStringLiteral("color"), QColor::fromRgba(mood.color)}});
                     m_moodGroups.append(QVariantMap{{QStringLiteral("title"), QString::fromStdString(group.title)},
                                                     {QStringLiteral("moods"), moods}});
                 }
                 emit moodsChanged();
             });
}

void YouTubeController::openCategory(const QString &params, const QString &title)
{
    const int generation = ++m_categoryGeneration;
    m_categoryOpen = true;
    m_categoryTitle = title;
    m_categoryShelves.clear();
    m_categoryError.clear();
    m_categoryLoading = true;
    emit categoryChanged();

    runAsync([params = params.toStdString()] { return YtMusicClient::moodPage(params); },
             [this, generation](const std::optional<std::vector<YtShelf>> &shelves) {
                 if (generation != m_categoryGeneration)
                     return;
                 m_categoryLoading = false;
                 m_categoryShelves = toShelves(shelves.value_or(std::vector<YtShelf>{}));
                 m_categoryError = shelves ? QString() : QString::fromStdString(YtMusicClient::errorMessage("genre"));
                 emit categoryChanged();
             });
}

void YouTubeController::closeCategory()
{
    ++m_categoryGeneration;
    m_categoryOpen = false;
    m_categoryLoading = false;
    emit categoryChanged();
}

void YouTubeController::openCollection(const QString &browseId, const QString &title)
{
    const int generation = ++m_collectionGeneration;
    m_collectionOpen = true;
    m_collectionTitle = title;
    m_collectionSongs.clear();
    m_collectionError.clear();
    m_collectionLoading = true;
    emit collectionChanged();

    runAsync([id = browseId.toStdString()] { return YtMusicClient::collection(id); },
             [this, generation](const std::optional<std::vector<YtSong>> &songs) {
                 if (generation != m_collectionGeneration)
                     return;
                 m_collectionLoading = false;
                 m_collectionSongs = songs ? toVariantList(*songs) : QVariantList();
                 m_collectionError = songs ? QString() : errorText("playlist");
                 emit collectionChanged();
             });
}

void YouTubeController::fetchCollection(const QString &browseId, const QString &title)
{
    emit notice(tr("Adding “%1”…").arg(title));
    runAsync([id = browseId.toStdString()] { return YtMusicClient::collection(id); },
             [this, browseId](const std::optional<std::vector<YtSong>> &songs) {
                 if (!songs || songs->empty()) {
                     emit notice(songs ? tr("That playlist is empty") : errorText("playlist"));
                     return;
                 }
                 emit collectionFetched(browseId, toVariantList(*songs));
             });
}

void YouTubeController::closeCollection()
{
    ++m_collectionGeneration;
    m_collectionOpen = false;
    m_collectionLoading = false;
    emit collectionChanged();
}

void YouTubeController::openArtist(const QString &browseId, const QString &name)
{
    const int generation = ++m_artistGeneration;
    m_artistOpen = true;
    m_artistName = name;
    m_artistThumbnail.clear();
    m_artistSongs.clear();
    m_artistShelves.clear();
    m_artistError.clear();
    m_artistLoading = true;
    emit artistChanged();

    runAsync([id = browseId.toStdString()] { return YtMusicClient::artist(id); },
             [this, generation](const std::optional<YtArtist> &artist) {
                 if (generation != m_artistGeneration)
                     return;
                 m_artistLoading = false;
                 if (artist) {
                     if (!artist->name.empty())
                         m_artistName = QString::fromStdString(artist->name);
                     m_artistThumbnail = QString::fromStdString(artist->thumbnailUrl);
                     m_artistSongs = toVariantList(artist->songs);
                     m_artistShelves = toShelves(artist->shelves);
                 } else {
                     m_artistError = errorText("artist");
                 }
                 emit artistChanged();
             });
}

void YouTubeController::closeArtist()
{
    ++m_artistGeneration;
    m_artistOpen = false;
    m_artistLoading = false;
    emit artistChanged();
}

void YouTubeController::loadLibrary()
{
    if (!signedIn()) {
        m_libraryError = tr("Choose your browser under Settings → YouTube Music to sign in.");
        emit libraryChanged();
        return;
    }
    if (m_libraryLoading)
        return;
    m_libraryLoading = true;
    m_libraryError.clear();
    emit libraryChanged();

    runAsync([browser = m_settings->ytCookiesBrowser().toStdString()] {
                 auto songs = YtDlp::likedSongs(browser);
                 return std::make_pair(songs, YtDlp::lastError());
             },
             [this](const std::pair<std::optional<std::vector<YtSong>>, std::string> &result) {
                 m_libraryLoading = false;
                 m_librarySongs = result.first ? toVariantList(*result.first) : QVariantList();
                 m_libraryError = result.first ? QString()
                                               : tr("Couldn't read your library: %1").arg(QString::fromStdString(result.second));
                 emit libraryChanged();
             });
}

void YouTubeController::play(const QVariantMap &song)
{
    const QString title = song.value(QStringLiteral("title")).toString();
    const bool mix = m_settings->autoplayYouTube();
    m_playlist->playTitled({trackFromMap(song)}, 0, mix ? tr("Mix – %1").arg(title) : title, mix);
}

void YouTubeController::playList(const QVariantList &songs, int index, const QString &title)
{
    std::vector<::Track> tracks;
    for (const QVariant &song : songs)
        tracks.push_back(trackFromMap(song.toMap()));
    m_playlist->playTitled(std::move(tracks), index, title, m_settings->autoplayYouTube());
}

// What YouTube plays after `seedPath`: more for the Mix playing, or a Mix for
// after the Queue's / the list's last song. A local or hosted song is first
// found on YouTube Music (the background lookup's answer, else
// YtMatcher::mixSeed); none found: no Mix (an empty answer, and a notice).
void YouTubeController::fetchMore(const QString &seedPath, bool followUp)
{
    const ::Track *seed = m_playlist->trackForPath(seedPath);
    const ::Track local = seed ? *seed : ::Track{};
    const QString seedTitle = QString::fromStdString(local.title);
    std::string known = StreamResolver::isYouTube(seedPath.toStdString()) ? StreamResolver::videoId(seedPath.toStdString())
                                                                          : std::string();
    if (known.empty() && m_metadata)
        known = m_metadata->cachedVideoId(seedPath).toStdString();
    using Answer = std::pair<std::optional<std::vector<YtSong>>, std::string>; // (up next, the seed's video id)
    runAsync([known, local]() -> Answer {
                 std::string videoId = known;
                 if (videoId.empty()) {
                     const YtMatcher::MixSeed seed = YtMatcher::mixSeed(local);
                     if (seed.failed)
                         return {std::nullopt, {}};
                     if (!seed.song)
                         return {std::vector<YtSong>{}, {}};
                     videoId = seed.song->videoId;
                 }
                 return {YtMusicClient::upNext(videoId), videoId};
             },
             [this, seedPath, seedTitle, followUp](const Answer &answer) {
                 const auto &[songs, videoId] = answer;
                 if (!songs) {
                     emit notice(errorText("up next"));
                     m_playlist->moreFailed(); // tried again a little later
                     return;
                 }
                 std::vector<::Track> tracks;
                 for (const YtSong &song : *songs)
                     if (song.videoId != videoId)
                         tracks.push_back(trackFromMap(toVariant(song)));
                 if (followUp) {
                     const size_t mixSongs = tracks.size();
                     const bool accepted =
                         m_playlist->setFollowUp(std::move(tracks), tr("Mix – %1").arg(seedTitle), seedPath);
                     const std::string message =
                         YtMatcher::followUpMessage(seedTitle.toStdString(), accepted, mixSongs);
                     if (!message.empty())
                         emit notice(QString::fromStdString(message));
                 } else
                     m_playlist->extendList(tracks);
             });
}

void YouTubeController::enqueue(const QVariantMap &song)
{
    m_playlist->addAndPlay({trackFromMap(song)}, false);
    emit notice(tr("Added “%1” to the Queue").arg(song.value(QStringLiteral("title")).toString()));
}

void YouTubeController::save(const QVariantMap &song)
{
    if (m_links->add(fromVariant(song))) {
        m_links->save();
        emit savedChanged();
        emit notice(tr("Saved “%1”").arg(song.value(QStringLiteral("title")).toString()));
    } else {
        emit notice(tr("Already saved"));
    }
}

void YouTubeController::addLink(const QString &url)
{
    if (m_addingLink)
        return;
    m_addingLink = true;
    emit savedChanged();

    runAsync([link = url.trimmed().toStdString(), browser = m_settings->ytCookiesBrowser().toStdString()] {
                 return LinkLibrary::read(link, browser);
             },
             [this](const LinkLibrary::ReadResult &read) {
                 m_addingLink = false;
                 const std::string message = m_links->addRead(read);
                 emit savedChanged();
                 emit notice(QString::fromStdString(message));
             });
}

void YouTubeController::removeSaved(int index)
{
    if (index < 0 || size_t(index) >= m_links->songs().size())
        return;
    m_links->remove(size_t(index));
    m_links->save();
    emit savedChanged();
}

void YouTubeController::openSavedPlaylist(const QString &id)
{
    m_savedOpenId = id;
    emit savedChanged();
}

void YouTubeController::closeSavedPlaylist()
{
    m_savedOpenId.clear();
    emit savedChanged();
}

void YouTubeController::removeSavedPlaylist(const QString &id)
{
    const std::string message = m_links->removePlaylist(id.toStdString());
    emit savedChanged();
    emit notice(QString::fromStdString(message));
}
