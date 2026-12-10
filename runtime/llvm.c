// The compiler's LLVM (shim/llvm.cpp), a library that the compiler loads only when it builds, so
// that its other commands start without it, in ../lib/lerta from the executable's directory.
#include <stdlib.h>
#include <string.h>

#include "internal.h"
#include "uv.h"

#if defined(_WIN32)
// With backslashes, as libuv loads it with LOAD_WITH_ALTERED_SEARCH_PATH, which takes no others.
#define LIBRARY_PATH "..\\lib\\lerta\\liblerta_llvm.dll"
#elif defined(__APPLE__)
#define LIBRARY_PATH "../lib/lerta/liblerta_llvm.dylib"
#else
#define LIBRARY_PATH "../lib/lerta/liblerta_llvm.so"
#endif

typedef const char *(*VersionFunction)(void);
typedef char *(*CompileFunction)(int64_t count, const char *const *ir_paths,
                                 const char *const *object_paths, const char *triple,
                                 const char *cpu, const char *features, bool optimize);
typedef int (*CompileFilesFunction)(int64_t count, const int64_t *arg_counts,
                                    const char *const *args);
typedef int (*LinkFunction)(int64_t count, const char *const *args);
typedef void (*FreeFunction)(char *text);

static struct {
  bool tried;
  bool loaded;
  char *path;
  VersionFunction version;
  CompileFunction compile;
  CompileFilesFunction compile_files;
  LinkFunction link;
  FreeFunction free;
} llvm;

// The library's path, which the caller frees, or NULL if the executable's is not known.
static char *library_path(void) {
  char *executable = lerta_os_executable();
  if (executable == NULL) return NULL;
  char *end = executable + strlen(executable);
  while (end > executable && !lerta_os_is_separator(end[-1])) end--;
  size_t dir_length = (size_t)(end - executable);
  char *path = lerta_checked_malloc(dir_length + sizeof(LIBRARY_PATH));
  memcpy(path, executable, dir_length);
  memcpy(path + dir_length, LIBRARY_PATH, sizeof(LIBRARY_PATH));
  free(executable);
  return path;
}

static bool found(uv_lib_t *library, const char *name, void **function) {
  return uv_dlsym(library, name, function) == 0;
}

// Writes to stderr why the library that is there cannot be loaded, so that a build without it, by
// clang, does not hide that.
static void report_unloadable(const char *path, uv_lib_t *library) {
  const char *reason = uv_dlerror(library);
  const char *parts[] = {"lerta: cannot load ", path, ": ", reason, "\n"};
  for (size_t i = 0; i < sizeof parts / sizeof *parts; i++) {
    lerta_os_write(2, (const uint8_t *)parts[i], (int64_t)strlen(parts[i]));
  }
}

// Loads the library the first time; whether it is loaded. A library that is missing counts as none.
// One that lacks a function stays open, as the process ends soon.
static bool load(void) {
  if (llvm.tried) return llvm.loaded;
  llvm.tried = true;
  char *path = library_path();
  if (path == NULL) return false;
  LertaFileStatus status;
  static uv_lib_t library;
  if (lerta_os_stat(path, &status) == 1) {
    llvm.loaded = uv_dlopen(path, &library) == 0 &&
                  found(&library, "lerta_llvm_version", (void **)&llvm.version) &&
                  found(&library, "lerta_llvm_compile", (void **)&llvm.compile) &&
                  found(&library, "lerta_llvm_compile_files", (void **)&llvm.compile_files) &&
                  found(&library, "lerta_llvm_link", (void **)&llvm.link) &&
                  found(&library, "lerta_llvm_free", (void **)&llvm.free);
    if (!llvm.loaded) report_unloadable(path, &library);
  }
  if (llvm.loaded) {
    llvm.path = path;
  } else {
    free(path);
  }
  return llvm.loaded;
}

// The directory that holds the library, or NULL if there is none.
LertaString *lerta_llvm_dir(void) {
  if (!load()) return NULL;
  const char *end = llvm.path + strlen(llvm.path);
  while (end > llvm.path && !lerta_os_is_separator(end[-1])) end--;
  return lerta_string_from_bytes((const uint8_t *)llvm.path, (int64_t)(end - llvm.path));
}

// What `clang --version` of the library's LLVM prints first, or NULL if there is no library.
LertaString *lerta_llvm_version(void) {
  return load() ? lerta_string_from_c(llvm.version()) : NULL;
}

// See lerta_llvm_compile of shim/llvm.cpp: NULL if all succeed, else the first error. The library
// must be loaded.
LertaString *lerta_llvm_compile(const LertaArray *ir_paths, const LertaArray *object_paths,
                                const LertaString *triple, const LertaString *cpu,
                                const LertaString *features, bool optimize) {
  char **c_ir_paths = lerta_c_strings(ir_paths);
  char **c_object_paths = lerta_c_strings(object_paths);
  char *c_triple = lerta_c_string(triple);
  char *c_cpu = lerta_c_string(cpu);
  char *c_features = lerta_c_string(features);
  char *error = llvm.compile(ir_paths->length, (const char *const *)c_ir_paths,
                             (const char *const *)c_object_paths, c_triple, c_cpu, c_features,
                             optimize);
  lerta_free_c_strings(c_ir_paths);
  lerta_free_c_strings(c_object_paths);
  free(c_triple);
  free(c_cpu);
  free(c_features);
  if (error == NULL) return NULL;
  LertaString *result = lerta_string_from_c(error);
  llvm.free(error);
  return result;
}

// See lerta_llvm_compile_files of shim/llvm.cpp: whether all succeed. The library must be loaded.
bool lerta_llvm_compile_files(const LertaArray *arg_counts, const LertaArray *args) {
  char **c_args = lerta_c_strings(args);
  int code = llvm.compile_files(arg_counts->length, (const int64_t *)arg_counts->items,
                                (const char *const *)c_args);
  lerta_free_c_strings(c_args);
  return code == 0;
}

// See lerta_llvm_link of shim/llvm.cpp: whether the link succeeds. The library must be loaded.
bool lerta_llvm_link(const LertaArray *args) {
  char **c_args = lerta_c_strings(args);
  int code = llvm.link(args->length, (const char *const *)c_args);
  lerta_free_c_strings(c_args);
  return code == 0;
}
