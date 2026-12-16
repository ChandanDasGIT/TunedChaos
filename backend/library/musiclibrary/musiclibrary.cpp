#include "backend/library/musiclibrary/musiclibrary.h"

#include "backend/library/metadata/metadata.h"
#include "backend/library/scanner/scanner.h"
#include "backend/storage/tsv/tsv.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <system_error>
#include <unordered_map>

namespace fs = std::filesystem;

namespace {

constexpr const char *Header = "ChaoticMusicPlayer library v4";
constexpr size_t FieldCount = 14;
constexpr const char *HeaderV3 = "ChaoticMusicPlayer library v3"; // before "genre"
constexpr size_t FieldCountV3 = 13;
constexpr const char *HeaderV2 = "ChaoticMusicPlayer library v2"; // before "added"
constexpr size_t FieldCountV2 = 12;
// v1 had no album artist: its songs are kept, and read again on the next refresh.
constexpr const char *HeaderV1 = "ChaoticMusicPlayer library v1";
constexpr size_t FieldCountV1 = 11;

struct Stamp
{
    int64_t size = 0;
    int64_t modified = 0;
};

int64_t nowSeconds()
{
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// A file's modification stamp (file clock ticks) as unix seconds.
int64_t stampSeconds(int64_t modified)
{
    const auto time = fs::file_time_type(fs::file_time_type::duration(modified));
    // Shifted by the clocks' difference now (clock_cast isn't in every C++
    // library: not in Android's; to_sys not in MSVC's)
    const auto system = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        time - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
    return std::chrono::duration_cast<std::chrono::seconds>(system.time_since_epoch()).count();
}

bool stampOf(const fs::path &path, Stamp &stamp)
{
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    if (ec)
        return false;
    const auto time = fs::last_write_time(path, ec);
    if (ec)
        return false;
    stamp.size = int64_t(size);
    stamp.modified = int64_t(time.time_since_epoch().count());
    return true;
}

// Audio files under the folders, skipping excluded and hidden folders.
std::vector<fs::path> collect(const std::vector<std::string> &folders, const std::vector<std::string> &excluded,
                              const std::atomic<bool> &cancel)
{
    std::vector<fs::path> files;
    for (const std::string &folder : folders) {
        std::error_code ec;
        fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec);
        for (const fs::recursive_directory_iterator end; !ec && it != end; it.increment(ec)) {
            if (cancel.load(std::memory_order_relaxed))
                return files;
            const fs::path &path = it->path();
            std::error_code typeError;
            if (it->is_directory(typeError)) {
                const std::string name = path.filename().string();
                const bool skip = (!name.empty() && name[0] == '.')
                                  || std::any_of(excluded.begin(), excluded.end(), [&](const std::string &ex) {
                                         return MusicLibrary::isInside(path, ex);
                                     });
                if (skip)
                    it.disable_recursion_pending();
                continue;
            }
            if (it->is_regular_file(typeError) && Scanner::isAudioFile(path))
                files.push_back(path);
        }
    }
    // By the path's text, as the index is: refresh() walks both side by side.
    // (Paths compare folder by folder, so "Album (Live)/x" and "Album/x" would
    // come in the other order, and those songs looked new on every refresh.)
    std::sort(files.begin(), files.end(),
              [](const fs::path &a, const fs::path &b) { return a.generic_string() < b.generic_string(); });
    files.erase(std::unique(files.begin(), files.end()), files.end()); // overlapping folders
    // A file directly inside an excluded folder given as a library folder itself
    files.erase(std::remove_if(files.begin(), files.end(),
                               [&](const fs::path &file) {
                                   return std::any_of(excluded.begin(), excluded.end(), [&](const std::string &ex) {
                                       return MusicLibrary::isInside(file, ex);
                                   });
                               }),
                files.end());
    return files;
}

} // namespace

MusicLibrary::MusicLibrary(fs::path indexFile)
    : m_indexFile(std::move(indexFile))
{
}

bool MusicLibrary::isInside(const fs::path &path, const fs::path &folder)
{
    const fs::path p = path.lexically_normal();
    const fs::path f = folder.lexically_normal();
    auto pi = p.begin();
    for (auto fi = f.begin(); fi != f.end(); ++fi, ++pi) {
        if (fi->empty()) // trailing slash
            continue;
        if (pi == p.end() || *pi != *fi)
            return false;
    }
    return true;
}

