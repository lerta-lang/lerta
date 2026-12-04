// For the timeout of the fetches that building a chain makes (see lerta_os_trusts_chain).
#define CERT_CHAIN_PARA_HAS_EXTRA_FIELDS

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <uv.h>
#include <windows.h>
#include <wincrypt.h>

#include "internal.h"

// Both return NULL on failure; the caller frees the result.
static wchar_t *to_utf16(const char *utf8) {
  int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, NULL, 0);
  if (length == 0) return NULL;
  wchar_t *utf16 = lerta_checked_malloc((size_t)length * sizeof(wchar_t));
  MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, utf16, length);
  return utf16;
}

static char *to_utf8(const wchar_t *utf16) {
  int length = WideCharToMultiByte(CP_UTF8, 0, utf16, -1, NULL, 0, NULL, NULL);
  if (length == 0) return NULL;
  char *utf8 = lerta_checked_malloc((size_t)length);
  WideCharToMultiByte(CP_UTF8, 0, utf16, -1, utf8, length, NULL, NULL);
  return utf8;
}

// Calls `call` with both texts as UTF-16, freeing them after; false if either is not valid UTF-8.
static bool with_utf16(const char *a, const char *b, bool (*call)(wchar_t *a, wchar_t *b)) {
  wchar_t *wide_a = to_utf16(a);
  wchar_t *wide_b = to_utf16(b);
  bool result = wide_a != NULL && wide_b != NULL && call(wide_a, wide_b);
  free(wide_a);
  free(wide_b);
  return result;
}

static LONG CALLBACK on_exception(EXCEPTION_POINTERS *exception) {
  if (exception->ExceptionRecord->ExceptionCode == EXCEPTION_STACK_OVERFLOW) {
    lerta_panic("stack overflow");
  }
  return EXCEPTION_CONTINUE_SEARCH;
}

// A failure of either call is ignored, as on POSIX: the program still runs, and only the report
// of an overflow is lost.
void lerta_stack_init(void) {
  ULONG guarantee = 1 << 16;
  SetThreadStackGuarantee(&guarantee);
  AddVectoredExceptionHandler(1, on_exception);
}

// The arguments are kept for the life of the process, so they are never freed.
void lerta_os_arguments(int *argc, char ***argv) {
  wchar_t **wide_arguments = CommandLineToArgvW(GetCommandLineW(), argc);
  if (wide_arguments == NULL) lerta_panic("cannot read the arguments");
  char **arguments = lerta_checked_calloc((size_t)*argc + 1, sizeof(char *));
  for (int i = 0; i < *argc; i++) {
    arguments[i] = to_utf8(wide_arguments[i]);
    if (arguments[i] == NULL) lerta_panic("cannot read the arguments");
  }
  LocalFree(wide_arguments);
  *argv = arguments;
}

// A write to a blocking pipe may succeed with nothing written, as on Windows 11 under load: it is
// tried again after a short wait rather than in a spin. Only a failed write fails, as one to a pipe
// whose reader has closed it.
static bool write_all(HANDLE handle, const uint8_t *bytes, int64_t length) {
  while (length > 0) {
    DWORD chunk = (DWORD)lerta_io_chunk(length);
    DWORD written;
    if (!WriteFile(handle, bytes, chunk, &written, NULL)) return false;
    if (written == 0) Sleep(1);
    bytes += written;
    length -= written;
  }
  return true;
}

static HANDLE standard_handle(int fd) {
  return GetStdHandle(fd == 1 ? STD_OUTPUT_HANDLE : STD_ERROR_HANDLE);
}

static bool is_console(HANDLE handle) {
  DWORD mode;
  return GetConsoleMode(handle, &mode);
}

// How many bytes at the end begin a UTF-8 character that the next bytes would complete.
static int incomplete_tail(const uint8_t *bytes, int64_t length) {
  for (int back = 1; back <= 3 && back <= length; back++) {
    uint8_t byte = bytes[length - back];
    bool is_continuation = (byte & 0xC0) == 0x80;
    if (!is_continuation) {
      // 0xC0, 0xC1 and the bytes above 0xF4 begin no character, so they are shown at once.
      bool is_lead = byte >= 0xC2 && byte <= 0xF4;
      int needed = !is_lead ? 1 : byte >= 0xF0 ? 4 : byte >= 0xE0 ? 3 : 2;
      return needed > back ? back : 0;
    }
  }
  return 0;
}

