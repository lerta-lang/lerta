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
# is there (see runtime/llvm.c), built only when asked, with the static libraries of LLVM, clang and
# lld in LLVM_DIR: by default those of the archive of lerta-lang/llvm-prebuilt for the host, or for
# TARGET, downloaded once and checked against tools/llvm-prebuilt.sha256. For the host, it is built
# in lib/lerta, beside bin/lerta; for another TARGET that runs on the host, in build/shim/TARGET, as
# a release holds it: lib/lerta, and bin/lerta, the compiler for TARGET, which makes its runtime.
# `make shim-root` prints where.
LLVM_PREBUILT := 23.1.7-1
HOST_ARCH := $(patsubst x86_64,amd64,$(patsubst aarch64,arm64,$(patsubst i%86,i386,$(shell uname -m))))
HOST_TARGET := $(HOST_SYSTEM)-$(HOST_ARCH)
SHIM_TARGET := $(or $(TARGET),$(HOST_TARGET))
LLVM_ARCHIVE := llvm-$(firstword $(subst -, ,$(LLVM_PREBUILT)))-$(SHIM_TARGET)
# Named after the release, so that another one is downloaded.
LLVM_DIR := build/llvm-$(LLVM_PREBUILT)-$(SHIM_TARGET)
LLVM_CONFIG := $(LLVM_DIR)/bin/llvm-config$(HOST_EXE)
HOST_MACOS := $(filter macos,$(HOST_SYSTEM))
SHIM_ARCH := $(lastword $(subst -, ,$(SHIM_TARGET)))
SHIM_ROOT := $(if $(filter $(HOST_TARGET),$(SHIM_TARGET)),.,build/shim/$(SHIM_TARGET))
SHIM_COMPILER := $(SHIM_ROOT)/bin/lerta$(HOST_EXE)
# The goal that makes the compiler for SHIM_TARGET: bin/lerta for the host, and for another target,
# bin/lerta-TARGET, which the recipe copies.
SHIM_COMPILER_GOAL := $(if $(filter .,$(SHIM_ROOT)),bin/lerta$(HOST_EXE),all)
SHIM_DIR := $(SHIM_ROOT)/lib/lerta
SHIM := $(SHIM_DIR)/liblerta_llvm.$(if $(HOST_WINDOWS),dll,$(if $(HOST_MACOS),dylib,so))

# The runtime that the shim links with, which LLVM's own clang compiles: the runtime cache of a build
# of each kind, without the objects of the standard modules that the build keeps there too, with its
# name and what `clang --version` prints, by which the compiler tells one of other sources.
SHIM_RUNTIME := $(SHIM_DIR)/runtime
SHIM_RUNTIME_KINDS := debug release release-checked
SHIM_CACHE := build/shim-cache
# For macOS, the SDK, which LLVM's clang, unlike Xcode's, does not find by itself, and an old macOS
# for the runtime, and so for the modules, whose triple is the runtime's, rather than the one that
# makes it: no newer than the macOS that a program's link takes, the one it is built on.
SHIM_MACOS_ENV := $(if $(HOST_MACOS),SDKROOT="$$(xcrun --show-sdk-path)" MACOSX_DEPLOYMENT_TARGET=11.0)
SHIM_LICENSE := $(SHIM_DIR)/LICENSE-LLVM.txt

