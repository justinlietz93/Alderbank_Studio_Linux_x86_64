CXX ?= g++
CC ?= gcc
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
N = ../source/native
SHARED = $(N)/ui.cpp $(N)/world.cpp $(N)/persistence.cpp
SOURCES = main.cpp landscape.cpp replay.cpp $(SHARED)
DEPS = $(wildcard *.hpp *.inc $(N)/*.hpp ../source/engine/*.hpp)
.PHONY: all check
all: ../bin/studio ../Alderbank-Studio

../bin/studio: $(SOURCES) $(DEPS)
	$(CXX) $(CXXFLAGS) -I$(N) -ffile-prefix-map="$(CURDIR)"=. $(SOURCES) -L../lib -Wl,-rpath-link,../lib -Wl,-rpath,'$$ORIGIN/../lib' -l:libSDL2-2.0.so.0 -l:libjson-c.so.5 -o $@.new
	mv $@.new $@

../Alderbank-Studio: launcher.c
	$(CC) -std=c11 -Os -ffreestanding -fno-stack-protector -fno-pie -no-pie -nostdlib -static -s -Wall -Wextra -Wl,--build-id=sha1 -Wl,-z,noexecstack $< -o $@.new
	mv $@.new $@
check: all
	python3 -B check.py
