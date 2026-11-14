# Build the three Game of Life variants.
# ARCH is opt-in because the login node and the compute nodes are not
# guaranteed to be the same CPU. Set ARCH=-march=native when you know they are.

CXX      ?= g++
MPICXX   ?= mpic++
ARCH     ?=
CXXFLAGS ?= -O3 -funroll-loops -std=c++11 $(ARCH)

all: gol_serial gol_openmp gol_mpi

gol_serial: gol_serial.cpp gol_common.hpp
	$(CXX) $(CXXFLAGS) -o $@ $<

gol_openmp: gol_openmp.cpp gol_common.hpp
	$(CXX) $(CXXFLAGS) -fopenmp -o $@ $<

gol_mpi: gol_mpi.cpp gol_common.hpp
	$(MPICXX) $(CXXFLAGS) -fopenmp -o $@ $<

clean:
	rm -f gol_serial gol_openmp gol_mpi *.gol *.gif

.PHONY: all clean
