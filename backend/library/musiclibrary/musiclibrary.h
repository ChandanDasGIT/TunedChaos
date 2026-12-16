#pragma once

#include "backend/library/track/track.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

// The local music library: every audio file in the user's library folders
// (minus excluded folders and hidden ones), with its tags. Kept in an index
// file so the app starts with it at once; a refresh reads tags only for new
// or changed files (size / modification time) and forgets files that are gone.
// Not thread-safe: one thread at a time (refresh() is meant for a worker).
class MusicLibrary
{
public:
    struct RefreshResult
    {
        size_t added = 0;
        size_t updated = 0;
        size_t removed = 0;
        bool cancelled = false;
        bool changed = false; // a song came, went or was read again
    };

    // One step turning a shown list into another: rows removed or inserted
    // (applied in order), or the whole list replaced.
    struct ListEdit
    {
        enum Kind { Reset, Remove, Insert };
        Kind kind = Reset;
        size_t first = 0; // Remove: the row now; Insert: the row in the new list (its songs too)
        size_t count = 0;
    };

    explicit MusicLibrary(std::filesystem::path indexFile);

    void load();
    bool save() const;

    const std::vector<Track> &tracks() const { return m_tracks; }

    // Blocking. progress(done, total) is called while tags are read; it counts
    // only the new and changed files (the others are not read again).
    RefreshResult refresh(const std::vector<std::string> &folders, const std::vector<std::string> &excluded,
                          const std::function<void(size_t done, size_t total)> &progress,
                          const std::atomic<bool> &cancel);

    // From the songs shown (`before`) to `after`, by path. keepPlace: only the
    // rows that came or went change (the songs both have keep their order), so
    // a list stays where it was scrolled; else, or with a path twice, one Reset.
    static std::vector<ListEdit> listEdits(const std::vector<std::string> &before, const std::vector<std::string> &after,
                                           bool keepPlace);

    // `path` is `folder` or inside it (whole path components: /music is not inside /mus).
    static bool isInside(const std::filesystem::path &path, const std::filesystem::path &folder);

private:
    struct Entry
    {
        Track track;
        int64_t size = 0;
        int64_t modified = 0;
    };

    std::filesystem::path m_indexFile;
    std::vector<Entry> m_entries; // sorted by path
    std::vector<Track> m_tracks;  // same order, for callers

    void rebuildTracks();
};
