# Architecture

## Runtime flow

```text
main
  -> Visualizer::selectAlgorithm
  -> generateRandomVector
  -> selected Sorting::*_sort function
  -> Visualizer updates and statistics
  -> restart, randomize, back, or exit
```

`mainsort.cpp` owns the application loop and the input data. It does not implement sorting logic. The selected function is called through a switch and receives the same `Visualizer*` instance as every other algorithm.

## Sorting API

`Sorting.h` declares ten functions that mutate a `std::vector<int>&`. The second argument is optional:

```cpp
void quick_sort(std::vector<int>& values, Visualizer* visualizer = nullptr);
```

Passing `nullptr` makes the code suitable for automated tests and reuse without opening an SFML window. Passing a visualizer enables operation reporting and allows the user to pause or stop a run.

Algorithms should call `compare`, `swap`, and `update` around visible operations. Long-running implementations also check `shouldStop()` so closing the window or requesting a new run does not leave the application stuck in recursion or a loop.

## Visualizer responsibilities

The `Visualizer` class is split by concern:

- `visualizer_core.cpp`: state, timing, statistics, and update lifecycle
- `visualizer_events.cpp`: keyboard, mouse, menu, pause, and restart handling
- `visualizer_render.cpp`: bars, menu, statistics, and colors
- `visualizer_assets.cpp`: system font discovery and generated comparison/swap tones

This keeps the sorting files focused on array transformations while the UI owns rendering and interaction.

## Web backend & headless trace mode

The web interface reuses the exact same `*_sort.cpp` files without modifying them or linking SFML:

- When compiled with `-DSORTING_NO_SFML` (`make web`), `Visualizer/visualizer.h` includes `web/trace_visualizer.h`, providing a headless `Sorting::Visualizer` implementation with the same `compare`, `swap`, `update`, `finish`, and `shouldStop` methods.
- `TraceVisualizer` records delta-compressed trace steps (`[op, a, b, idx1, val1, ...]`, where `op` is `0 = compare`, `1 = swap`, `2 = write`) and exact operation counters. Passing `maxRecordedSteps = 0` turns it into a zero-allocation counter for benchmarking.
- `web/server.cpp` is a multithreaded C++17 POSIX-socket HTTP/1.1 server that serves static assets from `web/` and exposes four JSON endpoints:
  - `GET /api/algorithms` (and `/api/health`) — Algorithm catalog and metadata.
  - `POST /api/sort` — Measures pure headless C++ runtime (`viz = nullptr`), records the visual step trace, and verifies output against `std::sort`.
  - `POST /api/benchmark` — Runs all 10 (or requested) algorithms on the same array and returns timings, operation counts, and verification status.
  - `POST /api/test` — Executes the deterministic edge-case test suite (plus an optional custom array) across all 10 algorithms on the server.
- `web/app.js` precomputes state checkpoints every 128 steps so forward/backward single-stepping and arbitrary timeline scrubbing remain instantaneous even on large traces.

## Algorithm characteristics

| Algorithm | Typical time | Extra space | Notes |
| --- | --- | --- | --- |
| Insertion | $O(n^2)$ | $O(1)$ | Efficient on nearly sorted input |
| Selection | $O(n^2)$ | $O(1)$ | Predictable swap count |
| Bubble | $O(n^2)$ | $O(1)$ | Simple adjacent exchanges |
| Merge | $O(n log n)$ | $O(n)$ | Stable divide-and-conquer sort |
| Quick | $O(n log n)$ average | $O(log n)$ average | Uses the final element as pivot |
| Shell | Depends on gaps | $O(1)$ | Insertion sort over shrinking gaps |
| Heap | $O(n log n)$ | $O(1)$ | In-place heap operations |
| Counting | $O(n + k)$ | $O(k)$ | Handles negative values; `k` is the value range |
| Cocktail | $O(n^2)$ | $O(1)$ | Bubble sort in both directions |
| Comb | Average better than bubble | $O(1)$ | Compares elements across a shrinking gap |

The visualizer's operation counts are algorithm-specific. For example, merge sort can perform well in elapsed time while showing more array updates than an in-place algorithm because it copies values during merging.

## Validation

`tests/sorting_tests.cpp` runs all ten implementations against the same expected result produced by `std::sort`. The cases include empty and single-element arrays, duplicates, negative values, sorted and reverse-sorted input, equal values, and a seeded randomized array.