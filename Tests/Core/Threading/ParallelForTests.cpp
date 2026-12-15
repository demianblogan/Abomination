#include "Core/Threading/ParallelFor.h"

#include <gtest/gtest.h>

#include <atomic>
#include <cstddef>
#include <vector>

namespace Abomination::Core
{
    TEST(ParallelFor, CallsEveryIndexExactlyOnce)
    {
        // 1000 indices in blocks of 7: the last block is short.
        std::vector<std::atomic<int>> calls(1000);
        ParallelFor(calls.size(), 7, [&calls](std::size_t index) { ++calls[index]; });

        for (const std::atomic<int>& count : calls)
            EXPECT_EQ(count.load(), 1);
    }

    TEST(ParallelFor, NothingToDoCallsNothing)
    {
        std::atomic<int> calls{0};
        ParallelFor(0, 16, [&calls](std::size_t) { ++calls; });
        EXPECT_EQ(calls.load(), 0);
    }

    TEST(ParallelFor, ABlockSizeOfZeroStillCallsEveryIndex)
    {
        std::atomic<int> calls{0};
        ParallelFor(5, 0, [&calls](std::size_t) { ++calls; });
        EXPECT_EQ(calls.load(), 5);
    }
}
