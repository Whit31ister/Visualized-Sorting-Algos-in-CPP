CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -pedantic -g
SFML_LIBS = -lsfml-graphics -lsfml-audio -lsfml-window -lsfml-system

ALGORITHM_SOURCES = bubble_sort.cpp cocktail_sort.cpp comb_sort.cpp \
	counting_sort.cpp heap_sort.cpp insertion_sort.cpp merge_sort.cpp \
	quick_sort.cpp selection_sort.cpp shell_sort.cpp
VISUALIZER_SOURCES = Visualizer/visualizer_assets.cpp \
	Visualizer/visualizer_core.cpp Visualizer/visualizer_events.cpp \
	Visualizer/visualizer_render.cpp
COMMON_SOURCES = $(ALGORITHM_SOURCES) $(VISUALIZER_SOURCES)
WEB_HEADERS = Sorting.h Visualizer/visualizer.h web/trace_visualizer.h web/json_util.h

.PHONY: all web run-web test clean

all: mainsort

mainsort: mainsort.cpp $(COMMON_SOURCES) Sorting.h Visualizer/visualizer.h
	$(CXX) $(CXXFLAGS) mainsort.cpp $(COMMON_SOURCES) -o $@ $(SFML_LIBS)

web_server: web/server.cpp $(ALGORITHM_SOURCES) $(WEB_HEADERS)
	$(CXX) $(CXXFLAGS) -DSORTING_NO_SFML -pthread web/server.cpp $(ALGORITHM_SOURCES) -o $@

web: web_server

run-web: web_server
	./web_server

tests/sorting_tests: tests/sorting_tests.cpp $(COMMON_SOURCES) Sorting.h Visualizer/visualizer.h
	$(CXX) $(CXXFLAGS) tests/sorting_tests.cpp $(COMMON_SOURCES) -o $@ $(SFML_LIBS)

test: tests/sorting_tests
	./tests/sorting_tests

clean:
	rm -f mainsort web_server tests/sorting_tests