// For each of stdout (1) and stderr (2), the start of a character that its last write to a
// console ended in, which the next write completes.
static uint8_t console_tails[3][3];
static int console_tail_lengths[3];

static bool write_console(int fd, HANDLE console, const uint8_t *bytes, int64_t length) {
  int tail_length = console_tail_lengths[fd];
  if (length > INT_MAX - tail_length) return false;
  int total = tail_length + (int)length;
  char *text = lerta_checked_malloc((size_t)total + 1);
  memcpy(text, console_tails[fd], (size_t)tail_length);
  memcpy(text + tail_length, bytes, (size_t)length);
  int complete = total - incomplete_tail((const uint8_t *)text, total);
  console_tail_lengths[fd] = total - complete;
  memcpy(console_tails[fd], text + complete, (size_t)(total - complete));
  int wide_length = MultiByteToWideChar(CP_UTF8, 0, text, complete, NULL, 0);
  wchar_t *wide = lerta_checked_malloc(((size_t)wide_length + 1) * sizeof(wchar_t));
  MultiByteToWideChar(CP_UTF8, 0, text, complete, wide, wide_length);
  free(text);
  const wchar_t *rest = wide;
  bool written = true;
  while (written && wide_length > 0) {
    DWORD count;
    written = WriteConsoleW(console, rest, (DWORD)wide_length, &count, NULL) && count > 0;
    rest += count;
    wide_length -= (int)count;
  }
  free(wide);
  return written;
}

bool lerta_os_write(int fd, const uint8_t *bytes, int64_t length) {
  HANDLE handle = standard_handle(fd);
  return is_console(handle) ? write_console(fd, handle, bytes, length)
                            : write_all(handle, bytes, length);
}

