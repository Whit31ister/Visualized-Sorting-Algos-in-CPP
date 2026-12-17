# Usage Guide

## Web UI (recommended for testing & benchmarking)

Build and launch the native C++17 web server:

```bash
make run-web
```

Optional flags:

```bash
./web_server --host 127.0.0.1 --port 8080 --web-dir ./web
```

Open **http://127.0.0.1:8080** in your browser. The web app provides three views:

1. **Visualize**: Pick any of the 10 algorithms (`1`–`9`, `0`), choose a preset (`Random`, `Nearly Sorted`, `Reversed`, `Few Unique`, `Mountain`) or enter a custom comma-separated array (including negative values), and control playback with Play/Pause (`Space`), step backward/forward (`←`/`→`), restart (`R`), shuffle (`N`), timeline scrubbing, speed control (`+`/`-`), and Web Audio sound (`M`).
2. **Compare & Benchmark**: Race any two algorithms side-by-side on the exact same dataset, or click **Benchmark All 10** to compare native C++ execution time (µs), comparisons, swaps, and writes across every algorithm.
3. **Test Suite**: Run all 10 C++ sorting implementations against `std::sort` across standard edge cases and an optional custom array directly from the browser.

## Start the SFML desktop visualizer

Install a C++17 compiler and SFML development libraries, then run:

```bash
make
./mainsort
```

The program opens at a 1600 by 1000 window. It starts on the selection screen, where the left side contains algorithm buttons and the right side contains data controls.

## Choose data

The visualizer supports arrays from 10 to 200 elements. Use the text field or the array-size slider to choose the size. The other sliders control:

- Animation delay: 0 to 200 milliseconds per update
- Minimum value: 0 to 200, constrained below the maximum
- Maximum value: 0 to 255, constrained above the minimum

Enable Random size to generate a different size between 10 and 200 for each new run. Enable Sound to hear separate tones for comparisons and swaps.

## Read the animation

Bars represent array values. During a run, blue highlights identify the active comparison and orange highlights identify a swap. Once the algorithm finishes, all bars turn green and the statistics panel freezes the elapsed time, comparison count, and swap count.

The delay changes animation speed, not the algorithm's result. A zero delay is useful for quickly observing the final statistics; a larger delay makes individual operations easier to follow.

## Runtime controls

| Key | Action |
| --- | --- |
| `Space` | Pause or resume |
| `R` | Restart the same input |
| `N` | Generate a new input |
| `M` | Toggle sound |
| `Up` / `+` | Reduce delay by 5 ms |
| `Down` / `-` | Increase delay by 5 ms |
| `B` | Return to algorithm selection after completion |
| `Escape` | Close the application |

You can also click Back after a completed run. Closing the window during a sort stops the algorithm cleanly.

## Run correctness checks

The test target does not create a visualizer window. It calls each sorting function with a null visualizer and compares the result with `std::sort` across edge cases and a deterministic randomized input:

```bash
make test
```