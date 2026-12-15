# Builds minilerta from the seed, the compiler's own LLVM IR, and with it tools/build.lerta, which
# builds the compiler, and checks and tests it. See CONTRIBUTING.md for the goals and
# docs/internals/architecture.md#bootstrap for the bootstrap. Written for GNU make 3.81, the one
# macOS has.

# The host's system, on which the compiler runs: macOS, Linux, or Windows, where make runs in the
# shell of Git for Windows, whose uname names MINGW64_NT-<version>, or in MSYS2's, MSYS_NT-<version>.
UNAME := $(shell uname -s)
HOST_SYSTEM := $(if $(filter Darwin,$(UNAME)),macos,$(if $(filter MINGW% MSYS%,$(UNAME)),windows,linux))
HOST_WINDOWS := $(filter windows,$(HOST_SYSTEM))
# What a program built for the host ends with; that shell runs it without.
HOST_EXE := $(if $(HOST_WINDOWS),.exe)
# Where the compilers that the build runs find the compiler's home, std's sources among them (see
# compiler/home.lerta): the repository, laid out as the home is, as minilerta, stage1 and the
# bootstrap's stages run before bin/lerta's lib/lerta is made, or away from it.
export LERTA_HOME := $(CURDIR)
# What the host builds libuv with (see compiler/platform_description.lerta).
DESCRIPTION := third_party/libuv_$(HOST_SYSTEM).mk
include $(DESCRIPTION)

