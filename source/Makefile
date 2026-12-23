CXX ?= g++
CC ?= gcc
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
OUT ?= bin
LIBDIR ?= ../lib
RUNTIME_LINK = -L$(LIBDIR) -Wl,-rpath-link,$(LIBDIR)
RULES = native/world.cpp native/persistence.cpp
GAME = native/main.cpp native/landscape.cpp native/ui.cpp native/replay.cpp $(RULES) $(wildcard engine/*.cpp game/*.cpp)
HEADERS = $(wildcard native/*.hpp native/*.inc engine/*.hpp game/*.hpp)

.PHONY: all rules-check launcher
all: $(OUT)/earthmire

$(OUT)/earthmire: $(GAME) $(HEADERS)
	mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -ffile-prefix-map="$(CURDIR)"=. $(GAME) $(RUNTIME_LINK) -Wl,--build-id=sha1 -Wl,-rpath,'$$ORIGIN/../lib' -l:libSDL2-2.0.so.0 -l:libjson-c.so.5 -o $@

$(OUT)/rules-driver: tests/rules-driver.cpp $(RULES) $(HEADERS)
	mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -ffile-prefix-map="$(CURDIR)"=. $(RULES) tests/rules-driver.cpp $(RUNTIME_LINK) -Wl,-rpath,'$$ORIGIN/../lib' -l:libjson-c.so.5 -o $@

rules-check: $(OUT)/rules-driver
	node tests/native-parity.js "$(abspath $(OUT)/rules-driver)"

launcher: $(OUT)/Earthmire-launcher
$(OUT)/Earthmire-launcher: native/launcher.c
	mkdir -p $(OUT)
	$(CC) -std=c11 -Os -ffreestanding -fno-stack-protector -fno-pie -no-pie -nostdlib -static -s -Wall -Wextra -Wl,--build-id=sha1 -Wl,-z,noexecstack $< -o $@

$(OUT)/camera-check: tests/native-camera.cpp native/landscape.cpp native/world.cpp $(HEADERS)
	mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) tests/native-camera.cpp native/landscape.cpp native/world.cpp -o $@

$(OUT)/frame-benchmark: tests/frame-benchmark.cpp native/landscape.cpp $(RULES) $(HEADERS)
	mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) tests/frame-benchmark.cpp native/landscape.cpp $(RULES) $(RUNTIME_LINK) -Wl,-rpath,'$$ORIGIN/../lib' -l:libjson-c.so.5 -o $@

$(OUT)/measure-scale-frame: tests/measure-scale-frame.cpp native/landscape.cpp $(RULES) $(HEADERS)
	mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) tests/measure-scale-frame.cpp native/landscape.cpp $(RULES) $(RUNTIME_LINK) -Wl,-rpath,'$$ORIGIN/../lib' -l:libjson-c.so.5 -o $@

$(OUT)/roundtrip: tests/roundtrip.cpp $(RULES) $(HEADERS)
	mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) tests/roundtrip.cpp $(RULES) $(RUNTIME_LINK) -Wl,-rpath,'$$ORIGIN/../lib' -l:libjson-c.so.5 -o $@

$(OUT)/heat-check: tests/native-heat.cpp $(RULES) $(HEADERS)
	mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) tests/native-heat.cpp $(RULES) $(RUNTIME_LINK) -Wl,-rpath,'$$ORIGIN/../lib' -l:libjson-c.so.5 -o $@

$(OUT)/visible-check: tests/visible-materials.cpp native/landscape.cpp native/world.cpp $(HEADERS)
	mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) tests/visible-materials.cpp native/landscape.cpp native/world.cpp -o $@

$(OUT)/birch-size $(OUT)/cabin-opening: $(OUT)/%: tests/%.cpp native/landscape.cpp native/world.cpp $(HEADERS)
	mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) $< native/landscape.cpp native/world.cpp -o $@

$(OUT)/scale-visibility: tests/scale-visibility.cpp native/landscape.cpp $(RULES) $(HEADERS)
	mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) $< native/landscape.cpp $(RULES) $(RUNTIME_LINK) -Wl,-rpath,'$$ORIGIN/../lib' -l:libjson-c.so.5 -o $@

$(OUT)/scale-check: tests/native-scale.cpp $(RULES) $(HEADERS)
	mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) $< $(RULES) $(RUNTIME_LINK) -Wl,-rpath,'$$ORIGIN/../lib' -l:libjson-c.so.5 -o $@

.PHONY: verify
verify: rules-check $(OUT)/roundtrip $(OUT)/camera-check $(OUT)/heat-check $(OUT)/visible-check $(OUT)/birch-size $(OUT)/cabin-opening $(OUT)/scale-visibility $(OUT)/scale-check
	node --test test-world.js
	node tests/save-roundtrip.js "$(abspath $(OUT)/roundtrip)"
	$(OUT)/camera-check
	$(OUT)/heat-check
	$(OUT)/visible-check
	$(OUT)/birch-size
	$(OUT)/cabin-opening
	$(OUT)/scale-visibility ../evidence/first-supper-world.json
	$(OUT)/scale-check ../evidence/earned-world.json ../evidence/first-supper-world.json
