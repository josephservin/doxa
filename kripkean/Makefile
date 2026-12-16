# Kripkean -- GPT LLM in K + static C++ Apple Accelerate Tensor FFI.
#
# Static-first linking strategy on macOS (Darwin):
#   1. All C++ FFI objects are archived into build/libkripkean_ffi.a (ar rcs).
#   2. K modules compile to native .o object files via ../doxac/build/doxac -c.
#   3. The K runtime (../doxac/build/libdoxart.a) is linked statically.
#   4. LLVM's C++ runtime (libc++.a, libc++abi.a, libunwind.a) is linked
#      statically via -nostdlib++ when available, avoiding any dynamic
#      libc++.dylib / Homebrew .dylib dependency. Only macOS kernel/dyld-cache
#      libSystem.B.dylib and Accelerate.framework remain dynamic (as required
#      by macOS, which does not ship static libSystem.a).

# Toolchain resolution:
#   - Default (decoupled): uses installed doxac toolchain in K_PREFIX (~/.local)
#   - Live override:       pass K_HOME=../TheLang/doxac to test against an uninstalled doxac build
K_PREFIX ?= $(HOME)/.local

ifdef K_HOME
  KC      ?= $(K_HOME)/build/doxac
  DOXAC_LIB  ?= $(K_HOME)/lib
  DOXART_LIB ?= $(K_HOME)/build/libdoxart.a
  DOXART_INC ?= $(K_HOME)/runtime
else
  KC      ?= $(K_PREFIX)/bin/doxac
  DOXAC_LIB  ?= $(K_PREFIX)/share/doxa/lib
  DOXART_LIB ?= $(K_PREFIX)/lib/libdoxart.a
  DOXART_INC ?= $(K_PREFIX)/include/doxa
endif

LLVM_CONFIG ?= $(shell command -v llvm-config 2>/dev/null || echo /opt/homebrew/opt/llvm/bin/llvm-config)
LLVM_PREFIX := $(shell $(LLVM_CONFIG) --prefix 2>/dev/null)
LLVM_BIN    := $(shell $(LLVM_CONFIG) --bindir 2>/dev/null)
SDK_PATH    := $(shell xcrun --show-sdk-path 2>/dev/null)
MACOS_MIN   := $(shell xcrun --show-sdk-version 2>/dev/null)
ARCH        := $(shell uname -m)

ifneq ($(wildcard $(LLVM_BIN)/clang++),)
  CXX := $(LLVM_BIN)/clang++
else
  CXX := clang++
endif

TARGET_FLAGS := $(if $(MACOS_MIN),-target $(ARCH)-apple-macosx$(MACOS_MIN)) \
                $(if $(SDK_PATH),-isysroot $(SDK_PATH))

CXXFLAGS := -std=c++17 -O3 -Wall -Wno-unused-parameter $(TARGET_FLAGS) -I$(DOXART_INC) -Iffi

# Static C++ standard library archives if present in LLVM_PREFIX
STATIC_CXX_LIBS := $(wildcard $(LLVM_PREFIX)/lib/c++/libc++.a) \
                   $(wildcard $(LLVM_PREFIX)/lib/c++/libc++abi.a) \
                   $(wildcard $(LLVM_PREFIX)/lib/unwind/libunwind.a)

ifneq ($(words $(STATIC_CXX_LIBS)),0)
  STATIC_STDLIB_FLAGS := -nostdlib++ $(STATIC_CXX_LIBS)
else
  STATIC_STDLIB_FLAGS :=
endif

LDFLAGS := $(TARGET_FLAGS) $(STATIC_STDLIB_FLAGS) -Wl,-dead_strip -framework Accelerate

BUILD    := build
FFI_SRCS := $(wildcard ffi/*.cpp)
FFI_OBJS := $(patsubst ffi/%.cpp,$(BUILD)/ffi/%.o,$(FFI_SRCS))
FFI_LIB  := $(BUILD)/libkripkean_ffi.a

TESTS    := test_tensor test_tokenizer test_grad test_overfit test_agent_stream test_neuro_agent
BINS     := prep_data train finetune chat web neuro_agent

.PHONY: all test clean check-static corpus distill

all: $(TESTS:%=$(BUILD)/%) $(BINS:%=$(BUILD)/%)

$(FFI_LIB): $(FFI_OBJS)
	ar rcs $@ $^

$(BUILD)/ffi/%.o: ffi/%.cpp ffi/*.h
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/test_%: tests/test_%.k $(wildcard src/*.k) $(FFI_LIB) $(KC) $(DOXART_LIB)
	@mkdir -p $(BUILD)
	$(KC) -c -I src -I $(DOXAC_LIB) -o $@ $<
	$(CXX) $@.o $(FFI_LIB) $(DOXART_LIB) $(LDFLAGS) -o $@
	@rm -f $@.o

$(BUILD)/%: src/%.k $(wildcard src/*.k) $(FFI_LIB) $(KC) $(DOXART_LIB)
	@mkdir -p $(BUILD)
	$(KC) -c -I src -I $(DOXAC_LIB) -o $@ $<
	$(CXX) $@.o $(FFI_LIB) $(DOXART_LIB) $(LDFLAGS) -o $@
	@rm -f $@.o

test: $(TESTS:%=$(BUILD)/%)
	@for t in $(TESTS); do \
	  echo "=== running $$t ==="; \
	  ./$(BUILD)/$$t || exit 1; \
	done

check-static: all
	@for p in $(TESTS) $(BINS); do \
	  echo "=== dynamic dependencies of $(BUILD)/$$p ==="; \
	  otool -L $(BUILD)/$$p; \
	done

corpus:
	./scripts/build_corpus.sh

distill: build/finetune
	./scripts/distill_doxa.sh

clean:
	rm -rf $(BUILD)