# Of libuv, the description and the sources that it lists; not its headers, which an update of
# libuv changes with its sources (see make clean in CONTRIBUTING.md).
LIBUV := $(DESCRIPTION) $(addprefix third_party/libuv/,$(LIBUV_SOURCES))
# The runtime's C files that build/runtime compiles for the programs that minilerta builds: of
# platform_*.c, the host's own, as compiler/platform_description.lerta chooses it. Not crypto.c and
# tls.c, as none of the programs uses std:crypto or TLS, and no Mbed TLS is built for them.
RUNTIME_C := \
  $(filter-out runtime/platform_%.c runtime/crypto.c runtime/tls.c,$(wildcard runtime/*.c)) \
  runtime/platform_$(if $(HOST_WINDOWS),windows,posix).c
RUNTIME := $(wildcard runtime/*.c runtime/*.h) include/lerta.h
# What tools/build.lerta is built from: itself, the compiler's modules and the site's, some of
# which it imports, the description of Mbed TLS, which the compiler imports, and what minilerta
# reads: std's sources and tables, and libuv's descriptions. Not the version and the license
# notices, which two of those modules embed: the tool uses only their paths. The patterns are in
# double quotes, as make on Windows runs a command with no characters special to the shell without
# the shell, and its own splitting keeps single quotes as part of the pattern.
BUILD_TOOL_SOURCES := tools/build.lerta third_party/mbedtls.lerta $(wildcard third_party/libuv_*.mk) \
  $(shell find tools/build compiler site -name "*.lerta") \
  $(shell find std -name "*.lerta" -o -name "*.bin")

# The goals, which tools/build.lerta builds once the Makefile has built it from the seed: see
# CONTRIBUTING.md. Each runs it, as it finds what to make again itself.
# TARGETS is for test-targets, which runs the tests of the targets of test-targets.llit, or those
# alone, each where it says, and TARGET for the others, test-target among them, which runs the tests
# of that target here.
GOALS := all bin/lerta bin/test test test-bootstrap seed check format bench bench-http site site-serve \
  llvm package test-targets test-target

$(GOALS): build/build$(HOST_EXE)
	@build/build $@ $(if $(TARGET),--target $(TARGET)) \
	  $(if $(call given,LLVM_DIR),--llvm-dir $(LLVM_DIR)) $(if $(call given,NO_LLVM),--no-llvm) \
	  $(if $(call given,TARGETS),$(TARGETS))

# Whether the variable is given to make, as `make llvm LLVM_DIR=<dir>`, rather than taken from the
# environment, where another tool may have it, as CMake has LLVM_DIR; for TARGETS and NO_LLVM, which
# most goals refuse, so that one in the environment stops none.
given = $(filter command line,$(origin $(1)))

# Goals run one at a time, even under -j, as each run of build/build makes what it needs in build/
# and bin/, which another run would make at the same time.
.NOTPARALLEL:

# So that a failed rule, such as `minilerta ... > $@`, leaves no partial target that the next run
# would take as up to date.
.DELETE_ON_ERROR:

# Rewrites llvm.coro.end for the host's LLVM, and is empty when there is nothing to rewrite (see
# docs/internals/architecture.md#bootstrap). It is worked out again on each run, as clang may have
# changed, but replaced only when it differs, so that what depends on it is not made again for
# nothing.
CORO_END_PROBE = extern "C" void f(void *handle) { __builtin_coro_end(handle, 0); }
# The new one is written under a name of its own, as builds for several targets may run it at once.
build/host_llvm.sed: FORCE
	@mkdir -p build
	@new=$@.$$$$; \
	if echo '$(CORO_END_PROBE)' | clang -x c++ -std=c++20 -S -emit-llvm - -o - | grep -q '^declare void @llvm.coro.end('; then \
	  printf '%s\n' 's/^declare i1 @llvm\.coro\.end(/declare void @llvm.coro.end(/' \
	    's/%[^ ]* = call i1 @llvm\.coro\.end(/call void @llvm.coro.end(/' > $$new; \
	else : > $$new; fi; \
	if cmp -s $$new $@; then rm $$new; else mv $$new $@; fi

FORCE:

# The seed, an archive of minilerta's IR, named by its SHA-256, which seed.sha256 holds: downloaded
# from the release `seeds`, or copied from SEED_ARCHIVE, checked and unpacked into downloads/seed,
# which `make clean` keeps, marked by a file named by the hash (see
# docs/internals/architecture.md#bootstrap).
SEED := $(shell cat seed.sha256)
SEED_DIR := downloads/seed
SEED_MARK := $(SEED_DIR)/$(SEED)
SEED_URL := https://github.com/lerta-lang/lerta/releases/download/seeds/minilerta-$(SEED).tar.xz
SHA256 := $(if $(filter macos,$(HOST_SYSTEM)),shasum -a 256,sha256sum)

# The mark names the seed, so it needs no prerequisite: a new seed is a new mark.
$(SEED_MARK):
	@rm -rf $(SEED_DIR) && mkdir -p $(SEED_DIR)
	$(if $(SEED_ARCHIVE),cp '$(SEED_ARCHIVE)',curl -fsSL --retry 3 -o) $(SEED_DIR)/seed.tar.xz $(if $(SEED_ARCHIVE),,$(SEED_URL))
	@test "$$($(SHA256) $(SEED_DIR)/seed.tar.xz | cut -d ' ' -f 1)" = $(SEED) || \
	  { echo 'the seed does not match seed.sha256'; rm -rf $(SEED_DIR); exit 1; }
	tar -xJf $(SEED_DIR)/seed.tar.xz -C $(SEED_DIR)
	@rm $(SEED_DIR)/seed.tar.xz && touch $@

build/seed.ll: $(SEED_MARK) build/host_llvm.sed
	sed -f build/host_llvm.sed $(SEED_DIR)/minilerta.ll > $@

# Links the IR $(1) into $(2) with the debug runtime, as the compiler's own unoptimized build does:
# clang compiles the IR far faster without optimization than the program loses running unoptimized,
# and each such program runs little.
link_debug = clang -Wno-override-module $(1) build/runtime/*.o build/libuv/*.o \
  $(addprefix -l,m $(LIBUV_LIBRARIES)) -o $(2)

build/minilerta$(HOST_EXE): build/seed.ll build/runtime/built build/libuv/built
	$(call link_debug,build/seed.ll,$@)

# On the directory too, whose time a file added, removed or renamed changes, so that no object of a
# file gone stays to be linked.
build/runtime/built: $(RUNTIME) runtime
	@rm -rf build/runtime && mkdir -p build/runtime
	cd build/runtime && clang -c -D LERTA_DEBUG -I../../third_party/libuv/include \
	  $(addprefix ../../,$(RUNTIME_C))
	touch $@

build/libuv/built: $(LIBUV)
	@rm -rf build/libuv && mkdir -p build/libuv
	cd build/libuv && clang -c $(LIBUV_FLAGS) -I../../third_party/libuv/include \
	  -I../../third_party/libuv/src -w $(addprefix ../../third_party/libuv/,$(LIBUV_SOURCES))
	touch $@

build/build.ll: build/minilerta$(HOST_EXE) build/host_llvm.sed $(BUILD_TOOL_SOURCES)
	build/minilerta tools/build.lerta > $@.unfixed || { rm -f $@.unfixed; exit 1; }
	sed -f build/host_llvm.sed $@.unfixed > $@
	rm $@.unfixed

build/build$(HOST_EXE): build/build.ll build/runtime/built build/libuv/built
	$(call link_debug,$<,$@)

clean:
	rm -rf build bin lib

.PHONY: $(GOALS) clean
