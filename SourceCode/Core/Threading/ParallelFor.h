#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <thread>
#include <vector>

namespace Abomination::Core
{
    // Calls work(index) for every index from 0 to count - 1, on all the cores of the processor, and returns when all are
    // done. For long jobs of many parts that do not depend on each other (the faces of a level, its brushes): work must
    // change only what belongs to its index, and may read anything that does not change meanwhile.
    //
    // The workers take the indices in blocks of blockSize from one shared counter: a worker that is done with its block
    // takes the next one, so a slow part does not hold the others up, and the counter is not fought over after every
    // index. In what order the indices run is not fixed, so the result must not depend on it.
    template <typename Work>
    void ParallelFor(std::size_t count, std::size_t blockSize, const Work& work)
    {
        blockSize = std::max<std::size_t>(1, blockSize);
        std::atomic<std::size_t> next{0};
        const auto worker = [&]()
        {
            for (std::size_t first = next.fetch_add(blockSize); first < count; first = next.fetch_add(blockSize))
                for (std::size_t index = first; index < std::min(first + blockSize, count); ++index)
                    work(index);
        };

        // As many workers as the processor runs threads at once, but no more than there are blocks; the jthreads join
        // when the vector is destroyed, at the end of this function.
        const std::size_t blockCount = (count + blockSize - 1) / blockSize;
        const std::size_t threadCount = std::min<std::size_t>(std::max(1u, std::thread::hardware_concurrency()), blockCount);
        std::vector<std::jthread> workers;
        workers.reserve(threadCount);
        for (std::size_t thread = 0; thread < threadCount; ++thread)
            workers.emplace_back(worker);
    }
}
