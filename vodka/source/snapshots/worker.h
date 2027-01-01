#pragma once
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

// Owns all queued work and joins before the plugin releases its host interface.
// Tasks must own their inputs and never call title natives.
class SnapshotWorker {
    std::mutex mutex;
    std::condition_variable ready;
    std::deque<std::function<void()>> queue;
    std::thread thread;
    bool stopping = true;
public:
    bool start() {
        std::lock_guard lock(mutex);
        if(thread.joinable())return true;
        stopping=false;
        try {
            thread=std::thread([this] {
                SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
                for(;;) {
                    std::function<void()> job;
                    {
                        std::unique_lock lock(mutex);
                        ready.wait(lock,[this]{return stopping||!queue.empty();});
                        if(queue.empty())return;
                        job=std::move(queue.front());queue.pop_front();
                    }
                    try {job();} catch(...) {}
                }
            });
        } catch(...) {stopping=true;return false;}
        return true;
    }
    bool post(std::function<void()> job) {
        std::lock_guard lock(mutex);
        if(stopping)return false;
        queue.push_back(std::move(job));ready.notify_one();return true;
    }
    void stop() {
        {std::lock_guard lock(mutex);stopping=true;}
        ready.notify_all();
        if(thread.joinable())thread.join();
    }
};
