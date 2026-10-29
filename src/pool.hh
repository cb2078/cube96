#pragma once

#include "main.hh"
#include <functional>
#include <thread>
#include <vector>

class Pool {
public:
    int length;

private:
    std::counting_semaphore<INT_MAX> worker, owner;
    std::atomic<int> start;
    std::vector<std::function<void()>> jobs;
    std::vector<std::jthread> threads;

public:
    Pool(int length) : length(length), worker(0), owner(0), jobs(length)
    {
        for (int i = 0; i < length; i++)
            // TODO find out the best way to go about captures
            threads.emplace_back([this](std::stop_token st) -> void {
                for (;;) {
                    worker.acquire();
                    if (st.stop_requested())
                        break;
                    int i = std::atomic_fetch_add(&start, 1);
                    jobs[i]();
                    owner.release();
                }
            });
    }

    ~Pool()
    {
        // Wake every worker so each one can observe the stop request and exit;
        // the jthread destructors then join them.
        for (auto &thread : threads)
            thread.request_stop();
        for (int i = 0; i < length; i++)
            worker.release();
    }

    void dispatch(std::function<void()> f)
    {
        start = 0;
        for (int i = 0; i < length; i++) {
            jobs[i] = f;
            worker.release();
        }
        for (int i = 0; i < length; i++)
            owner.acquire();
    }
};

static Pool *gpool;