# For Windows, where the shim links with what llvm-mingw has, which the compiler's clang is, and its
# clang compiles the runtime: its mingw-w64 libraries, as the sysroot that the shim gives clang's
# driver, with the configuration of that clang, and compiler-rt's builtins, in the resource
# directory that it gives it (see system_link_flags in compiler/llvm.lerta). Looked for only by the
# goals of the shim, as the shell is slow there, in the form `C:/...` that make takes too.
ifneq ($(and $(HOST_WINDOWS),$(filter shim,$(MAKECMDGOALS))),)
MINGW_DIR := $(or $(shell clang=$$(command -v clang) && cd "$${clang%/*}/.." && pwd -W), \
  $(error make shim needs llvm-mingw's clang on the PATH))
endif
MINGW_ARCH := $(patsubst amd64,x86_64,$(patsubst i386,i686,$(patsubst arm64,aarch64,$(SHIM_ARCH))))
MINGW_TRIPLE := $(MINGW_ARCH)-w64-mingw32
SHIM_MINGW := $(if $(HOST_WINDOWS),$(SHIM_DIR)/mingw/built)
# Which llvm-mingw it is, rewritten only when that changes, so that what comes of it is made again.
MINGW_ID := $(if $(HOST_WINDOWS),build/mingw-$(SHIM_TARGET).txt)
# The clang that compiles the runtime: the archive's, which LLVM_DIR holds, or llvm-mingw's.
SHIM_CLANG_DIR := $(if $(HOST_WINDOWS),$(MINGW_DIR),$(LLVM_DIR))/bin

shim: $(SHIM) $(SHIM_RUNTIME)/built $(SHIM_LICENSE) $(SHIM_MINGW)

$(SHIM_LICENSE): $(LLVM_CONFIG)
	@mkdir -p $(dir $@)
	cp $(LLVM_DIR)/LICENSE.TXT $@

$(MINGW_ID): FORCE
	@mkdir -p $(dir $@)
	@id="$(MINGW_DIR) $$($(MINGW_DIR)/bin/clang --version | head -1)"; \
	[ "$$(cat $@ 2>/dev/null)" = "$$id" ] || printf '%s' "$$id" > $@

# With mingw-w64's licenses, in share/mingw32; compiler-rt's is LLVM's.
$(SHIM_DIR)/mingw/built: $(MINGW_ID)
	rm -rf $(SHIM_DIR)/mingw $(SHIM_DIR)/clang
	mkdir -p $(SHIM_DIR)/mingw/$(MINGW_TRIPLE)/share $(SHIM_DIR)/clang/lib/windows
	cp -R $(MINGW_DIR)/$(MINGW_TRIPLE)/lib $(SHIM_DIR)/mingw/$(MINGW_TRIPLE)/
	cp -R $(MINGW_DIR)/$(MINGW_TRIPLE)/share/mingw32 $(SHIM_DIR)/mingw/$(MINGW_TRIPLE)/share/
	cp $(MINGW_DIR)/bin/$(MINGW_ARCH)-w64-windows-gnu.cfg $(SHIM_DIR)/mingw/clang.cfg
	cp $(MINGW_DIR)/bin/mingw32-common.cfg $(SHIM_DIR)/mingw/
	builtins=$$($(MINGW_DIR)/bin/clang -print-resource-dir)/lib/windows && \
	  cp $$builtins/libclang_rt.builtins-$(patsubst i686,i386,$(MINGW_ARCH)).a $(SHIM_DIR)/clang/lib/windows/
	touch $@

shim-root:
	@echo $(SHIM_ROOT)

# Extracted aside and moved into place, so that an extraction cut short is done again.
$(LLVM_CONFIG):
	rm -rf build/llvm-download
	mkdir -p build/llvm-download
	curl -sSfL -o build/llvm-download/$(LLVM_ARCHIVE).tar.xz \
	  https://github.com/lerta-lang/llvm-prebuilt/releases/download/$(LLVM_PREBUILT)/$(LLVM_ARCHIVE).tar.xz
	cd build/llvm-download && grep ' $(LLVM_ARCHIVE).tar.xz$$' ../../tools/llvm-prebuilt.sha256 | \
	  $(if $(HOST_MACOS),shasum -a 256,sha256sum) -c -
	@# On Windows, Git's tar makes a symbolic link, as ld.lld.exe, by copying its target, which fails
	@# when the target comes later in the archive; a shortcut it makes in any order, and the shim
	@# uses none of those programs.
	MSYS=winsymlinks:lnk tar xf build/llvm-download/$(LLVM_ARCHIVE).tar.xz -C build/llvm-download
	rm -rf $(LLVM_DIR)
	mv build/llvm-download/$(LLVM_ARCHIVE) $(LLVM_DIR)
	rm -rf build/llvm-download
	touch $@

# After the shim, which the probe builds load, and whose LLVM must be the clang's. Only the runtime
# that a probe caches matters, which it caches before it links: the link of an optimized one may
# fail, as it needs the LTO of the system's linker, GNU ld's plugin or Xcode's libLTO, which the
# archive's LLVM lacks. Its output is shown only if the runtime is not there. Made again when what
# the runtime is, and so its name, may change: its sources, the compiler's, or llvm-mingw.
$(SHIM_RUNTIME)/built: $(SHIM) $(RUNTIME) $(BUILD_TOOL_SOURCES) $(MINGW_ID) | $(SHIM_COMPILER_GOAL)
	rm -rf $(SHIM_RUNTIME) $(SHIM_CACHE)
	$(if $(filter .,$(SHIM_ROOT)),,mkdir -p $(dir $(SHIM_COMPILER)) && cp bin/lerta-$(TARGET)$(HOST_EXE) $(SHIM_COMPILER))
	echo > build/shim-probe.lerta
	bindir=$$(cd $(SHIM_CLANG_DIR) && pwd) || exit 1; \
	clang_major=$$("$$bindir/clang" --version | sed -n '1s/.*version \([0-9]*\).*/\1/p'); \
	llvm_major=$$($(LLVM_CONFIG) --version | cut -d. -f1); \
	[ "$$clang_major" = "$$llvm_major" ] || \
	  { echo "the clang in $$bindir is of LLVM $$clang_major, not $$llvm_major as the shim" >&2; exit 1; }; \
	for kind in $(SHIM_RUNTIME_KINDS); do \
	  case $$kind in debug) flags= ;; release) flags=-O ;; *) flags='-O --memory-checks' ;; esac; \
	  PATH="$$bindir:$$PATH" LERTA_CACHE_DIR=$(SHIM_CACHE)/$$kind $(SHIM_MACOS_ENV) \
	    $(SHIM_COMPILER) build build/shim-probe.lerta -o build/shim-probe $$flags > build/shim-probe.log 2>&1 \
	    || [ -n "$$flags" ] || { cat build/shim-probe.log; exit 1; }; \
	  cached=$$(echo $(SHIM_CACHE)/$$kind/runtime-*); \
	  [ -d "$$cached" ] || { cat build/shim-probe.log; exit 1; }; \
	  mkdir -p $(SHIM_RUNTIME)/$$kind && \
	  cp $$cached/* $(SHIM_RUNTIME)/$$kind/ && \
	  rm -f $(SHIM_RUNTIME)/$$kind/module-*.o && \
	  printf %s "$$(basename $$cached)" > $(SHIM_RUNTIME)/$$kind/name.txt && \
	  "$$bindir/clang" --version > $(SHIM_RUNTIME)/$$kind/clang_version.txt || exit 1; \
	done
	rm -rf $(SHIM_CACHE) build/shim-probe build/shim-probe.lerta build/shim-probe.log
	touch $@

# How the shim links, with lld's linker for the host (see shim/llvm.cpp): on Linux with GNU ld, which
# finds what each static library needs in the others only in a group, and with the C++ library
# inside, as systems differ in theirs; on Windows with llvm-mingw's clang for SHIM_TARGET, with its
# C++ library inside, as no system has it; on macOS with the system's.
comma := ,
HOST_LINUX := $(filter linux,$(HOST_SYSTEM))
SHIM_CXX := $(if $(HOST_WINDOWS),$(MINGW_ARCH)-w64-mingw32-clang++,$(CXX))
SHIM_CODE_FLAGS := $(if $(HOST_WINDOWS),,-fPIC) $(if $(HOST_LINUX),$(if $(filter i386,$(SHIM_ARCH)),-m32))
SHIM_LLD := $(if $(HOST_WINDOWS),-llldMinGW -llldCOFF,$(if $(HOST_MACOS),-llldMachO,-llldELF))
SHIM_GROUP_START := $(if $(HOST_LINUX),-Wl$(comma)--start-group)
SHIM_GROUP_END := $(if $(HOST_LINUX),-Wl$(comma)--end-group)
SHIM_LINK_FLAGS := $(if $(HOST_WINDOWS),-lversion -static -Wl$(comma)--gc-sections,$(if $(HOST_MACOS),-Wl$(comma)-dead_strip, \
  -static-libstdc++ -static-libgcc -Wl$(comma)--exclude-libs$(comma)ALL -Wl$(comma)--gc-sections \
  -Wl$(comma)-z$(comma)defs))
# With all of clang's libraries, as its driver needs some that only the linker can tell.
$(SHIM): shim/llvm.cpp $(LLVM_CONFIG)
	@mkdir -p $(dir $@)
	$(SHIM_CXX) -shared -fvisibility=hidden $(SHIM_CODE_FLAGS) $$($(LLVM_CONFIG) --cxxflags) $< -o $@ \
	  -L$(LLVM_DIR)/lib $(SHIM_GROUP_START) $(SHIM_LLD) -llldCommon $(LLVM_DIR)/lib/libclang*.a \
	  $$($(LLVM_CONFIG) --link-static --libs) $(SHIM_GROUP_END) \
	  $$($(LLVM_CONFIG) --link-static --system-libs) $(SHIM_LINK_FLAGS)

clean:
	rm -rf build bin lib

.PHONY: $(GOALS) test-targets test-target shim shim-root clean FORCE
