#include "musa-engine/core/task/loader.hpp"

#include <chrono>

namespace musa {

Loader::Loader(unsigned workers) {
#ifdef __EMSCRIPTEN__
    workers = 0;
#endif
    for (unsigned i = 0; i < workers; ++i) threads_.emplace_back([this] { run(); });
}

Loader::~Loader() {
    {
        std::lock_guard lock{mutex_};
        stopping_ = true;
    }
    wake_.notify_all();
    for (std::thread& thread : threads_) thread.join();
}

void Loader::submit(Work work) {
    {
        std::lock_guard lock{mutex_};
        auto entry = std::make_unique<Entry>();
        entry->work = std::move(work);
        entries_.push_back(std::move(entry));
    }
    ++total_;
    wake_.notify_one();
}

void Loader::marker() {
    {
        std::lock_guard lock{mutex_};
        auto entry = std::make_unique<Entry>();
        entry->state = State::Ready;
        entries_.push_back(std::move(entry));
    }
    ++total_;
}

void Loader::run() {
    std::unique_lock lock{mutex_};
    for (;;) {
        wake_.wait(lock, [this] {
            while (next_ < entries_.size() && entries_[next_]->state != State::Queued) ++next_;
            return stopping_ || next_ < entries_.size();
        });
        if (stopping_) return;
        Entry& entry = *entries_[next_++];
        entry.state = State::Running;
        Work work = std::move(entry.work);
        lock.unlock();
        Commit commit = work();
        lock.lock();
        entry.commit = std::move(commit);
        entry.state = State::Ready;
        finished_.notify_all();
    }
}

bool Loader::take_front(Commit& out, bool wait) {
    std::unique_lock lock{mutex_};
    if (entries_.empty()) return false;
    Entry& front = *entries_.front();
    if (front.state == State::Queued && threads_.empty()) {
        Work work = std::move(front.work);
        front.state = State::Running;
        lock.unlock();
        Commit commit = work();
        lock.lock();
        front.commit = std::move(commit);
        front.state = State::Ready;
    } else if (front.state != State::Ready) {
        if (!wait) return false;
        finished_.wait(lock, [&] { return front.state == State::Ready; });
    }
    out = std::move(front.commit);
    entries_.pop_front();
    if (next_ > 0) --next_;
    return true;
}

void Loader::poll(double budget_ms) {
    const auto start = std::chrono::steady_clock::now();
    Commit commit;
    while (take_front(commit, false)) {
        if (commit) commit();
        ++done_;
        if (threads_.empty()) break;
        const std::chrono::duration<double, std::milli> spent = std::chrono::steady_clock::now() - start;
        if (spent.count() >= budget_ms) break;
    }
}

void Loader::finish() {
    Commit commit;
    while (take_front(commit, true)) {
        if (commit) commit();
        ++done_;
    }
}

}
