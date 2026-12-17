#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace Sorting
{
    struct TraceStep
    {
        // 0 = compare, 1 = swap, 2 = write
        std::uint8_t op = 0;
        int a = -1;
        int b = -1;
        std::vector<std::pair<int, int>> patches;
    };

    class Visualizer
    {
    public:
        explicit Visualizer(
            const std::vector<int>& initialValues = {},
            const std::size_t maxRecordedSteps = 200000)
            : lastValues(initialValues),
              maxSteps(maxRecordedSteps)
        {
            steps.reserve(1024);
        }

        void compare(const int i, const int j)
        {
            ++comparisonCount;
            pendingAction = PendingAction::Compare;
            currentA = i;
            currentB = j;
            recordStep(0, i, j, {});
        }

        void swap(const int i, const int j)
        {
            ++swapCount;
            pendingAction = PendingAction::Swap;
            currentA = i;
            currentB = j;
        }

        void update(const std::vector<int>& arr)
        {
            std::vector<std::pair<int, int>> patches;
            const std::size_t n = arr.size();

            if (lastValues.size() != n)
            {
                patches.reserve(n);
                for (std::size_t idx = 0; idx < n; ++idx)
                {
                    patches.emplace_back(static_cast<int>(idx), arr[idx]);
                }
            }
            else
            {
                for (std::size_t idx = 0; idx < n; ++idx)
                {
                    if (arr[idx] != lastValues[idx])
                    {
                        patches.emplace_back(static_cast<int>(idx), arr[idx]);
                    }
                }
            }

            if (!patches.empty())
            {
                writeCount += patches.size();
                if (pendingAction == PendingAction::Swap)
                {
                    recordStep(1, currentA, currentB, std::move(patches));
                }
                else
                {
                    const int primary = patches[0].first;
                    const int secondary = patches.size() > 1 ? patches[1].first : -1;
                    recordStep(2, primary, secondary, std::move(patches));
                }
                lastValues = arr;
            }
            else if (pendingAction == PendingAction::Swap)
            {
                // Swap of equal values still visually highlights the pair.
                recordStep(1, currentA, currentB, {});
            }
            else if (pendingAction == PendingAction::None && comparisonCount == 0 && swapCount == 0 && !arr.empty())
            {
                // Non-comparison sorts (e.g. counting sort) writing an identical value in-place.
                const int idx = static_cast<int>(plainUpdateCursor % arr.size());
                ++writeCount;
                recordStep(2, idx, -1, {{idx, arr[static_cast<std::size_t>(idx)]}});
            }

            if (pendingAction == PendingAction::None && comparisonCount == 0 && swapCount == 0)
            {
                ++plainUpdateCursor;
            }

            pendingAction = PendingAction::None;
            currentA = -1;
            currentB = -1;
        }

        void finish()
        {
            finished = true;
        }

        [[nodiscard]] bool shouldStop() const
        {
            return false;
        }

        [[nodiscard]] std::uint64_t getComparisonCount() const { return comparisonCount; }
        [[nodiscard]] std::uint64_t getSwapCount() const { return swapCount; }
        [[nodiscard]] std::uint64_t getWriteCount() const { return writeCount; }
        [[nodiscard]] bool isFinished() const { return finished; }
        [[nodiscard]] bool isTruncated() const { return truncated; }
        [[nodiscard]] std::size_t getTotalStepCount() const { return totalStepCount; }
        [[nodiscard]] const std::vector<TraceStep>& getSteps() const { return steps; }

    private:
        enum class PendingAction
        {
            None,
            Compare,
            Swap
        };

        void recordStep(
            const std::uint8_t op,
            const int a,
            const int b,
            std::vector<std::pair<int, int>> patches)
        {
            ++totalStepCount;
            if (steps.size() < maxSteps)
            {
                steps.push_back(TraceStep{op, a, b, std::move(patches)});
            }
            else
            {
                truncated = true;
            }
        }

        std::vector<int> lastValues;
        std::size_t maxSteps = 200000;
        std::vector<TraceStep> steps;
        PendingAction pendingAction = PendingAction::None;
        int currentA = -1;
        int currentB = -1;
        std::uint64_t comparisonCount = 0;
        std::uint64_t swapCount = 0;
        std::uint64_t writeCount = 0;
        std::size_t totalStepCount = 0;
        std::size_t plainUpdateCursor = 0;
        bool finished = false;
        bool truncated = false;
    };
} // namespace Sorting
