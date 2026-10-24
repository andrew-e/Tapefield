CXX ?= c++
CXXFLAGS ?= -std=c++11 -O2 -Wall -Wextra -I../src -I..
LDFLAGS ?=

TAPE_SOURCES = main.cpp ../src/dsp/TapeEngine.cpp ../src/io/WavReel.cpp
PLEXUS_SOURCES = plexus_tests.cpp ../src/dsp/PlexusEngine.cpp
WOBBLE_SOURCES = wobble_tests.cpp ../src/dsp/WobbleEngine.cpp
MIMEO_SOURCES = mimeo_tests.cpp ../src/dsp/MimeoEngine.cpp
SPECTRA_SOURCES = spectraweave_tests.cpp ../src/dsp/SpectralEngine.cpp ../src/io/SpectralArrayWav.cpp
QUAD_SOURCES = quadfilterweave_tests.cpp ../src/dsp/QuadPeakEngine.cpp
JUMBLE_SOURCES = jumbleweave_tests.cpp ../src/dsp/JumblerEngine.cpp

test: build-tests build-plexus-tests build-wobble-tests build-mimeo-tests build-spectra-tests build-quad-tests build-jumble-tests
	./build-tests
	./build-plexus-tests
	./build-wobble-tests
	./build-mimeo-tests
	./build-spectra-tests
	./build-quad-tests
	./build-jumble-tests

build-tests: $(TAPE_SOURCES)
	$(CXX) $(CXXFLAGS) -o build-tests $(TAPE_SOURCES) $(LDFLAGS)

build-plexus-tests: $(PLEXUS_SOURCES)
	$(CXX) $(CXXFLAGS) -o build-plexus-tests $(PLEXUS_SOURCES) $(LDFLAGS)

build-wobble-tests: $(WOBBLE_SOURCES)
	$(CXX) $(CXXFLAGS) -o build-wobble-tests $(WOBBLE_SOURCES) $(LDFLAGS)

build-mimeo-tests: $(MIMEO_SOURCES)
	$(CXX) $(CXXFLAGS) -o build-mimeo-tests $(MIMEO_SOURCES) $(LDFLAGS)

build-spectra-tests: $(SPECTRA_SOURCES)
	$(CXX) $(CXXFLAGS) -o build-spectra-tests $(SPECTRA_SOURCES) $(LDFLAGS)

build-quad-tests: $(QUAD_SOURCES)
	$(CXX) $(CXXFLAGS) -o build-quad-tests $(QUAD_SOURCES) $(LDFLAGS)

build-jumble-tests: $(JUMBLE_SOURCES)
	$(CXX) $(CXXFLAGS) -o build-jumble-tests $(JUMBLE_SOURCES) $(LDFLAGS)

clean:
	rm -f build-tests build-plexus-tests build-wobble-tests build-mimeo-tests build-spectra-tests build-quad-tests build-jumble-tests

.PHONY: test clean
