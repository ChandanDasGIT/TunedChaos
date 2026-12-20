#include "backend/albumart/coverqueue.h"

#include <algorithm>
#include <tuple>

CoverQueue::CoverQueue(Lookup lookup)
    : m_lookup(std::move(lookup))
    , m_thread(&CoverQueue::work, this)
{
}

CoverQueue::~CoverQueue()
{
    {
        std::lock_guard lock(m_mutex);
        m_quit = true;
    }
    m_changed.notify_all();
    m_thread.join();
    for (Job &job : m_jobs)
        job.dropped();
}

uint64_t CoverQueue::add(const std::string &key, bool player, Task run, Task dropped)
{
    uint64_t id;
    {
        std::lock_guard lock(m_mutex);
        id = m_nextId++;
        m_jobs.push_back({id, key, player, std::move(run), std::move(dropped)});
    }
    m_changed.notify_all();
    return id;
}

void CoverQueue::cancel(uint64_t id)
{
    Task dropped;
    {
        std::lock_guard lock(m_mutex);
        const auto it = std::find_if(m_jobs.begin(), m_jobs.end(), [&](const Job &j) { return j.id == id; });
        if (it == m_jobs.end())
            return; // loading or done
        dropped = std::move(it->dropped);
        m_jobs.erase(it);
    }
    dropped();
}

// The next job's id (called with m_mutex unlocked: jobs may come and go meanwhile).
uint64_t CoverQueue::pick()
{
    std::vector<std::string> keys;
    std::vector<uint64_t> ids;
    {
        std::lock_guard lock(m_mutex);
        for (const Job &job : m_jobs) {
            if (job.player)
                return job.id; // the player's covers first, oldest first
        }
        if (m_jobs.size() == 1)
            return m_jobs.front().id;
        for (const Job &job : m_jobs) {
            keys.push_back(job.key);
            ids.push_back(job.id);
        }
    }
    const std::vector<Place> places = m_lookup(keys);

    // On screen before off screen, then top before bottom, left before right;
    // a cover with no picture left showing it goes last; ties: the order asked.
    const auto rank = [&](size_t i) {
        const Place place = i < places.size() ? places[i] : Place();
        return std::make_tuple(!place.known, !place.onScreen, place.top, place.left, i);
    };
    size_t best = 0;
    for (size_t i = 1; i < keys.size(); ++i) {
        if (rank(i) < rank(best))
            best = i;
    }
    return ids[best];
}

void CoverQueue::work()
{
    for (;;) {
        {
            std::unique_lock lock(m_mutex);
            m_changed.wait(lock, [&] { return m_quit || !m_jobs.empty(); });
            if (m_quit)
                return;
        }
        const uint64_t id = pick();
        Job job;
        {
            std::lock_guard lock(m_mutex);
            if (m_quit)
                return;
            const auto it = std::find_if(m_jobs.begin(), m_jobs.end(), [&](const Job &j) { return j.id == id; });
            if (it == m_jobs.end())
                continue; // cancelled meanwhile
            job = std::move(*it);
            m_jobs.erase(it);
        }
        job.run();
    }
}
