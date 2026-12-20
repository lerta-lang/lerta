#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

// Memory that programs share, which std:shared makes. Its mapping starts with a header that holds
// the size made, as a program that inherits it maps whole pages on Windows, and a mark that tells
// it from another file inherited as the stream; the bytes follow, at a cache line, as an item of
// them is aligned.
enum { HEADER_SIZE = 64 };

typedef struct {
  int64_t size;
  char mark[8];
} Header;

static const char MARK[8] = "LERTASHM";

typedef struct {
  int64_t size;
  uint8_t *mapping;
  int64_t mapped_size;
  int64_t file;
  char name[LERTA_SHARED_NAME_SIZE];
} Shared;

static Shared *shared_of(int64_t pointer) { return (Shared *)(intptr_t)pointer; }

static int64_t new_shared(int64_t size, uint8_t *mapping, int64_t mapped_size, int64_t file,
                          const char *name) {
  Shared *shared = lerta_checked_malloc(sizeof(Shared));
  *shared = (Shared){size, mapping, mapped_size, file, {0}};
  strncpy(shared->name, name, sizeof shared->name - 1);
  return (int64_t)(intptr_t)shared;
}

// 0 if the system cannot make it.
int64_t lerta_shared_new(int64_t size) {
  if (size > INT64_MAX - HEADER_SIZE) return 0;
  int64_t mapped_size = HEADER_SIZE + size;
  int64_t file;
  char name[LERTA_SHARED_NAME_SIZE];
  uint8_t *mapping = lerta_os_new_shared(mapped_size, &file, name);
  if (mapping == NULL) return 0;
  Header *header = (Header *)mapping;
  header->size = size;
  memcpy(header->mark, MARK, sizeof MARK);
  return new_shared(size, mapping, mapped_size, file, name);
}

static int64_t checked_shared(uint8_t *mapping, int64_t mapped_size, int64_t file,
                              const char *name) {
  const Header *header = (const Header *)mapping;
  bool marked = mapped_size >= HEADER_SIZE && memcmp(header->mark, MARK, sizeof MARK) == 0;
  int64_t size = marked ? header->size : -1;
  if (size < 0 || size > mapped_size - HEADER_SIZE) {
    lerta_os_drop_opened_shared(mapping, mapped_size, file);
    return 0;
  }
  int64_t kept = lerta_os_keep_shared(file);
  if (kept == -1) {
    lerta_os_drop_opened_shared(mapping, mapped_size, file);
    return 0;
  }
  return new_shared(size, mapping, mapped_size, kept, name);
}

// The memory that the program that ran this one shared with it by the name, or 0 if it cannot be
// mapped or its header lacks the mark or does not fit what is mapped, as another file would.
int64_t lerta_shared_inherit(const LertaString *name) {
  char *c_name = lerta_c_string(name);
  int64_t file;
  int64_t mapped_size;
  uint8_t *mapping = lerta_os_open_shared(c_name, &file, &mapped_size);
  int64_t shared = mapping == NULL ? 0 : checked_shared(mapping, mapped_size, file, c_name);
  free(c_name);
  return shared;
}
int64_t lerta_shared_size(int64_t pointer) { return shared_of(pointer)->size; }

int64_t lerta_shared_file(int64_t pointer) { return shared_of(pointer)->file; }

int64_t lerta_shared_address(int64_t pointer) {
  return (int64_t)(intptr_t)(shared_of(pointer)->mapping + HEADER_SIZE);
}

LertaString *lerta_shared_name(int64_t pointer) { return lerta_string_from_c(shared_of(pointer)->name); }

// The Floats of the array, from or to the address in shared memory, whose bounds std checks.
void lerta_shared_read_floats(int64_t address, LertaArray *into) {
  memcpy(into->items, (void *)(intptr_t)address, (size_t)into->length * sizeof(double));
}

void lerta_shared_write_floats(int64_t address, const LertaArray *items) {
  memcpy((void *)(intptr_t)address, items->items, (size_t)items->length * sizeof(double));
}

void lerta_shared_yield(void) { lerta_os_yield(); }

void lerta_shared_free(int64_t pointer) {
  Shared *shared = shared_of(pointer);
  lerta_os_close_shared(shared->mapping, shared->mapped_size, shared->file);
  free(shared);
}
