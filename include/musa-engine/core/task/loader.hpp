#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace musa {

class Loader {
public:
    using Commit = std::function<void()>;
    using Work = std::function<Commit()>;

    explicit Loader(unsigned workers);
    ~Loader();
    Loader(const Loader&) = delete;
    Loader& operator=(const Loader&) = delete;

    void submit(Work work);
    void marker();
    void poll(double budget_ms);
    void finish();

    unsigned total() const { return total_.load(); }
    unsigned done() const { return done_.load(); }
    unsigned workers() const { return static_cast<unsigned>(threads_.size()); }

private:
    enum class State : std::uint8_t { Queued, Running, Ready };

    struct Entry {
        Work work;
        Commit commit;
        State state = State::Queued;
    };

    void run();
    bool take_front(Commit& out, bool wait);

    std::mutex mutex_;
    std::condition_variable wake_;
    std::condition_variable finished_;
    std::deque<std::unique_ptr<Entry>> entries_;
    std::size_t next_ = 0;
    bool stopping_ = false;
    std::atomic<unsigned> total_{0};
    std::atomic<unsigned> done_{0};
    std::vector<std::thread> threads_;
};

}
