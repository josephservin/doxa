# doxac -- the Doxa compiler, formerly kc (a lambdaProlog-style logic language with pi-calculus
# processes, compiled with LLVM). Requires LLVM >= 21 (tested with 23.1).

LLVM_CONFIG ?= $(shell command -v llvm-config 2>/dev/null || echo /opt/homebrew/opt/llvm/bin/llvm-config)
LLVM_BIN    := $(shell $(LLVM_CONFIG) --bindir)
# Homebrew clang guesses the SDK from the OS version and can miss (e.g. macOS 27
# with no MacOSX27.sdk), so pass the active SDK explicitly. It is part of CXX
# because kc also embeds CXX (KC_CXX) to link the programs it compiles.
SDK_PATH    := $(shell xcrun --show-sdk-path 2>/dev/null)
CXX         := $(LLVM_BIN)/clang++$(if $(SDK_PATH), -isysroot $(SDK_PATH))
MACOS_MIN   := $(shell xcrun --show-sdk-version 2>/dev/null)

BUILD  := build
ROOT   := $(abspath .)
PREFIX ?= $(HOME)/.local

KC_SOURCES = $(shell find src -name '*.cpp')
KC_HEADERS = $(shell find src -name '*.h')
KC_OBJ     = $(patsubst src/%.cpp,$(BUILD)/src/%.o,$(KC_SOURCES))
KC_CXXFLAGS = $(shell $(LLVM_CONFIG) --cxxflags) -Isrc -g -O1 -Wall -Wno-unused-parameter \
              -DKC_RUNTIME_LIB='"$(ROOT)/$(BUILD)/libkrt.a"' -DKC_LIB_DIR='"$(ROOT)/lib"' \
              -DKC_CXX='"$(CXX)"' -DKC_MACOS_MIN='"$(MACOS_MIN)"'
KC_LDFLAGS  = $(shell $(LLVM_CONFIG) --ldflags --system-libs --libs core native passes target)

RT_SOURCES  = $(wildcard runtime/*.cpp)
RT_OBJ      = $(patsubst %.cpp,$(BUILD)/%.o,$(RT_SOURCES))
RT_CXXFLAGS = -std=c++17 -O2 -g -Wall

.PHONY: all clean test install

all: $(BUILD)/doxac $(BUILD)/kc $(BUILD)/libkrt.a

$(BUILD)/doxac: $(KC_OBJ)
	$(CXX) $^ $(KC_LDFLAGS) -o $@

# kc is kept as an alias of doxac so that existing scripts keep working
$(BUILD)/kc: $(BUILD)/doxac
	ln -sf doxac $@

$(BUILD)/libkrt.a: $(RT_OBJ)
	ar rcs $@ $^

$(BUILD)/runtime/%.o: runtime/%.cpp runtime/*.h
	@mkdir -p $(dir $@)
	$(CXX) $(RT_CXXFLAGS) -c $< -o $@

$(BUILD)/src/%.o: src/%.cpp $(KC_HEADERS)
	@mkdir -p $(dir $@)
	$(CXX) $(KC_CXXFLAGS) -c $< -o $@

test: all
	./tests/run.sh

install: all
	@mkdir -p "$(PREFIX)/bin" "$(PREFIX)/lib" "$(PREFIX)/include/kc" "$(PREFIX)/share/kc/lib"
	install -m 755 "$(BUILD)/doxac" "$(PREFIX)/bin/doxac"
	ln -sf doxac "$(PREFIX)/bin/kc"
	install -m 644 "$(BUILD)/libkrt.a" "$(PREFIX)/lib/libkrt.a"
	install -m 644 runtime/*.h "$(PREFIX)/include/kc/"
	install -m 644 lib/*.k "$(PREFIX)/share/kc/lib/"
	@for f in lib/*.doxa; do [ -e "$$f" ] && install -m 644 "$$f" "$(PREFIX)/share/kc/lib/"; done; true
	@echo "Installed doxac toolchain to $(PREFIX)"

clean:
	rm -rf $(BUILD)
