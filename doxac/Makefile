# doxac -- the Doxa compiler (a lambdaProlog-style logic language with pi-calculus
# processes, compiled with LLVM). Requires LLVM >= 21 (tested with 23.1).

LLVM_CONFIG ?= $(shell command -v llvm-config 2>/dev/null || echo /opt/homebrew/opt/llvm/bin/llvm-config)
LLVM_BIN    := $(shell $(LLVM_CONFIG) --bindir)
# Homebrew clang guesses the SDK from the OS version and can miss (e.g. macOS 27
# with no MacOSX27.sdk), so pass the active SDK explicitly. It is part of CXX
# because doxac also embeds CXX (DOXAC_CXX) to link the programs it compiles.
SDK_PATH    := $(shell xcrun --show-sdk-path 2>/dev/null)
CXX         := $(LLVM_BIN)/clang++$(if $(SDK_PATH), -isysroot $(SDK_PATH))
MACOS_MIN   := $(shell xcrun --show-sdk-version 2>/dev/null)

BUILD  := build
PREFIX ?= $(HOME)/.local

DOXAC_SOURCES = $(shell find src -name '*.cpp')
DOXAC_HEADERS = $(shell find src -name '*.h')
DOXAC_OBJ     = $(patsubst src/%.cpp,$(BUILD)/src/%.o,$(DOXAC_SOURCES))
DOXAC_CXXFLAGS = $(shell $(LLVM_CONFIG) --cxxflags) -Isrc -g -O1 -Wall -Wno-unused-parameter \
              -DDOXAC_CXX='"$(CXX)"' -DDOXAC_DSYMUTIL='"$(LLVM_BIN)/dsymutil"' -DDOXAC_MACOS_MIN='"$(MACOS_MIN)"'
DOXAC_LDFLAGS  = $(shell $(LLVM_CONFIG) --ldflags --system-libs --libs core native passes target)

RT_SOURCES  = $(wildcard runtime/*.cpp)
RT_OBJ      = $(patsubst %.cpp,$(BUILD)/%.o,$(RT_SOURCES))
# frame pointers: the debugger follows them to where a process waits
RT_CXXFLAGS = -std=c++17 -O2 -g -Wall -fno-omit-frame-pointer

.PHONY: all clean test test-debugger test-install install

all: $(BUILD)/doxac $(BUILD)/libdoxart.a

$(BUILD)/doxac: $(DOXAC_OBJ)
	$(CXX) $^ $(DOXAC_LDFLAGS) -o $@

$(BUILD)/libdoxart.a: $(RT_OBJ)
	ar rcs $@ $^

$(BUILD)/runtime/%.o: runtime/%.cpp runtime/*.h
	@mkdir -p $(dir $@)
	$(CXX) $(RT_CXXFLAGS) -c $< -o $@

$(BUILD)/src/%.o: src/%.cpp $(DOXAC_HEADERS)
	@mkdir -p $(dir $@)
	$(CXX) $(DOXAC_CXXFLAGS) -c $< -o $@

test: all
	sh tests/run.sh

test-debugger: all
	./tests/debugger.sh

test-install: all
	./tests/install.sh

install: all
	@mkdir -p "$(PREFIX)/bin" "$(PREFIX)/lib" "$(PREFIX)/include/doxa" "$(PREFIX)/share/doxa/lib" "$(PREFIX)/share/doxa/debug"
	install -m 755 debug/doxa-lldb "$(PREFIX)/bin/doxa-lldb"
	install -m 644 debug/doxa_lldb.py "$(PREFIX)/share/doxa/debug/"
	install -m 755 "$(BUILD)/doxac" "$(PREFIX)/bin/doxac"
	install -m 644 "$(BUILD)/libdoxart.a" "$(PREFIX)/lib/libdoxart.a"
	install -m 644 runtime/*.h "$(PREFIX)/include/doxa/"
	install -m 644 lib/*.doxa "$(PREFIX)/share/doxa/lib/"
	@echo "Installed doxac and doxa-lldb in $(PREFIX)/bin, which should be in your PATH"

clean:
	rm -rf $(BUILD)
