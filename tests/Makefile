CXX ?= c++
CXXFLAGS ?= -std=c++11 -O2 -Wall -Wextra -I../src -I..
LDFLAGS ?=

TAPE_SOURCES = main.cpp ../src/dsp/TapeEngine.cpp ../src/io/WavReel.cpp
PLEXUS_SOURCES = plexus_tests.cpp ../src/dsp/PlexusEngine.cpp
WOBBLE_SOURCES = wobble_tests.cpp ../src/dsp/WobbleEngine.cpp
MIMEO_SOURCES = mimeo_tests.cpp ../src/dsp/MimeoEngine.cpp

test: build-tests build-plexus-tests build-wobble-tests build-mimeo-tests
	./build-tests
	./build-plexus-tests
	./build-wobble-tests
	./build-mimeo-tests

build-tests: $(TAPE_SOURCES)
	$(CXX) $(CXXFLAGS) -o build-tests $(TAPE_SOURCES) $(LDFLAGS)

build-plexus-tests: $(PLEXUS_SOURCES)
	$(CXX) $(CXXFLAGS) -o build-plexus-tests $(PLEXUS_SOURCES) $(LDFLAGS)

build-wobble-tests: $(WOBBLE_SOURCES)
	$(CXX) $(CXXFLAGS) -o build-wobble-tests $(WOBBLE_SOURCES) $(LDFLAGS)

build-mimeo-tests: $(MIMEO_SOURCES)
	$(CXX) $(CXXFLAGS) -o build-mimeo-tests $(MIMEO_SOURCES) $(LDFLAGS)

clean:
	rm -f build-tests build-plexus-tests build-wobble-tests build-mimeo-tests

.PHONY: test clean
