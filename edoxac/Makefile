# edoxac -- the Edoxa compiler (a lambdaProlog-style logic language with pi-calculus
# processes, compiled with LLVM). Requires LLVM >= 21 (tested with 23.1).

# in PATH, else the newest of the Debian and Ubuntu packages (llvm-NN-dev), else Homebrew's
LLVM_CONFIG ?= $(shell command -v llvm-config 2>/dev/null || ls -d /usr/lib/llvm-*/bin/llvm-config 2>/dev/null | sort -t- -k2 -n | tail -1 | grep . || echo /opt/homebrew/opt/llvm/bin/llvm-config)
LLVM_BIN    := $(shell $(LLVM_CONFIG) --bindir)
# Homebrew clang guesses the SDK from the OS version and can miss (e.g. macOS 27
# with no MacOSX27.sdk), so pass the active SDK explicitly. It is part of CXX
# because edoxac also embeds CXX (EDOXAC_CXX) to link the programs it compiles.
SDK_PATH    := $(shell xcrun --show-sdk-path 2>/dev/null)
CXX         := $(LLVM_BIN)/clang++$(if $(SDK_PATH), -isysroot $(SDK_PATH))
MACOS_MIN   ?= $(shell xcrun --show-sdk-version 2>/dev/null)
# for a package (make dist): the macOS that the LLVM library was built for, the
# oldest on which a edoxac that contains it can run
LLVM_MACOS  := $(shell otool -l "$$($(LLVM_CONFIG) --libdir)/libLLVMSupport.a" 2>/dev/null | awk '/minos/ { print $$2; exit }')
ifneq ($(SDK_PATH),)
CXX += -mmacosx-version-min=$(MACOS_MIN)
endif

BUILD  := build
PREFIX ?= $(HOME)/.local

EDOXAC_SOURCES = $(shell find src -name '*.cpp')
EDOXAC_HEADERS = $(shell find src -name '*.h')
EDOXAC_OBJ     = $(patsubst src/%.cpp,$(BUILD)/src/%.o,$(EDOXAC_SOURCES))
EDOXAC_CXXFLAGS = $(shell $(LLVM_CONFIG) --cxxflags) -Isrc -g -O1 -Wall -Wno-unused-parameter \
              -DEDOXAC_CXX='"$(CXX)"' -DEDOXAC_DSYMUTIL='"$(LLVM_BIN)/dsymutil"' -DEDOXAC_MACOS_MIN='"$(MACOS_MIN)"'
, := ,
# STATIC_LLVM=1: LLVM, and what it needs that the system lacks, are put into
# edoxac, which then runs where LLVM is not installed
ifeq ($(STATIC_LLVM),1)
EDOXAC_LDFLAGS  = $(shell $(LLVM_CONFIG) --ldflags) $(shell $(LLVM_CONFIG) --link-static --libs core native passes target) \
                 $(shell sh tools/static-libs.sh $(LLVM_CONFIG)) $(if $(SDK_PATH),-Wl$(,)-dead_strip_dylibs,-Wl$(,)--as-needed)
else
EDOXAC_LDFLAGS  = $(shell $(LLVM_CONFIG) --ldflags --system-libs --libs core native passes target)
endif

RT_SOURCES  = $(wildcard runtime/*.cpp)
RT_OBJ      = $(patsubst %.cpp,$(BUILD)/%.o,$(RT_SOURCES))
# frame pointers: the debugger follows them to where a process waits
RT_CXXFLAGS = -std=c++17 -O2 -g -Wall -fno-omit-frame-pointer

.PHONY: all clean test test-cli test-debugger test-install test-dist install dist

all: $(BUILD)/edoxac $(BUILD)/libedoxart.a $(BUILD)/edoxa

$(BUILD)/edoxac: $(EDOXAC_OBJ)
	$(CXX) $^ $(EDOXAC_LDFLAGS) -o $@

$(BUILD)/libedoxart.a: $(RT_OBJ)
	ar rcs $@ $^

$(BUILD)/edoxa: tools/edoxa_cli.edoxa lib/toml.edoxa $(BUILD)/edoxac $(BUILD)/libedoxart.a
	$(BUILD)/edoxac tools/edoxa_cli.edoxa -o $@

$(BUILD)/runtime/%.o: runtime/%.cpp runtime/*.h
	@mkdir -p $(dir $@)
	$(CXX) $(RT_CXXFLAGS) -c $< -o $@

$(BUILD)/src/%.o: src/%.cpp $(EDOXAC_HEADERS)
	@mkdir -p $(dir $@)
	$(CXX) $(EDOXAC_CXXFLAGS) -c $< -o $@

test: all
	sh tests/run.sh
	sh tests/cli.sh
	sh tests/ffi.sh
	sh tests/extern.sh
	sh tests/explain.sh
	sh tests/ecosystem.sh

test-cli: all
	sh tests/cli.sh

test-debugger: all
	./tests/debugger.sh

test-install: all
	./tests/install.sh

install: all
	@mkdir -p "$(PREFIX)/bin" "$(PREFIX)/lib" "$(PREFIX)/include/edoxa" "$(PREFIX)/share/edoxa/lib" "$(PREFIX)/share/edoxa/debug"
	install -m 755 debug/edoxa-lldb "$(PREFIX)/bin/edoxa-lldb"
	install -m 644 debug/edoxa_lldb.py "$(PREFIX)/share/edoxa/debug/"
	install -m 755 "$(BUILD)/edoxac" "$(PREFIX)/bin/edoxac"
	install -m 755 "$(BUILD)/edoxa" "$(PREFIX)/bin/edoxa"
	install -m 644 "$(BUILD)/libedoxart.a" "$(PREFIX)/lib/libedoxart.a"
	install -m 644 runtime/*.h "$(PREFIX)/include/edoxa/"
	install -m 644 lib/*.edoxa "$(PREFIX)/share/edoxa/lib/"
	install -m 644 lib/*.c lib/*.h "$(PREFIX)/share/edoxa/lib/"
	@echo "Installed edoxac, edoxa, and edoxa-lldb in $(PREFIX)/bin, which should be in your PATH"

# A package for other computers of the same system and processor:
# build/edoxa-<version>-<system>-<processor>.tar.gz. Unpacked anywhere, its bin
# works without LLVM; it links programs with the c++ of the system.
VERSION   ?= $(shell git describe --tags --always --dirty 2>/dev/null || echo dev)
DIST_NAME := edoxa-$(VERSION)-$(shell uname -s | tr A-Z a-z)-$(shell uname -m)
DIST_DIR  := $(BUILD)/dist
DIST_VARS := BUILD=$(DIST_DIR)/build STATIC_LLVM=1 $(if $(LLVM_MACOS),MACOS_MIN=$(LLVM_MACOS))
dist:
	$(MAKE) $(DIST_VARS) all
	$(MAKE) -s $(DIST_VARS) install PREFIX="$(abspath $(DIST_DIR)/$(DIST_NAME))"
	strip -S "$(DIST_DIR)/$(DIST_NAME)/bin/edoxac"
	cp README.md "$(DIST_DIR)/$(DIST_NAME)/"
	tar czf "$(BUILD)/$(DIST_NAME).tar.gz" -C "$(DIST_DIR)" "$(DIST_NAME)"
	@echo "Package: $(BUILD)/$(DIST_NAME).tar.gz"

test-dist: dist
	./tests/dist.sh "$(BUILD)/$(DIST_NAME).tar.gz"

clean:
	rm -rf $(BUILD)
