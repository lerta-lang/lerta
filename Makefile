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

# Of libuv, the host's description, the headers, and the sources that it lists.
LIBUV_HEADERS := $(shell find third_party/libuv/include third_party/libuv/src -name '*.h')
LIBUV := $(DESCRIPTION) $(LIBUV_HEADERS) $(addprefix third_party/libuv/,$(LIBUV_SOURCES))
# Of Mbed TLS, its description, the headers, and the sources that it lists; and the flags that find
# the headers that the runtime includes.
MBEDTLS_HEADERS := $(shell find third_party/mbedtls -name '*.h')
MBEDTLS := runtime/mbedtls.mk $(MBEDTLS_HEADERS) $(addprefix third_party/mbedtls/,$(MBEDTLS_SOURCES))
MBEDTLS_INCLUDE_FLAGS := $(addprefix -Ithird_party/mbedtls/,$(MBEDTLS_PUBLIC_INCLUDES))
# The host's: of platform_*.c, only those of its description.
RUNTIME_C := $(filter-out runtime/platform_%.c,$(wildcard runtime/*.c)) \
  $(addprefix runtime/,$(PLATFORM_SOURCES))
RUNTIME := $(wildcard runtime/*.c runtime/*.h runtime/*.mk)
# What tools/build.lerta is built from: itself, the compiler's modules and the site's, some of
# which it imports, and std, which minilerta reads. Not the version and the license notices, which
# two of those modules embed: the tool uses only their paths.
BUILD_TOOL_SOURCES := tools/build.lerta $(shell find tools/build compiler std site -name '*.lerta')

# The goals, which tools/build.lerta builds once the Makefile has built it from the seed: see
# CONTRIBUTING.md. Each runs it, as it finds what to make again itself.
GOALS := all bin/lerta bin/test test test-bootstrap seed check format bench bench-http site site-serve

$(GOALS): build/build$(HOST_EXE)
	@build/build $@ $(if $(TARGET),--target $(TARGET))

# The targets of test-targets.llit, or those of TARGETS alone, each where it says, and the tests of
# the target TARGET here, which test-targets runs wherever it runs one (see CONTRIBUTING.md).
test-targets: build/build$(HOST_EXE)
	$(if $(TARGET),$(error make test-targets takes TARGETS, not TARGET))
	@build/build test-targets $(TARGETS)

test-target: build/build$(HOST_EXE)
	$(if $(TARGET),,$(error make test-target needs TARGET))
	@build/build test-target $(TARGET)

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

# The compiler's LLVM (shim/llvm.cpp), which the compiler loads from where it looks for it, if it
# is there (see runtime/llvm.c), built with the LLVM that LLVM_CONFIG names, and its clang and lld,
# which LLD_PREFIX holds, only when asked. It links with their shared libraries, as Homebrew has lld
# in no other form.
LLVM_CONFIG := llvm-config
LLD_PREFIX = $(shell $(LLVM_CONFIG) --prefix)
SHIM := $(if $(HOST_WINDOWS),bin/liblerta_llvm.dll,lib/lerta/liblerta_llvm.$(if $(filter macos,$(HOST_SYSTEM)),dylib,so))

# The runtime that the shim links with, which LLVM's own clang compiles: the runtime cache of a build
# of each kind, without the objects of the standard modules that the build keeps there too, with its
# name and what `clang --version` prints, by which the compiler tells one of other sources.
SHIM_RUNTIME := $(dir $(SHIM))runtime
SHIM_RUNTIME_KINDS := debug release release-checked
SHIM_CACHE := build/shim-cache

shim: $(SHIM) $(SHIM_RUNTIME)/built

# After the shim, which the probe builds load, and whose LLVM must be the clang's.
$(SHIM_RUNTIME)/built: bin/lerta$(HOST_EXE) $(SHIM)
	rm -rf $(SHIM_RUNTIME) $(SHIM_CACHE)
	echo > build/shim-probe.lerta
	bindir=$$($(LLVM_CONFIG) --bindir) || exit 1; \
	for kind in $(SHIM_RUNTIME_KINDS); do \
	  case $$kind in debug) flags= ;; release) flags=-O ;; *) flags='-O --memory-checks' ;; esac; \
	  PATH="$$bindir:$$PATH" LERTA_CACHE_DIR=$(SHIM_CACHE)/$$kind \
	    bin/lerta build build/shim-probe.lerta -o build/shim-probe $$flags && \
	  mkdir -p $(SHIM_RUNTIME)/$$kind && \
	  cached=$$(echo $(SHIM_CACHE)/$$kind/runtime-*) && \
	  cp $$cached/* $(SHIM_RUNTIME)/$$kind/ && \
	  rm -f $(SHIM_RUNTIME)/$$kind/module-*.o && \
	  printf %s "$$(basename $$cached)" > $(SHIM_RUNTIME)/$$kind/name.txt && \
	  "$$bindir/clang" --version > $(SHIM_RUNTIME)/$$kind/clang_version.txt || exit 1; \
	done
	rm -rf $(SHIM_CACHE) build/shim-probe build/shim-probe.lerta
	touch $@

$(SHIM): shim/llvm.cpp
	@mkdir -p $(dir $@)
	$(CXX) -shared -fvisibility=hidden $(shell $(LLVM_CONFIG) --cxxflags) -I$(LLD_PREFIX)/include \
	  $< -o $@ $(shell $(LLVM_CONFIG) --ldflags) -L$(LLD_PREFIX)/lib \
	  -llldMachO -llldELF -llldCommon -lclang-cpp $(shell $(LLVM_CONFIG) --link-shared --libs) \
	  -Wl,-rpath,$(shell $(LLVM_CONFIG) --libdir) -Wl,-rpath,$(LLD_PREFIX)/lib

clean:
	rm -rf build bin lib

.PHONY: $(GOALS) test-targets test-target shim clean
