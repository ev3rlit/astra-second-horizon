OS := $(shell uname -s)
ARCH := $(shell uname -m)
CPPFLAGS += -Isrc/common
CXXFLAGS += -std=c++20 -O3 -ffast-math -fno-math-errno
ifeq ($(OS),Darwin)
  CXX := /usr/bin/clang++
  EMBREE := $(shell brew --prefix embree)
  OMP := $(shell brew --prefix libomp)
  TBB := $(shell brew --prefix tbb)
  CPPFLAGS += -I$(EMBREE)/include -I$(OMP)/include
  CXXFLAGS += -Xpreprocessor -fopenmp -Wno-c++11-narrowing
  LDFLAGS += -L$(EMBREE)/lib -L$(OMP)/lib -Wl,-rpath,$(EMBREE)/lib -Wl,-rpath,$(OMP)/lib
  LDLIBS += -lembree4 -lomp
  # Keep oneTBB's allocator mapped through process teardown. With dynamic
  # loading, Homebrew Embree workers can call scalable_aligned_free after
  # libtbbmalloc has already been unloaded.
  ifneq ($(wildcard $(TBB)/lib/libtbbmalloc.dylib),)
    LDLIBS += -L$(TBB)/lib -Wl,-needed-ltbbmalloc
  endif
  ifeq ($(ARCH),arm64)
    CXXFLAGS += -mcpu=native
    CPPFLAGS += -DASTRA_HAS_METAL
    EXTRA_OBJECTS := build/volume.o
    LDLIBS += -framework Foundation -framework Metal
  else
    CXXFLAGS += -march=native
  endif
else
  CXXFLAGS += -fopenmp -Wno-narrowing
  ifeq ($(ARCH),x86_64)
    CXXFLAGS += -march=native
  endif
  LDLIBS += -lembree4
endif
.PHONY: all check
all: build/shore build/film
build/%: src/%/main.cpp $(wildcard src/common/*.h src/shore/*.h src/film/*.h) $(EXTRA_OBJECTS) Makefile
	@mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(EXTRA_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

# Embed the same integrator as the CPU. Metal compiles the source on the target
# device, so a separate Xcode Metal toolchain is not required to build the film.
build/volume_source.inc: src/metal/volume.metal src/metal/volume_types.h src/common/atmosphere.h Makefile
	@mkdir -p build
	@{ echo 'R"astra('; sed -e '/^#include "volume_types.h"/r src/metal/volume_types.h' \
	    -e '/^#include "..\/common\/atmosphere.h"/r src/common/atmosphere.h' \
	    -e '/^#include "/d' $<; echo ')astra"'; } > $@

build/volume.o: src/metal/volume.mm src/metal/volume.h build/volume_source.inc
	$(CXX) -std=c++20 -O3 -fobjc-arc -Ibuild -c $< -o $@
check: all
	ASTRA_THREADS=2 ./build/shore --check
	ASTRA_THREADS=2 ./build/film --check
