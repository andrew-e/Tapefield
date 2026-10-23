CXX ?= c++
CXXFLAGS ?= -std=c++11 -O2 -Wall -Wextra -I../src
LDFLAGS ?=

SOURCES = render_reelweave.cpp ../src/dsp/TapeEngine.cpp ../src/io/WavReel.cpp
HEADERS = $(wildcard ../src/dsp/*.hpp) $(wildcard ../src/io/*.hpp)

render_reelweave: $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ $(SOURCES) $(LDFLAGS)

render_plexweave: render_plexweave.cpp ../src/dsp/PlexusEngine.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ render_plexweave.cpp ../src/dsp/PlexusEngine.cpp $(LDFLAGS)

clean:
	rm -f render_reelweave render_plexweave

.PHONY: clean
