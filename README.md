# Visualized Sorting Algorithms in C++

An interactive sorting visualizer with both a **native SFML desktop app** and a **C++17-backed Web UI (`SortLab`)** that turns 10 common sorting algorithms into a live, measurable animation. Choose an algorithm, tune or enter custom data sets, compare algorithms side-by-side, and run correctness tests directly through the C++ implementations.

## Included algorithms

1. Insertion sort
2. Selection sort
3. Bubble sort
4. Merge sort
5. Quick sort
6. Shell sort
7. Heap sort
8. Counting sort
9. Cocktail sort
10. Comb sort

The visualizer highlights compared and swapped bars, reports elapsed time and operation counts, and can play short tones for comparisons and swaps.

## Requirements

- A C++17 compiler (`g++` / `clang++`)
- **For the Web UI (`web_server`)**: No extra libraries required (uses POSIX sockets + `<thread>`, no SFML or display server needed)
- **For the Desktop SFML App (`mainsort`)**: SFML 2 or SFML 3 development libraries (`Graphics`, `Audio`, `Window`, `System`) and a desktop environment capable of opening an SFML window

On Debian or Ubuntu, install the usual development package with:

```bash
sudo apt install g++ libsfml-dev
```

## Build and run

### Web UI (C++ backend + browser frontend)

From the project directory:

```bash
make run-web
```

Or build and run with custom options:

```bash
make web
./web_server --host 127.0.0.1 --port 8080
```

Then open **http://127.0.0.1:8080** in your browser. The web interface includes:

- **Visualize**: Interactive playback (Play/Pause, step forward/backward, timeline scrubbing, speed control), dataset presets, custom array input (including negatives), synthesized Web Audio tones, and real native C++ execution times.
- **Compare & Benchmark**: Synchronized side-by-side algorithm race on the exact same dataset, plus a one-click benchmark chart and table across all 10 algorithms.
- **Test Suite**: Server-side correctness checks verifying all 10 C++ algorithms against `std::sort`.

### Desktop SFML App

From the project directory:

```bash
make
./mainsort
```

The executable opens the SFML algorithm selection screen. All targets build with strict warnings (`-Wall -Wextra -pedantic`) and C++17.

To run the non-graphical correctness checks for every algorithm:

```bash
make test
```

To remove generated binaries and object files:

```bash
make clean
```

## Controls

### Selection screen

- Press `1` through `9`, or `0`, to choose an algorithm.
- Click the array size field to type a size from 10 to 200.
- Drag the sliders to set array size, animation delay, minimum value, and maximum value.
- Toggle random array sizes and sound with the buttons.
- Press `Escape` to close the application.

### Visualization screen

- `Space`: pause or resume
- `R`: restart the current array
- `N`: generate a new array
- `M`: toggle sound
- `Up` / `+`: decrease animation delay
- `Down` / `-`: increase animation delay
- `B`, or click the Back button after a run finishes: return to selection
- Close the window or press `Escape` to exit

## How it works

Each algorithm implements the same function shape:

```cpp
void algorithm(std::vector<int>& values, Sorting::Visualizer* visualizer = nullptr);
```

The optional visualizer keeps the algorithms independently testable. When present, an algorithm reports comparisons, swaps, and array updates to the visualizer. When passed `nullptr`, it performs a normal in-memory sort, which is how the test suite validates correctness.

The application generates a shuffled array, copies it as the restart state, dispatches the selected algorithm, and then waits for a restart, randomize, or back request.

More detail is available in [docs/usage.md](docs/usage.md), [docs/architecture.md](docs/architecture.md), and [CHANGELOG.md](CHANGELOG.md).

## Project layout

```text
.
├── mainsort.cpp                 # SFML desktop entry point and menu dispatch
├── Sorting.h                    # Shared sorting API
├── *_sort.cpp                   # 10 C++ sorting implementations
├── Visualizer/                  # SFML rendering, input, audio, and statistics
├── web/                         # Native C++17 HTTP server, trace recorder, and web UI
│   ├── server.cpp               # POSIX-socket HTTP/1.1 + REST API backend
│   ├── trace_visualizer.h       # Headless delta-compressed Sorting::Visualizer
│   ├── json_util.h              # Minimal JSON parser and string escaper
│   ├── index.html               # Web UI markup
│   ├── styles.css               # Dark/light responsive styling
│   └── app.js                   # Canvas visualizer, race mode, benchmark & test UI
├── tests/sorting_tests.cpp      # Deterministic correctness checks
├── docs/                        # Usage and architecture documentation
├── CHANGELOG.md                 # Release history
└── Makefile                     # Build (desktop + web), test, and clean commands
```

## License

See [LICENSE](LICENSE).