void MusicLibrary::load()
{
    m_entries.clear();
    std::ifstream in(m_indexFile);
    std::string line;
    const bool v1 = in && std::getline(in, line) && line == HeaderV1;
    const bool v2 = line == HeaderV2;
    const bool v3 = line == HeaderV3;
    if (in && (v1 || v2 || v3 || line == Header)) {
        while (std::getline(in, line)) {
            const std::vector<std::string> f = tsv::split(line);
            if (f.size() != (v1 ? FieldCountV1 : v2 ? FieldCountV2 : v3 ? FieldCountV3 : FieldCount))
                continue;
            Entry e;
            e.track.path = tsv::unescape(f[0]);
            e.size = tsv::toNumber<int64_t>(f[1]);
            e.modified = tsv::toNumber<int64_t>(f[2]);
            e.track.title = tsv::unescape(f[3]);
            e.track.artist = tsv::unescape(f[4]);
            e.track.album = tsv::unescape(f[5]);
            e.track.disc = tsv::toNumber<int>(f[6]);
            e.track.discTotal = tsv::toNumber<int>(f[7]);
            e.track.track = tsv::toNumber<int>(f[8]);
            e.track.durationMs = tsv::toNumber<int64_t>(f[9]);
            e.track.hasCover = f[10] == "1";
            if (v1 || v2 || v3)
                e.size = -1; // never matches the file: its tags are read again (they had no genre)
            if (!v1)
                e.track.albumArtist = tsv::unescape(f[11]);
            // Not known before v3: the file's own date is the best guess.
            e.track.addedAt = v1 || v2 ? stampSeconds(e.modified) : tsv::toNumber<int64_t>(f[12]);
            if (!v1 && !v2 && !v3)
                e.track.genre = tsv::unescape(f[13]);
            m_entries.push_back(std::move(e));
        }
    }
    std::sort(m_entries.begin(), m_entries.end(),
              [](const Entry &a, const Entry &b) { return a.track.path < b.track.path; });
    rebuildTracks();
}

bool MusicLibrary::save() const
{
    std::error_code ec;
    fs::create_directories(m_indexFile.parent_path(), ec);
    const fs::path temp = m_indexFile.string() + ".tmp";
    {
        std::ofstream out(temp, std::ios::trunc);
        if (!out)
            return false;
        out << Header << '\n';
        for (const Entry &e : m_entries) {
            const Track &t = e.track;
            out << tsv::escape(t.path) << '\t' << e.size << '\t' << e.modified << '\t' << tsv::escape(t.title)
                << '\t' << tsv::escape(t.artist) << '\t' << tsv::escape(t.album) << '\t' << t.disc << '\t'
                << t.discTotal << '\t' << t.track << '\t' << t.durationMs << '\t' << (t.hasCover ? 1 : 0) << '\t'
                << tsv::escape(t.albumArtist) << '\t' << t.addedAt << '\t' << tsv::escape(t.genre) << '\n';
        }
        if (!out)
            return false;
    }
    fs::rename(temp, m_indexFile, ec);
    return !ec;
}

