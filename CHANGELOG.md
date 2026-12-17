# Changelog

All notable changes to this project are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [1.1.0] - 2026-12-17

### Added
- **Native C++17 Web Backend (`web/server.cpp`)**: Zero-dependency multithreaded POSIX-socket HTTP/1.1 server that links and executes all 10 C++ sorting implementations directly in-process without requiring SFML.
  - `GET /api/algorithms` (and `/api/health`) — Returns algorithm metadata (complexity, stability, category, descriptions).
  - `POST /api/sort` — Executes the selected C++ sorting function both headlessly (microsecond native timing) and traced (delta-compressed step playback), verified against `std::sort`.
  - `POST /api/benchmark` — Benchmarks all 10 (or selected) C++ algorithms on the same input array.
  - `POST /api/test` — Runs all 10 C++ algorithms against `std::sort` across standard edge cases plus an optional custom array.
- **Headless Trace Recorder (`web/trace_visualizer.h`)**: Compile-time headless `Sorting::Visualizer` enabled via `-DSORTING_NO_SFML` that records delta-compressed compare/swap/write steps and operation counters without modifying any `*_sort.cpp` files.
- **Minimal JSON Utilities (`web/json_util.h`)**: Header-only C++17 JSON parser and string escaper for API request/response handling.
- **Interactive Web UI (`web/index.html`, `web/styles.css`, `web/app.js`)**:
  - **Visualize view**: High-DPI HTML5 Canvas bar visualization (including negative value support with zero baseline), live Comparisons / Swaps / Writes / Native C++ Time metrics, Play/Pause, single-step forward/backward, checkpoint-backed timeline scrubbing, speed control, dataset presets (`Random`, `Nearly Sorted`, `Reversed`, `Few Unique`, `Mountain`), custom array input, Web Audio tone synthesis, dark/light theme toggle, and keyboard shortcuts.
  - **Compare & Benchmark view**: Synchronized side-by-side race between any two algorithms on the exact same dataset, plus a one-click benchmark chart and table across all 10 algorithms.
  - **Test Suite view**: Browser-accessible matrix runner for server-side C++ correctness verification against `std::sort`.
- **Makefile web targets**: Added `make web` (compiles `web_server`) and `make run-web` (builds and starts the local server).
- **`.gitignore`**: Ignores compiled executables (`mainsort`, `web_server`, `tests/sorting_tests`) and object files.

### Changed
- `Visualizer/visualizer.h`: Guarded the SFML definition with `#ifdef SORTING_NO_SFML` so the web backend compiles headlessly while keeping the SFML desktop visualizer unchanged.
- Updated `README.md`, `docs/architecture.md`, and `docs/usage.md` to document the Web UI, C++ REST backend, and new build targets.
- Untracked previously committed compiled binaries (`mainsort`, `tests/sorting_tests`) from Git.

## [1.0.0] - 2026-08-25

### Added
- SFML (v2 & v3 compatible) interactive desktop sorting visualizer (`mainsort.cpp`, `Visualizer/`).
- 10 C++17 sorting implementations (`Sorting.h`, `*_sort.cpp`): Insertion, Selection, Bubble, Merge, Quick, Shell, Heap, Counting, Cocktail, and Comb sort.
- Real-time comparison/swap highlighting, live statistics bar, and procedurally synthesized audio tones.
- Headless correctness test suite (`tests/sorting_tests.cpp`) validating all 10 algorithms against `std::sort`.
- Build system (`Makefile`) and initial documentation (`README.md`, `docs/architecture.md`, `docs/usage.md`).
