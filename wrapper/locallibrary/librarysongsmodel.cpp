#include "wrapper/locallibrary/librarysongsmodel.h"

#include "backend/library/letterindex/letterindex.h"
#include "backend/library/musiclibrary/musiclibrary.h"

int LibrarySongsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_tracks.size());
}

QVariantMap LibrarySongsModel::get(int row) const
{
    if (row < 0 || size_t(row) >= m_tracks.size())
        return {};
    const Track &track = m_tracks[size_t(row)];
    return {{QStringLiteral("path"), QString::fromStdString(track.path)},
            {QStringLiteral("title"), QString::fromStdString(track.title)},
            {QStringLiteral("artist"), QString::fromStdString(track.artist)},
            {QStringLiteral("album"), QString::fromStdString(track.album)},
            {QStringLiteral("duration"), qint64(track.durationMs)}};
}

QVariant LibrarySongsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || size_t(index.row()) >= m_tracks.size())
        return {};
    const Track &track = m_tracks[size_t(index.row())];
    switch (role) {
    case PathRole: return QString::fromStdString(track.path);
    case TitleRole: return QString::fromStdString(track.title);
    case ArtistRole: return QString::fromStdString(track.artist);
    case AlbumRole: return QString::fromStdString(track.album);
    case DurationRole: return qint64(track.durationMs);
    case TrackNumberRole: return track.track;
    case LetterRole: return QString::fromStdString(LetterIndex::letterOf(track.title)); // its letter group
    }
    return {};
}

QHash<int, QByteArray> LibrarySongsModel::roleNames() const
{
    return {
        {PathRole, "path"},       {TitleRole, "title"},       {ArtistRole, "artist"},
        {AlbumRole, "album"},     {DurationRole, "duration"}, {TrackNumberRole, "trackNumber"},
        {LetterRole, "letter"},
    };
}

void LibrarySongsModel::setTracks(std::vector<Track> tracks, bool keepPlace)
{
    const size_t countBefore = m_tracks.size();
    std::vector<std::string> before, after;
    before.reserve(m_tracks.size());
    after.reserve(tracks.size());
    for (const Track &t : m_tracks)
        before.push_back(t.path);
    for (const Track &t : tracks)
        after.push_back(t.path);

    for (const MusicLibrary::ListEdit &edit : MusicLibrary::listEdits(before, after, keepPlace)) {
        const int first = int(edit.first);
        const int last = int(edit.first + edit.count) - 1;
        const auto at = m_tracks.begin() + qsizetype(edit.first);
        switch (edit.kind) {
        case MusicLibrary::ListEdit::Reset:
            beginResetModel();
            m_tracks = tracks;
            endResetModel();
            break;
        case MusicLibrary::ListEdit::Remove:
            beginRemoveRows({}, first, last);
            m_tracks.erase(at, at + qsizetype(edit.count));
            endRemoveRows();
            break;
        case MusicLibrary::ListEdit::Insert:
            beginInsertRows({}, first, last);
            m_tracks.insert(at, tracks.begin() + qsizetype(edit.first), tracks.begin() + qsizetype(edit.first + edit.count));
            endInsertRows();
            break;
        }
    }
    // The rows that stayed may have new tags
    m_tracks = std::move(tracks);
    if (!m_tracks.empty())
        emit dataChanged(index(0), index(int(m_tracks.size()) - 1));
    if (m_tracks.size() != countBefore)
        emit countChanged();
}
