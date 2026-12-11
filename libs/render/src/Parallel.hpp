#pragma once

#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>

namespace dg {

// Splits rows among the available cores.
template <typename F>
void parallelRows(int rows, F&& work)
{
    constexpr int Chunk = 16;
    if (rows <= Chunk) { // not worth a thread
        for (int y = 0; y < rows; ++y)
            work(y);
        return;
    }
    const unsigned count = std::min(std::clamp(std::thread::hardware_concurrency(), 1u, 16u), static_cast<unsigned>(rows / Chunk + 1));
    std::atomic<int> next{0};
    std::vector<std::jthread> threads;
    for (unsigned i = 0; i < count; ++i)
        threads.emplace_back([&] {
            for (int from = next.fetch_add(Chunk); from < rows; from = next.fetch_add(Chunk))
                for (int y = from; y < std::min(rows, from + Chunk); ++y)
                    work(y);
        });
}

} // namespace dg