MusicLibrary::RefreshResult MusicLibrary::refresh(const std::vector<std::string> &folders,
                                                  const std::vector<std::string> &excluded,
                                                  const std::function<void(size_t, size_t)> &progress,
                                                  const std::atomic<bool> &cancel)
{
    RefreshResult result;
    const std::vector<fs::path> files = collect(folders, excluded, cancel);
    if (cancel.load(std::memory_order_relaxed)) {
        result.cancelled = true;
        return result;
    }

    // First what each file is: unchanged (kept as it was) or to be read.
    struct Found
    {
        const fs::path *file;
        std::string path;
        Stamp stamp;
        const Entry *old; // known before (nullptr: new)
        bool read;        // new or changed: its tags are read
    };
    std::vector<Found> found;
    found.reserve(files.size());
    size_t toRead = 0;
    auto old = m_entries.cbegin();
    for (const fs::path &file : files) {
        if (cancel.load(std::memory_order_relaxed)) {
            result.cancelled = true;
            return result; // keep the previous library as it was
        }
        Found f{&file, file.generic_string(), {}, nullptr, false}; // "/" on every platform
        // Both lists are sorted by path: walk them together.
        while (old != m_entries.cend() && old->track.path < f.path)
            ++old;
        if (old != m_entries.cend() && old->track.path == f.path)
            f.old = &*old;
        if (!stampOf(file, f.stamp))
            continue;
        f.read = !f.old || f.old->size != f.stamp.size || f.old->modified != f.stamp.modified;
        toRead += f.read ? 1 : 0;
        found.push_back(std::move(f));
    }

    std::vector<Entry> fresh;
    fresh.reserve(found.size());
    size_t done = 0;
    for (const Found &f : found) {
        if (cancel.load(std::memory_order_relaxed)) {
            result.cancelled = true;
            return result;
        }
        if (!f.read) {
            fresh.push_back(*f.old); // unchanged: no need to read the tags again
            continue;
        }
        Entry e;
        e.track = Metadata::read(*f.file);
        e.track.path = f.path;
        e.size = f.stamp.size;
        e.modified = f.stamp.modified;
        e.track.addedAt = f.old ? f.old->track.addedAt : nowSeconds(); // a changed file keeps its date
        fresh.push_back(std::move(e));
        ++(f.old ? result.updated : result.added);
        if (progress && (++done % 25 == 0 || done == toRead))
            progress(done, toRead);
    }
    result.removed = m_entries.size() + result.added - fresh.size();
    result.changed = result.added > 0 || result.updated > 0 || result.removed > 0;

    m_entries = std::move(fresh);
    rebuildTracks();
    return result;
}

std::vector<MusicLibrary::ListEdit> MusicLibrary::listEdits(const std::vector<std::string> &before,
                                                            const std::vector<std::string> &after, bool keepPlace)
{
    const std::vector<ListEdit> reset = {ListEdit{ListEdit::Reset, 0, after.size()}};
    if (!keepPlace)
        return reset;
    std::unordered_map<std::string, size_t> oldRow;
    oldRow.reserve(before.size());
    for (size_t i = 0; i < before.size(); ++i)
        if (!oldRow.emplace(before[i], i).second)
            return reset;

    // The songs in both lists, in the new order, by their old row
    std::vector<size_t> newOf, oldOf; // for each such song: its new row, its old row
    std::unordered_map<std::string, bool> seen;
    seen.reserve(after.size());
    for (size_t j = 0; j < after.size(); ++j) {
        if (!seen.emplace(after[j], true).second)
            return reset;
        const auto it = oldRow.find(after[j]);
        if (it != oldRow.end()) {
            newOf.push_back(j);
            oldOf.push_back(it->second);
        }
    }
    // The longest run of them still in their old order stays; the rest are
    // removed and inserted again.
    std::vector<size_t> tails, tailAt, from(oldOf.size(), SIZE_MAX);
    for (size_t k = 0; k < oldOf.size(); ++k) {
        const size_t pos = size_t(std::lower_bound(tails.begin(), tails.end(), oldOf[k]) - tails.begin());
        if (pos > 0)
            from[k] = tailAt[pos - 1];
        if (pos == tails.size()) {
            tails.push_back(oldOf[k]);
            tailAt.push_back(k);
        } else {
            tails[pos] = oldOf[k];
            tailAt[pos] = k;
        }
    }
    std::vector<bool> keepOld(before.size(), false), keepNew(after.size(), false);
    for (size_t k = tailAt.empty() ? SIZE_MAX : tailAt.back(); k != SIZE_MAX; k = from[k]) {
        keepOld[oldOf[k]] = true;
        keepNew[newOf[k]] = true;
    }

    std::vector<ListEdit> edits;
    for (size_t i = before.size(); i > 0;) { // from the bottom, so the rows above stay put
        if (keepOld[--i])
            continue;
        size_t first = i;
        while (first > 0 && !keepOld[first - 1])
            --first;
        edits.push_back({ListEdit::Remove, first, i - first + 1});
        i = first;
    }
    for (size_t j = 0; j < after.size();) {
        if (keepNew[j]) {
            ++j;
            continue;
        }
        size_t end = j;
        while (end < after.size() && !keepNew[end])
            ++end;
        edits.push_back({ListEdit::Insert, j, end - j});
        j = end;
    }
    return edits;
}

void MusicLibrary::rebuildTracks()
{
    m_tracks.clear();
    m_tracks.reserve(m_entries.size());
    for (const Entry &e : m_entries) {
        m_tracks.push_back(e.track);
        m_tracks.back().modifiedAt = e.modified;
    }
}