// A console shows the escape sequences of colors, as a terminal does, only once told to. The mode
// is left so at exit, as it shows what other programs write as before.
void lerta_os_stdio_init(void) {
  for (int fd = 1; fd <= 2; fd++) {
    HANDLE handle = standard_handle(fd);
    DWORD mode;
    if (GetConsoleMode(handle, &mode)) {
      SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
  }
}

void lerta_os_exit(int code) {
  ExitProcess((UINT)code);
}

bool lerta_os_signal_ignored(int signal_number) {
  (void)signal_number;
  return false;
}

void lerta_os_end_by_signal(int signal_number) {
  ExitProcess((UINT)(128 + signal_number));
}

static volatile LONG ending_signals_received = 0;

static int signal_of_console_event(DWORD event) {
  switch (event) {
    case CTRL_C_EVENT: return SIGINT;
    case CTRL_BREAK_EVENT: return SIGBREAK;
    case CTRL_CLOSE_EVENT: return SIGHUP;
    default: return 0;
  }
}

// Added after libuv's, it runs before it, on a thread of its own, and passes each first event on.
static BOOL WINAPI on_console_event(DWORD event) {
  int signal_number = signal_of_console_event(event);
  if (signal_number != 0 && InterlockedIncrement(&ending_signals_received) > 1) {
    lerta_os_end_by_signal(signal_number);
  }
  return FALSE;
}

// The signals are those of the console events, which libuv takes by a handler of the console too;
// all of them are watched, as no parent leaves them ignored here (see lerta_os_signal_ignored).
void lerta_os_end_at_second_signal(const int *signal_numbers, int count) {
  (void)signal_numbers;
  if (count > 0) SetConsoleCtrlHandler(on_console_event, TRUE);
}

void lerta_os_abort(void) {
  TerminateProcess(GetCurrentProcess(), 3);
  // TerminateProcess returns while the process ends.
  for (;;) Sleep(INFINITE);
}

static int64_t read_handle(void *file, uint8_t *buffer, int64_t size) {
  DWORD chunk = (DWORD)lerta_io_chunk(size);
  DWORD count;
  return ReadFile(file, buffer, chunk, &count, NULL) ? (int64_t)count : -1;
}

enum { CONSOLE_READ_UNITS = 8192 };

// A high surrogate that the last read from a console ended in, which the next read completes, as
// write_console keeps the start of a character, and whether the next read starts a line, as a
// console gives a line longer than a read in pieces; only the thread that reads stdin touches them.
static wchar_t console_high_surrogate = 0;
static bool console_line_start = true;

// A console is read as UTF-16, whatever its code page, and given as UTF-8, as write_console writes
// to it: as many units as fit in `size` as UTF-8, at most 3 bytes each; LERTA_STDIN_MIN_READ makes
// that at least two, so that a unit is read past a held high surrogate. A line that begins with
// Ctrl-Z ends the input, as ReadFile reads it.
static int64_t read_console(HANDLE console, uint8_t *buffer, int64_t size) {
  wchar_t wide[CONSOLE_READ_UNITS];
  int64_t fitting = size / 3 < CONSOLE_READ_UNITS ? size / 3 : CONSOLE_READ_UNITS;
  for (;;) {
    int start = 0;
    if (console_high_surrogate != 0) {
      wide[start++] = console_high_surrogate;
      console_high_surrogate = 0;
    }
    DWORD count;
    if (!ReadConsoleW(console, wide + start, (DWORD)(fitting - start), &count, NULL)) return -1;
    // The end drops a held surrogate, as nothing follows to complete it.
    if (count == 0) return 0;
    if (console_line_start && wide[start] == 0x1A) return 0;
    int total = start + (int)count;
    console_line_start = wide[total - 1] == L'\n';
    if (IS_HIGH_SURROGATE(wide[total - 1])) console_high_surrogate = wide[--total];
    if (total == 0) continue;
    int length = WideCharToMultiByte(CP_UTF8, 0, wide, total, (char *)buffer, (int)size, NULL, NULL);
    return length > 0 ? length : -1;
  }
}

// A pipe whose writer has closed it fails with ERROR_BROKEN_PIPE, which is its end; a program
// without stdin reads it as empty, as on POSIX.
int64_t lerta_os_read_stdin(uint8_t *buffer, int64_t size) {
  HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
  if (input == NULL || input == INVALID_HANDLE_VALUE) return 0;
  if (is_console(input)) return read_console(input, buffer, size);
  int64_t count = read_handle(input, buffer, size);
  return count < 0 && GetLastError() == ERROR_BROKEN_PIPE ? 0 : count;
}

static bool copy_file(wchar_t *from, wchar_t *to) { return CopyFileW(from, to, FALSE); }

bool lerta_os_copy_file(const char *from, const char *to) {
  return with_utf16(from, to, copy_file);
}


#ifndef SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE
#define SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE 0x2
#endif

// Whether the target, relative to the link's directory unless it is absolute, is a directory, which
// Windows must be told as the link is made.
static bool links_to_dir(const wchar_t *target, const wchar_t *path) {
  bool is_absolute = target[0] == L'\\' || (target[0] != L'\0' && target[1] == L':');
  const wchar_t *end = path;
  for (const wchar_t *c = path; *c != L'\0'; c++) {
    if (*c == L'\\') end = c + 1;
  }
  size_t dir_length = is_absolute ? 0 : (size_t)(end - path);
  size_t target_length = wcslen(target);
  wchar_t *resolved = lerta_checked_malloc((dir_length + target_length + 1) * sizeof(wchar_t));
  memcpy(resolved, path, dir_length * sizeof(wchar_t));
  memcpy(resolved + dir_length, target, (target_length + 1) * sizeof(wchar_t));
  DWORD attributes = GetFileAttributesW(resolved);
  free(resolved);
  return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

static void replace_slashes(wchar_t *path) {
  for (wchar_t *c = path; *c != L'\0'; c++) {
    if (*c == L'/') *c = L'\\';
  }
}

// Windows reads only backslashes in a link's target. Making a link needs no privilege in
// developer mode, which the flag asks for.
static bool make_link(wchar_t *target, wchar_t *path) {
  replace_slashes(target);
  replace_slashes(path);
  DWORD flags = SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE;
  if (links_to_dir(target, path)) flags |= SYMBOLIC_LINK_FLAG_DIRECTORY;
  return CreateSymbolicLinkW(path, target, flags);
}

bool lerta_os_make_link(const char *target, const char *path) {
  return with_utf16(target, path, make_link);
}

// Windows compares the names of variables without case.
static bool same_env_name(wchar_t *a, wchar_t *b) {
  return CompareStringOrdinal(a, -1, b, -1, TRUE) == CSTR_EQUAL;
}

bool lerta_os_same_env_name(const char *a, const char *b) {
  return with_utf16(a, b, same_env_name);
}

bool lerta_os_is_separator(char c) {
  return c == '/' || c == '\\';
}

char lerta_os_separator(void) { return '\\'; }

// Wine tells libuv's uv_os_uname the system that it runs on, not Windows.
const char *lerta_os_platform(void) { return "windows"; }

// As libuv's kill with signal 0: a process that cannot be opened for another reason than that there
// is none, such as one the program may not signal, is running.
bool lerta_os_is_running(int id) {
  DWORD access = PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE;
  HANDLE process = OpenProcess(access, FALSE, (DWORD)id);
  if (process == NULL) return GetLastError() != ERROR_INVALID_PARAMETER;
  DWORD status;
  bool running = !GetExitCodeProcess(process, &status) ||
                 (status == STILL_ACTIVE && WaitForSingleObject(process, 0) != WAIT_OBJECT_0);
  CloseHandle(process);
  return running;
}

// The file `name` on `path`, as SearchPathW finds it, or NULL; the caller frees it.
static wchar_t *search_file(const wchar_t *path, const wchar_t *name) {
  DWORD size = SearchPathW(path, name, NULL, 0, NULL, NULL);
  while (size > 0) {
    wchar_t *found = lerta_checked_malloc(size * sizeof(wchar_t));
    DWORD length = SearchPathW(path, name, NULL, size, found, NULL);
    if (length > 0 && length < size) return found;
    free(found);
    // The file changed between the calls; `length` is the size it needs now, or 0.
    size = length;
  }
  return NULL;
}

// The file of a command on PATH: <command>.exe, or else the command as it is; NULL if there is
// neither. SearchPathW's own extension argument is not used, since it skips any name with a dot,
// such as python3.11. The caller frees the result.
static wchar_t *search_path(const char *command) {
  DWORD path_size = GetEnvironmentVariableW(L"PATH", NULL, 0);
  wchar_t *path = path_size == 0 ? NULL : lerta_checked_malloc(path_size * sizeof(wchar_t));
  bool has_path = path != NULL && GetEnvironmentVariableW(L"PATH", path, path_size) < path_size;
  size_t command_length = strlen(command);
  char *exe_command = lerta_checked_malloc(command_length + sizeof ".exe");
  memcpy(exe_command, command, command_length);
  memcpy(exe_command + command_length, ".exe", sizeof ".exe");
  wchar_t *exe_name = to_utf16(exe_command);
  wchar_t *name = to_utf16(command);
  free(exe_command);
  wchar_t *found = NULL;
  if (has_path && exe_name != NULL && name != NULL) {
    found = search_file(path, exe_name);
    if (found == NULL) found = search_file(path, name);
  }
  free(path);
  free(exe_name);
  free(name);
  return found;
}

static bool has_directory(const char *command) {
  return strpbrk(command, "/\\:") != NULL;
}

// Windows runs a batch file through cmd.exe, which parses the command line again with its own
// metacharacters, which libuv's quoting does not escape. Windows drops the dots and spaces that end
// a name, so `t.bat.` names t.bat.
static bool is_batch_file(const char *file) {
  size_t length = strlen(file);
  while (length > 0 && (file[length - 1] == '.' || file[length - 1] == ' ')) length--;
  if (length < 4) return false;
  const char *extension = file + length - 4;
  return _strnicmp(extension, ".bat", 4) == 0 || _strnicmp(extension, ".cmd", 4) == 0;
}

char *lerta_os_program_file(const char *command) {
  char *file;
  if (has_directory(command)) {
    file = _strdup(command);
  } else {
    wchar_t *found = search_path(command);
    file = found == NULL ? NULL : to_utf8(found);
    free(found);
  }
  if (file != NULL && is_batch_file(file)) {
    free(file);
    return NULL;
  }
  return file;
}

// The certificates of the store of trusted roots, each written as PEM, one after another.
uint8_t *lerta_os_root_certificates(int64_t *length) {
  HCERTSTORE store = CertOpenSystemStoreW(0, L"ROOT");
  if (store == NULL) return lerta_checked_calloc(1, 1);
  uint8_t *pem = NULL;
  DWORD used = 0;
  const CERT_CONTEXT *certificate = NULL;
  while ((certificate = CertEnumCertificatesInStore(store, certificate)) != NULL) {
    DWORD flags = CRYPT_STRING_BASE64HEADER;
    DWORD size = 0;
    if (!CryptBinaryToStringA(certificate->pbCertEncoded, certificate->cbCertEncoded, flags, NULL,
                              &size)) {
      continue;
    }
    pem = lerta_checked_realloc(pem, used + size);
    if (CryptBinaryToStringA(certificate->pbCertEncoded, certificate->cbCertEncoded, flags,
                             (char *)pem + used, &size)) {
      used += size;
    }
  }
  CertCloseStore(store, 0);
  *length = used;
  return pem != NULL ? pem : lerta_checked_calloc(1, 1);
}

// The chain is built from the server's certificate through those it presented, as for a server's
// authentication, and checked by the policy of TLS without a name, which Mbed TLS checks. Building
// it may fetch a root or a certificate of the chain over the network, which the program waits for,
// as the handshake runs on the event loop: each fetch for at most CHAIN_FETCH_MILLISECONDS.
enum { CHAIN_FETCH_MILLISECONDS = 5000 };

bool lerta_os_trusts_chain(const uint8_t *const *certificates, const size_t *lengths, size_t count) {
  HCERTSTORE presented = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
  if (presented == NULL) return false;
  const CERT_CONTEXT *server = NULL;
  for (size_t i = 0; i < count; i++) {
    CertAddEncodedCertificateToStore(presented, X509_ASN_ENCODING, certificates[i],
                                     (DWORD)lengths[i], CERT_STORE_ADD_ALWAYS,
                                     i == 0 ? &server : NULL);
  }
  bool trusted = false;
  if (server != NULL) {
    LPSTR usages[] = { szOID_PKIX_KP_SERVER_AUTH };
    CERT_CHAIN_PARA para = { .cbSize = sizeof(para) };
    para.RequestedUsage.dwType = USAGE_MATCH_TYPE_AND;
    para.RequestedUsage.Usage.cUsageIdentifier = 1;
    para.RequestedUsage.Usage.rgpszUsageIdentifier = usages;
    para.dwUrlRetrievalTimeout = CHAIN_FETCH_MILLISECONDS;
    const CERT_CHAIN_CONTEXT *chain = NULL;
    if (CertGetCertificateChain(NULL, server, NULL, presented, &para, 0, NULL, &chain)) {
      SSL_EXTRA_CERT_CHAIN_POLICY_PARA ssl = { .cbSize = sizeof(ssl), .dwAuthType = AUTHTYPE_SERVER };
      CERT_CHAIN_POLICY_PARA policy = { .cbSize = sizeof(policy), .pvExtraPolicyPara = &ssl };
      CERT_CHAIN_POLICY_STATUS status = { .cbSize = sizeof(status) };
      trusted = CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, chain, &policy, &status) &&
                status.dwError == 0;
      CertFreeCertificateChain(chain);
    }
    CertFreeCertificateContext(server);
  }
  CertCloseStore(presented, 0);
  return trusted;
}

void *lerta_os_map_region(int64_t size) {
  if ((uint64_t)size > SIZE_MAX) return NULL;
  return VirtualAlloc(NULL, (SIZE_T)size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
}

void lerta_os_unmap_region(void *region, int64_t size) {
  (void)size;
  VirtualFree(region, 0, MEM_RELEASE);
}

void lerta_os_discard_region(void *region, int64_t size) {
  VirtualAlloc(region, (SIZE_T)size, MEM_RESET, PAGE_READWRITE);
}

bool lerta_os_remove_tree(const char *path) { return lerta_remove_tree_by_paths(path); }

// The CRT's tm has no offset, so it is how far the local time's fields are ahead of UTC's, less than
// a day either way. _mkgmtime64 of the local time is not used, as it fails for a local time before
// 1970, as 0 is west of UTC. _tzset reads TZ, as POSIX's localtime does.
int64_t lerta_os_utc_offset(int64_t seconds) {
  __time64_t time = seconds;
  struct tm local;
  struct tm utc;
  _tzset();
  if (_localtime64_s(&local, &time) != 0 || _gmtime64_s(&utc, &time) != 0) return INT64_MIN;
  // Across a new year, the years are one apart, as the days are.
  int64_t days =
      local.tm_year == utc.tm_year ? local.tm_yday - utc.tm_yday : local.tm_year - utc.tm_year;
  int64_t hours = days * 24 + local.tm_hour - utc.tm_hour;
  int64_t minutes = hours * 60 + local.tm_min - utc.tm_min;
  return minutes * 60 + local.tm_sec - utc.tm_sec;
}

bool lerta_os_listen(int64_t socket) { return listen((SOCKET)socket, SOMAXCONN) != SOCKET_ERROR; }
