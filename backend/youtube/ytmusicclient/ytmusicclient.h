#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct YtSong
{
    std::string videoId;
    std::string title;
    std::vector<std::string> artists;
    std::string album;
    std::string albumId;
    std::string year; // filled in separately (albumYear)
    int64_t durationMs = 0;
    std::string thumbnailUrl;
};

// A playlist or album card (YouTube Music home page).
struct YtCollection
{
    std::string browseId; // "VL..." playlist, "MPREb_..." album
    std::string title;
    std::string subtitle;
    std::string thumbnailUrl;
};

struct YtShelf
{
    std::string title;
    std::vector<YtCollection> items;
    std::vector<YtSong> songs; // a shelf of single songs (Home, mood / genre pages)
};

// India's trending songs.
struct YtTrending
{
    std::string title; // "Trending 20 India"
    std::vector<YtSong> songs;
};

// Moods & genres: buttons in groups ("Moods & moments", "Genres").
struct YtMood
{
    std::string title;
    std::string params;  // opens its page (moodPage)
    uint32_t color = 0;  // YouTube's colour for it (0xAARRGGBB), 0 if none
};

struct YtMoodGroup
{
    std::string title;
    std::vector<YtMood> moods;
};

// An artist's page: top songs, and shelves of albums, singles, similar artists...
struct YtArtist
{
    std::string name;
    std::string thumbnailUrl;
    std::vector<YtSong> songs;
    std::vector<YtShelf> shelves; // items: albums / playlists ("MPREb_" / "VL"), artists ("UC")
};

struct YtTimedLine
{
    int64_t startMs;
    std::string text;
};

struct YtLyrics
{
    std::string text;                // plain text, empty if the song has none
    std::vector<YtTimedLine> timed;  // timed lines when YouTube Music has them
    std::string credit;              // e.g. "Source: Musixmatch"
};

// Talks to YouTube Music's web API (the requests music.youtube.com itself
// makes). No account or API key. Blocking: call from worker threads.
// Every call returns std::nullopt when YouTube Music could not be reached or
// answered unexpectedly, so callers never mistake an outage for "nothing found".
class YtMusicClient
{
public:
    static std::optional<std::vector<YtSong>> searchSongs(const std::string &query);
    // Albums, or artists ("UC..." browse ids), as cards.
    static std::optional<std::vector<YtCollection>> searchCollections(const std::string &query, bool artists);
    static std::optional<YtArtist> artist(const std::string &browseId);
    static std::optional<std::string> albumYear(const std::string &albumId); // "" if unknown
    static std::optional<YtLyrics> lyrics(const std::string &videoId);

    // Home, Trending and Moods & genres are India's.

    // Home page shelves, its later pages included (without an account:
    // playlists, albums and songs picked for the region).
    static std::optional<std::vector<YtShelf>> home();
    static std::optional<YtTrending> trending();
    static std::optional<std::vector<YtMoodGroup>> moods();
    // A mood / genre's page: its songs, playlists and albums.
    static std::optional<std::vector<YtShelf>> moodPage(const std::string &params);
    // What to tell the user when `what` ("home", "trending"...) couldn't be loaded.
    static std::string errorMessage(const std::string &what);
    // Songs of a playlist or album (first page, up to ~100).
    static std::optional<std::vector<YtSong>> collection(const std::string &browseId);
    // What YouTube Music plays after this song (its radio / "up next" list,
    // ~25-50 songs). The song itself comes first.
    static std::optional<std::vector<YtSong>> upNext(const std::string &videoId);

    static std::string watchUrl(const std::string &videoId);
};
