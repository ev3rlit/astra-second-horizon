OS := $(shell uname -s)
ARCH := $(shell uname -m)
CPPFLAGS += -Isrc/common
CXXFLAGS += -std=c++20 -O3 -ffast-math -fno-math-errno
ifeq ($(OS),Darwin)
  CXX := /usr/bin/clang++
  EMBREE := $(shell brew --prefix embree)
  OMP := $(shell brew --prefix libomp)
  CPPFLAGS += -I$(EMBREE)/include -I$(OMP)/include
  CXXFLAGS += -Xpreprocessor -fopenmp -Wno-c++11-narrowing
  LDFLAGS += -L$(EMBREE)/lib -L$(OMP)/lib -Wl,-rpath,$(EMBREE)/lib -Wl,-rpath,$(OMP)/lib
  LDLIBS += -lembree4 -lomp
  ifeq ($(ARCH),arm64)
    CXXFLAGS += -mcpu=native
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
build/%: src/%/main.cpp $(wildcard src/common/*.h src/shore/*.h src/film/*.h) Makefile
	@mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDFLAGS) $(LDLIBS) -o $@
check: all
	ASTRA_THREADS=2 ./build/shore --check
	ASTRA_THREADS=2 ./build/film --check
