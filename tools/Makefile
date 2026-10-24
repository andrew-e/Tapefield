CXX ?= c++
CXXFLAGS ?= -std=c++11 -O2 -Wall -Wextra -I../src
LDFLAGS ?=

SOURCES = render_reelweave.cpp ../src/dsp/TapeEngine.cpp ../src/io/WavReel.cpp
HEADERS = $(wildcard ../src/dsp/*.hpp) $(wildcard ../src/io/*.hpp)

render_reelweave: $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ $(SOURCES) $(LDFLAGS)

render_plexweave: render_plexweave.cpp ../src/dsp/PlexusEngine.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ render_plexweave.cpp ../src/dsp/PlexusEngine.cpp $(LDFLAGS)

render_spectraweave: render_spectraweave.cpp ../src/dsp/SpectralEngine.cpp ../src/io/SpectralArrayWav.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ render_spectraweave.cpp ../src/dsp/SpectralEngine.cpp ../src/io/SpectralArrayWav.cpp $(LDFLAGS)

render_quadfilterweave: render_quadfilterweave.cpp ../src/dsp/QuadPeakEngine.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ render_quadfilterweave.cpp ../src/dsp/QuadPeakEngine.cpp $(LDFLAGS)

render_jumbleweave: render_jumbleweave.cpp ../src/dsp/JumblerEngine.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ render_jumbleweave.cpp ../src/dsp/JumblerEngine.cpp $(LDFLAGS)

clean:
	rm -f render_reelweave render_plexweave render_spectraweave render_quadfilterweave render_jumbleweave

.PHONY: clean
