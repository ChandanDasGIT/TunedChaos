#include "backend/youtube/linklibrary/linklibrary.h"

#include "backend/storage/tsv/tsv.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <system_error>

namespace fs = std::filesystem;

namespace {

constexpr const char *Header = "ChaoticMusicPlayer saved links v1";
constexpr const char *PlaylistsHeader = "ChaoticMusicPlayer saved playlists v1";
constexpr size_t FieldCount = 6;
// Playlists file: a "P" line (id, title, picture) for each playlist, followed
// by an "S" line (the song fields) for each of its songs.
constexpr size_t PlaylistFieldCount = 4;
constexpr char ArtistSeparator = '\x1f';

std::string joinArtists(const std::vector<std::string> &artists)
{
    std::string out;
    for (const std::string &artist : artists)
        out += (out.empty() ? "" : std::string(1, ArtistSeparator)) + artist;
    return out;
}

std::vector<std::string> splitArtists(const std::string &joined)
{
    std::vector<std::string> out;
    size_t start = 0;
    while (!joined.empty()) {
        const size_t sep = joined.find(ArtistSeparator, start);
        out.push_back(joined.substr(start, sep - start));
        if (sep == std::string::npos)
            break;
        start = sep + 1;
    }
    return out;
}

std::string songLine(const YtSong &s)
{
    std::ostringstream out;
    out << tsv::escape(s.videoId) << '\t' << tsv::escape(s.title) << '\t' << tsv::escape(joinArtists(s.artists)) << '\t'
        << tsv::escape(s.album) << '\t' << s.durationMs << '\t' << tsv::escape(s.thumbnailUrl);
    return out.str();
}

// A song from its fields (the first `FieldCount` of `f` from `offset`).
YtSong songFromFields(const std::vector<std::string> &f, size_t offset)
{
    YtSong song;
    song.videoId = tsv::unescape(f[offset]);
    song.title = tsv::unescape(f[offset + 1]);
    song.artists = splitArtists(tsv::unescape(f[offset + 2]));
    song.album = tsv::unescape(f[offset + 3]);
    song.durationMs = tsv::toNumber<int64_t>(f[offset + 4]);
    song.thumbnailUrl = tsv::unescape(f[offset + 5]);
    return song;
}

// Writes `text` to `file` through a temporary file, so a crash never leaves half a file.
bool writeFile(const fs::path &file, const std::string &text)
{
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    const fs::path temp = file.string() + ".tmp";
    {
        std::ofstream out(temp, std::ios::trunc);
        if (!out)
            return false;
        out << text;
        if (!out)
            return false;
    }
    fs::rename(temp, file, ec);
    return !ec;
}

std::string songCount(size_t n)
{
    return n == 1 ? "1 song" : std::to_string(n) + " songs";
}

} // namespace

LinkLibrary::LinkLibrary(fs::path songsFile, fs::path playlistsFile)
    : m_file(std::move(songsFile))
    , m_playlistsFile(std::move(playlistsFile))
{
}

void LinkLibrary::load()
{
    m_songs.clear();
    loadPlaylists();
    std::ifstream in(m_file);
    std::string line;
    if (!in || !std::getline(in, line) || line != Header)
        return;

    while (std::getline(in, line)) {
        const std::vector<std::string> f = tsv::split(line);
        if (f.size() != FieldCount)
            continue;
        YtSong song = songFromFields(f, 0);
        if (!song.videoId.empty())
            m_songs.push_back(std::move(song));
    }
}

void LinkLibrary::loadPlaylists()
{
    m_playlists.clear();
    std::ifstream in(m_playlistsFile);
    std::string line;
    if (!in || !std::getline(in, line) || line != PlaylistsHeader)
        return;

    while (std::getline(in, line)) {
        const std::vector<std::string> f = tsv::split(line);
        if (f.size() == PlaylistFieldCount && f[0] == "P") {
            Playlist playlist;
            playlist.id = tsv::unescape(f[1]);
            playlist.title = tsv::unescape(f[2]);
            playlist.thumbnailUrl = tsv::unescape(f[3]);
            if (!playlist.id.empty())
                m_playlists.push_back(std::move(playlist));
        } else if (f.size() == FieldCount + 1 && f[0] == "S" && !m_playlists.empty()) {
            YtSong song = songFromFields(f, 1);
            if (!song.videoId.empty())
                m_playlists.back().songs.push_back(std::move(song));
        }
    }
}

