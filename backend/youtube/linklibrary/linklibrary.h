#pragma once

#include "backend/youtube/ytdlp/ytdlp.h"
#include "backend/youtube/ytmusicclient/ytmusicclient.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

// The user's own library of saved YouTube songs and playlists ("Saved" tab):
// no account needed. Songs are newest first, one entry per video; a pasted
// playlist link is kept as one playlist with its songs, apart from the rest.
// Songs and playlists are stored as tab-separated text, in two files.
class LinkLibrary
{
public:
    struct Playlist
    {
        std::string id; // YouTube's playlist id
        std::string title;
        std::string thumbnailUrl;
        std::vector<YtSong> songs;
    };

    // What reading a pasted link gave: the link's contents, or a message why not.
    struct ReadResult
    {
        std::optional<YtLink> link;
        std::string message;
    };

    LinkLibrary(std::filesystem::path songsFile, std::filesystem::path playlistsFile);

    void load();
    bool save() const;

    const std::vector<YtSong> &songs() const { return m_songs; }
    const std::vector<Playlist> &playlists() const { return m_playlists; }
    const Playlist *findPlaylist(const std::string &id) const;

    // Adds at the top; returns false if the video is already saved.
    bool add(const YtSong &song);
    void remove(size_t index);

    // Reads a pasted link with yt-dlp (blocking: call from a worker thread).
    static ReadResult read(const std::string &url, const std::string &cookiesBrowser);
    // Keeps what was read: a playlist as one playlist at the top (pasting it
    // again refreshes its songs in place), a video as a saved song. Saves, and
    // returns the message for the user.
    std::string addRead(const ReadResult &read);
    // Removes a saved playlist; saves, and returns the message for the user.
    std::string removePlaylist(const std::string &id);

private:
    bool saveSongs() const;
    bool savePlaylists() const;
    void loadPlaylists();

    std::filesystem::path m_file;
    std::filesystem::path m_playlistsFile;
    std::vector<YtSong> m_songs;
    std::vector<Playlist> m_playlists;
};
