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
# What the host builds the runtime with (see compiler/platform_description.lerta).
DESCRIPTION := runtime/$(HOST_SYSTEM).mk
include $(DESCRIPTION)
include runtime/mbedtls.mk

# Of libuv and of Mbed TLS, the description and the sources that it lists, and of Mbed TLS, its
# configuration, which is Lerta's own (see runtime/mbedtls.mk); not their other headers, which an
# update of a library changes with its sources (see make clean in CONTRIBUTING.md). And the flags
# that find the headers of Mbed TLS that the runtime includes.
LIBUV := $(DESCRIPTION) $(addprefix third_party/libuv/,$(LIBUV_SOURCES))
MBEDTLS_CONFIG := include/mbedtls/mbedtls_config.h tf-psa-crypto/include/psa/crypto_config.h
MBEDTLS := runtime/mbedtls.mk $(addprefix third_party/mbedtls/,$(MBEDTLS_SOURCES) $(MBEDTLS_CONFIG))
MBEDTLS_INCLUDE_FLAGS := $(addprefix -Ithird_party/mbedtls/,$(MBEDTLS_PUBLIC_INCLUDES))
# The host's: of platform_*.c, only those of its description.
RUNTIME_C := $(filter-out runtime/platform_%.c,$(wildcard runtime/*.c)) \
  $(addprefix runtime/,$(PLATFORM_SOURCES))
RUNTIME := $(wildcard runtime/*.c runtime/*.h runtime/*.mk)
# What tools/build.lerta is built from: itself, the compiler's modules and the site's, some of
# which it imports, and std, which minilerta reads. Not the version and the license notices, which
# two of those modules embed: the tool uses only their paths. The pattern is in double quotes, as
# make on Windows runs a command with no characters special to the shell without the shell, and
# its own splitting keeps single quotes as part of the pattern.
BUILD_TOOL_SOURCES := tools/build.lerta $(shell find tools/build compiler std site -name "*.lerta")

# The goals, which tools/build.lerta builds once the Makefile has built it from the seed: see
# CONTRIBUTING.md. Each runs it, as it finds what to make again itself.
# TARGETS is for test-targets, which runs the tests of the targets of test-targets.llit, or those
# alone, each where it says, and TARGET for the others, test-target among them, which runs the tests
# of that target here.
GOALS := all bin/lerta bin/test test test-bootstrap seed check format bench bench-http site site-serve \
  shim package test-targets test-target

$(GOALS): build/build$(HOST_EXE)
	@build/build $@ $(if $(TARGET),--target $(TARGET)) \
	  $(if $(call given,LLVM_DIR),--llvm-dir $(LLVM_DIR)) $(if $(call given,TARGETS),$(TARGETS))

# Whether the variable is given to make, as `make shim LLVM_DIR=<dir>`, rather than taken from the
# environment, where another tool may have it, as CMake has LLVM_DIR; for TARGETS, which every goal
# but test-targets refuses, so that one in the environment stops none.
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

build/seed.ll: seed/minilerta.ll build/host_llvm.sed
	sed -f build/host_llvm.sed seed/minilerta.ll > $@

# Links the IR $(1) into $(2) with the debug runtime, as the compiler's own unoptimized build does:
# clang compiles the IR far faster without optimization than the program loses running unoptimized,
# and each such program runs little.
link_debug = clang -Wno-override-module $(1) -D LERTA_DEBUG -Ithird_party/libuv/include \
  $(MBEDTLS_INCLUDE_FLAGS) $(RUNTIME_C) build/libuv/*.o build/mbedtls/*.o \
  $(addprefix -l,m $(LIBRARIES)) -o $(2)

build/minilerta$(HOST_EXE): build/seed.ll $(RUNTIME) build/libuv/built build/mbedtls/built
	$(call link_debug,build/seed.ll,$@)

build/libuv/built: $(LIBUV)
	@rm -rf build/libuv && mkdir -p build/libuv
	cd build/libuv && clang -c $(LIBUV_FLAGS) -I../../third_party/libuv/include \
	  -I../../third_party/libuv/src -w $(addprefix ../../third_party/libuv/,$(LIBUV_SOURCES))
	touch $@

# No two of its sources share a name, so their objects can share a directory.
build/mbedtls/built: $(MBEDTLS)
	@rm -rf build/mbedtls && mkdir -p build/mbedtls
	cd build/mbedtls && clang -c -w \
	  $(addprefix -I../../third_party/mbedtls/,$(MBEDTLS_PUBLIC_INCLUDES) $(MBEDTLS_PRIVATE_INCLUDES)) \
	  $(addprefix ../../third_party/mbedtls/,$(MBEDTLS_SOURCES))
	touch $@

build/build.ll: build/minilerta$(HOST_EXE) build/host_llvm.sed $(BUILD_TOOL_SOURCES)
	build/minilerta tools/build.lerta > $@.unfixed || { rm -f $@.unfixed; exit 1; }
	sed -f build/host_llvm.sed $@.unfixed > $@
	rm $@.unfixed

build/build$(HOST_EXE): build/build.ll $(RUNTIME) build/libuv/built build/mbedtls/built
	$(call link_debug,$<,$@)

clean:
	rm -rf build bin lib

.PHONY: $(GOALS) clean