bool LinkLibrary::save() const
{
    const bool songs = saveSongs();
    return savePlaylists() && songs;
}

bool LinkLibrary::saveSongs() const
{
    std::string text = std::string(Header) + '\n';
    for (const YtSong &s : m_songs)
        text += songLine(s) + '\n';
    return writeFile(m_file, text);
}

bool LinkLibrary::savePlaylists() const
{
    std::string text = std::string(PlaylistsHeader) + '\n';
    for (const Playlist &p : m_playlists) {
        text += "P\t" + tsv::escape(p.id) + '\t' + tsv::escape(p.title) + '\t' + tsv::escape(p.thumbnailUrl) + '\n';
        for (const YtSong &s : p.songs)
            text += "S\t" + songLine(s) + '\n';
    }
    return writeFile(m_playlistsFile, text);
}

const LinkLibrary::Playlist *LinkLibrary::findPlaylist(const std::string &id) const
{
    const auto it = std::find_if(m_playlists.begin(), m_playlists.end(), [&](const Playlist &p) { return p.id == id; });
    return it == m_playlists.end() ? nullptr : &*it;
}

bool LinkLibrary::add(const YtSong &song)
{
    const bool exists = std::any_of(m_songs.begin(), m_songs.end(),
                                    [&](const YtSong &s) { return s.videoId == song.videoId; });
    if (exists || song.videoId.empty())
        return false;
    m_songs.insert(m_songs.begin(), song);
    return true;
}

void LinkLibrary::remove(size_t index)
{
    if (index < m_songs.size())
        m_songs.erase(m_songs.begin() + std::ptrdiff_t(index));
}

LinkLibrary::ReadResult LinkLibrary::read(const std::string &url, const std::string &cookiesBrowser)
{
    ReadResult result;
    if (url.find("youtu") == std::string::npos) {
        result.message = "That doesn't look like a YouTube link.";
        return result;
    }
    result.link = YtDlp::readLink(url, cookiesBrowser);
    if (!result.link)
        result.message = "Couldn't read that link: " + YtDlp::lastError();
    return result;
}

std::string LinkLibrary::addRead(const ReadResult &read)
{
    if (!read.link)
        return read.message;
    const YtLink &link = *read.link;

    if (!link.isPlaylist) {
        int added = 0;
        // Keep the link's order at the top of the list.
        for (auto it = link.songs.rbegin(); it != link.songs.rend(); ++it)
            added += add(*it) ? 1 : 0;
        saveSongs();
        if (added == 0)
            return "Already saved";
        return "Saved " + songCount(size_t(added));
    }

    if (link.songs.empty())
        return "That playlist has no songs";

    Playlist playlist;
    playlist.title = link.title.empty() ? "YouTube playlist" : link.title;
    playlist.id = link.id.empty() ? playlist.title : link.id;
    playlist.thumbnailUrl = link.thumbnailUrl.empty() ? link.songs.front().thumbnailUrl : link.thumbnailUrl;
    playlist.songs = link.songs;

    const auto it = std::find_if(m_playlists.begin(), m_playlists.end(),
                                 [&](const Playlist &p) { return p.id == playlist.id; });
    const bool refreshed = it != m_playlists.end();
    if (refreshed)
        *it = std::move(playlist);
    else
        m_playlists.insert(m_playlists.begin(), std::move(playlist));
    savePlaylists();

    const Playlist &kept = refreshed ? *it : m_playlists.front();
    return (refreshed ? "Updated “" : "Saved playlist “") + kept.title + "” (" + songCount(kept.songs.size()) + ")";
}

std::string LinkLibrary::removePlaylist(const std::string &id)
{
    const auto it = std::find_if(m_playlists.begin(), m_playlists.end(), [&](const Playlist &p) { return p.id == id; });
    if (it == m_playlists.end())
        return {};
    const std::string message = "Removed “" + it->title + "”";
    m_playlists.erase(it);
    savePlaylists();
    return message;
}
