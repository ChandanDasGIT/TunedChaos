#pragma once

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Covers load one at a time, in this order: the player's covers first, then
// those on screen from the top down, then the others from the top down. A
// cover no longer wanted (its picture is gone) is dropped before it loads.
class CoverQueue
{
public:
    // Where a cover's picture is now (asked for just before each pick)
    struct Place
    {
        bool known = false;    // a picture still shows it
        bool onScreen = false;
        double top = 0;        // window coordinates
        double left = 0;
    };
    using Lookup = std::function<std::vector<Place>(const std::vector<std::string> &keys)>;
    using Task = std::function<void()>;

    explicit CoverQueue(Lookup lookup);
    ~CoverQueue();

    // `run` loads the cover on the queue's thread; `dropped` runs instead
    // when it is cancelled before loading. Returns the job's id for cancel().
    uint64_t add(const std::string &key, bool player, Task run, Task dropped);
    void cancel(uint64_t id);

private:
    struct Job
    {
        uint64_t id = 0;
        std::string key;
        bool player = false;
        Task run;
        Task dropped;
    };

    void work();
    uint64_t pick();

    Lookup m_lookup;
    std::mutex m_mutex;
    std::condition_variable m_changed;
    std::vector<Job> m_jobs; // in the order asked
    uint64_t m_nextId = 1;
    bool m_quit = false;
    std::thread m_thread;
};
