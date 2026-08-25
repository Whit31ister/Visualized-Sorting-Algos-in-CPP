# Visualized Sorting Algorithms in C++

An interactive SFML application that turns common sorting algorithms into a live, measurable animation. Choose an algorithm, tune the data set, and watch comparisons and swaps happen in real time.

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

- A C++17 compiler
- SFML 2 or SFML 3 development libraries: Graphics, Audio, Window, and System
- A desktop environment capable of opening an SFML window

On Debian or Ubuntu, install the usual development package with:

```bash
sudo apt install g++ libsfml-dev
```

## Build and run

From the project directory:

```bash
make
./mainsort
```

The executable opens the algorithm selection screen. The default build uses strict warnings (`-Wall -Wextra -pedantic`) and C++17.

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

More detail is available in [docs/usage.md](docs/usage.md) and [docs/architecture.md](docs/architecture.md).

## Project layout

```text
.
├── mainsort.cpp                 # Application entry point and menu dispatch
├── Sorting.h                    # Shared sorting API
├── *_sort.cpp                   # Sorting implementations
├── Visualizer/                  # SFML rendering, input, audio, and statistics
├── tests/sorting_tests.cpp      # Deterministic correctness checks
├── docs/                        # Usage and architecture documentation
└── Makefile                     # Build, test, and clean commands
```

## License

See [LICENSE](LICENSE).