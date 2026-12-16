#include <stdlib.h>
#include <string.h>

#include <uv.h>

#include "internal.h"

// Each Handle holds a libuv stream: a socket or a listener of std:net, or a pipe of std:process.
// Lerta holds a Handle by its address, in a Handle of std/internal/handle.lerta, which frees it; a
// close keeps it, closed, until then.

LERTA_STATIC_STRING(cannot_listen, "cannot listen at ");
LERTA_STATIC_STRING(cannot_accept, "cannot accept at ");
LERTA_STATIC_STRING(gone_peer, "a peer that has gone");
LERTA_STATIC_STRING(cannot_connect, "cannot connect to ");
LERTA_STATIC_STRING(cannot_read, "cannot read from ");
LERTA_STATIC_STRING(cannot_inherit, "cannot take the socket that the program was given");
LERTA_STATIC_STRING(cannot_write, "cannot write to ");
LERTA_STATIC_STRING(cannot_open_pipe, "cannot open ");
LERTA_STATIC_STRING(accepted_twice, "a Listener is accepted by another accept that has not ended");

// A socket, a listener or a pipe, whose libuv stream is unreferenced but while a read or an accept
// is pending, so that one left open does not keep the program running. It is freed once Lerta has
// freed it and the requests that are pending, and the closes of its libuv streams, have ended,
// which they do on the loop.
typedef struct Handle {
  // NULL once closed.
  uv_stream_t *stream;
  bool freed;
  int requests;
  // What the failures name: a socket's `host:port`, where it listens, what it connects to or its
  // peer, or a pipe's name.
  LertaString *address;
  // The address of a connected socket's peer, of its numeric host, read once as it was connected,
  // or NULL if it could not be.
  LertaString *peer;
  // The promise of the read, the accept or the connect that is pending, which it holds, and how a
  // close fails it, as another task awaits it.
  LertaPromise *pending;
  const LertaString *pending_failure;
  // Whether libuv reads the stream. Its reads go on after a read ends, so that the next need not
  // start them again, which would change what the loop watches; they stop once a chunk is kept for
  // want of a read, which holds at most one, or once the stream fails or ends.
  bool reading;
  // Whether libuv watches a listener, which it starts doing at the first accept: until then, the
  // connections wait for a program that accepts, which libuv would otherwise take one of here.
  bool watching;
  // What came while no read waited, kept for the next: the count that libuv gave, of bytes, or
  // UV_EOF or an error; 0 for none.
  ssize_t kept_count;
  LertaString *kept;
  // The rest is TCP's. The socket that the accept pending takes the connection into.
  struct Handle *accepted;
  // The connections that have come and are not taken yet.
  int64_t connections;
  // What a connect resolved, and the address that it tries next; each attempt takes a new libuv
  // stream (see reopen_tcp).
  struct addrinfo *addresses;
  struct addrinfo *next_address;
  uv_getaddrinfo_t resolving;
  uv_connect_t connecting;
} Handle;

static Handle *handle_of(int64_t pointer) {
  return (Handle *)(intptr_t)pointer;
}

static void set_address(Handle *handle, LertaString *address) {
  if (handle->address != NULL) lerta_release(handle->address);
  handle->address = address;
}

static void free_handle_if_done(Handle *handle) {
  if (handle->freed && handle->requests == 0) free(handle);
}

static void end_request(Handle *handle) {
  handle->requests--;
  free_handle_if_done(handle);
}

static void free_stream(uv_handle_t *stream) {
  Handle *handle = stream->data;
  free(stream);
  end_request(handle);
}

static uv_tcp_t *tcp_of(Handle *handle) {
  return (uv_tcp_t *)handle->stream;
}

static void set_stream(Handle *handle, uv_stream_t *stream) {
  handle->stream = stream;
  stream->data = handle;
  uv_unref((uv_handle_t *)stream);
}

static void open_tcp(Handle *handle) {
  uv_tcp_t *tcp = lerta_checked_malloc(sizeof(uv_tcp_t));
  uv_tcp_init(lerta_loop(), tcp);
  set_stream(handle, (uv_stream_t *)tcp);
}

// What came while no read waited, which no read is to take.
static void drop_kept(Handle *handle) {
  if (handle->kept != NULL) lerta_release(handle->kept);
  handle->kept = NULL;
  handle->kept_count = 0;
}

static void close_stream(Handle *handle) {
  drop_kept(handle);
  handle->reading = false;
  handle->watching = false;
  handle->requests++;
  uv_close((uv_handle_t *)handle->stream, free_stream);
  handle->stream = NULL;
}

// A failed connect leaves its socket, of its address's family, on the libuv stream, which libuv
// would connect again to the next address, even of the other family; so each attempt takes a new
// stream.
static void reopen_tcp(Handle *handle) {
  close_stream(handle);
  open_tcp(handle);
}

static const struct addrinfo tcp_hints = {
  .ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM, .ai_flags = AI_NUMERICSERV};

// The promise that the Handle held, taken from it.
static LertaPromise *take_pending(Handle *handle) {
  LertaPromise *promise = handle->pending;
  handle->pending = NULL;
  return promise;
}

static void reject_cancelled(Handle *handle) {
  LertaPromise *promise = take_pending(handle);
  lerta_promise_reject_cancelled(promise);
  lerta_release(promise);
}

static void hold_pending(Handle *handle, LertaPromise *promise, const LertaString *failure,
                         LertaCancel cancel) {
  lerta_retain(promise);
  handle->pending = promise;
  handle->pending_failure = failure;
  lerta_promise_on_cancel(promise, cancel, handle);
}

int64_t lerta_tcp_new(void) {
  Handle *handle = lerta_checked_calloc(1, sizeof(Handle));
  open_tcp(handle);
  return (int64_t)(intptr_t)handle;
}

int64_t lerta_pipe_new(const LertaString *name) {
  Handle *handle = lerta_checked_calloc(1, sizeof(Handle));
  uv_pipe_t *pipe = lerta_checked_malloc(sizeof(uv_pipe_t));
  uv_pipe_init(lerta_loop(), pipe, 0);
  set_stream(handle, (uv_stream_t *)pipe);
  lerta_retain((void *)name);
  handle->address = (LertaString *)name;
  return (int64_t)(intptr_t)handle;
}

int64_t lerta_pipe_of_file(const LertaString *name, int64_t file) {
  int64_t pointer = lerta_pipe_new(name);
  if (uv_pipe_open((uv_pipe_t *)lerta_handle_stream(pointer), (uv_file)file) != 0) {
    lerta_handle_free(pointer);
    lerta_raise_with(LERTA_IO_ERROR, LERTA_STR(cannot_open_pipe), name);
    return 0;
  }
  return pointer;
}

uv_stream_t *lerta_handle_stream(int64_t pointer) {
  return handle_of(pointer)->stream;
}

void lerta_handle_close(int64_t pointer) {
  Handle *handle = handle_of(pointer);
  if (handle->stream == NULL) return;
  close_stream(handle);
  if (handle->pending == NULL) return;
  handle->accepted = NULL;
  LertaPromise *promise = take_pending(handle);
  lerta_promise_reject_io(promise, handle->pending_failure, handle->address);
  lerta_release(promise);
}

void lerta_handle_free(int64_t pointer) {
  Handle *handle = handle_of(pointer);
  lerta_handle_close(pointer);
  // At once, as a Handle released at the end of the program, after the loop, would leave it.
  set_address(handle, NULL);
  if (handle->peer != NULL) lerta_release(handle->peer);
  handle->peer = NULL;
  handle->freed = true;
  free_handle_if_done(handle);
}

// The listener's stream is referenced while an accept waits.
static void stop_waiting(Handle *listener) {
  uv_unref((uv_handle_t *)listener->stream);
}

// The address as IPv4 if it is an IPv4 address mapped into IPv6, as a socket that listens at `::`
// gives the peers of IPv4, so that a peer has one address whatever the listener's family.
static void unmap_ipv4(struct sockaddr_storage *address) {
  if (address->ss_family != AF_INET6) return;
  struct sockaddr_in6 mapped = *(struct sockaddr_in6 *)address;
  static const uint8_t prefix[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff};
  if (memcmp(mapped.sin6_addr.s6_addr, prefix, sizeof(prefix)) != 0) return;
  struct sockaddr_in ipv4 = {0};
  ipv4.sin_family = AF_INET;
  ipv4.sin_port = mapped.sin6_port;
  memcpy(&ipv4.sin_addr, mapped.sin6_addr.s6_addr + 12, 4);
  memset(address, 0, sizeof(*address));
  memcpy(address, &ipv4, sizeof(ipv4));
}

// The address of the socket's peer, or NULL if it cannot be read, as of a peer that has gone.
static LertaString *peer_address(Handle *socket) {
  struct sockaddr_storage peer;
  int length = sizeof(peer);
  if (uv_tcp_getpeername(tcp_of(socket), (struct sockaddr *)&peer, &length) != 0) return NULL;
  unmap_ipv4(&peer);
  char host[INET6_ADDRSTRLEN];
  return lerta_host_of(&peer, host) ? lerta_address_text(host, lerta_port_of(&peer)) : NULL;
}

// Reads the peer of the socket, connected now, which keeps it for std:net. One taken from a
// listener or another program also names its failures by it, or by `gone_peer` if it could not be
// read, as of a peer that has reset it before it was taken; one that connects names them by what
// it connected to.
static void take_peer(Handle *socket, bool names_failures) {
  socket->peer = peer_address(socket);
  if (!names_failures) return;
  if (socket->peer != NULL) lerta_retain(socket->peer);
  set_address(socket, socket->peer != NULL ? socket->peer : (LertaString *)&gone_peer);
}

LertaString *lerta_tcp_peer_address(int64_t pointer) {
  LertaString *peer = handle_of(pointer)->peer;
  if (peer != NULL) lerta_retain(peer);
  return peer;
}

// The connection goes into the socket, which takes the peer's address. One whose address cannot be
// read, as of a peer that has reset it before it was taken, is given all the same, whose reads fail
// or end, rather than failing the accept, which a server would take for its listener's end.
static void take_connection(Handle *listener, LertaPromise *promise) {
  Handle *socket = listener->accepted;
  listener->accepted = NULL;
  listener->connections--;
  if (uv_accept(listener->stream, socket->stream) != 0) {
    lerta_promise_reject_io(promise, LERTA_STR(cannot_accept), listener->address);
    return;
  }
  take_peer(socket, true);
  lerta_promise_resolve(promise);
}

// A failure fails the accept that waits, and is no connection.
static void come_connection(uv_stream_t *stream, int status) {
  Handle *listener = stream->data;
  if (status == 0) listener->connections++;
  if (listener->pending == NULL) return;
  stop_waiting(listener);
  LertaPromise *promise = take_pending(listener);
  if (status == 0) {
    take_connection(listener, promise);
  } else {
    listener->accepted = NULL;
    lerta_promise_reject_io(promise, LERTA_STR(cannot_accept), listener->address);
  }
  lerta_release(promise);
}

int64_t lerta_tcp_listen(int64_t pointer, const LertaString *host, int64_t port) {
  Handle *handle = handle_of(pointer);
  char *name = lerta_c_string(host);
  uint8_t buffer[LERTA_INT_TEXT_MAX + 1];
  uv_getaddrinfo_t request;
  // Without a callback, libuv resolves the name at once.
  bool resolved = uv_getaddrinfo(lerta_loop(), &request, NULL, name,
                                 lerta_port_text(port, buffer), &tcp_hints) == 0;
  // libuv keeps a failed bind's error for uv_listen, which comes at the first accept: a socket that
  // is not bound has port 0, and listen() would bind it to another.
  struct sockaddr_storage address;
  int length = sizeof(address);
  uv_os_fd_t socket;
  bool attempted = resolved && uv_tcp_bind(tcp_of(handle), request.addrinfo->ai_addr, 0) == 0 &&
                   uv_tcp_getsockname(tcp_of(handle), (struct sockaddr *)&address, &length) == 0;
  if (resolved) uv_freeaddrinfo(request.addrinfo);
  int64_t bound_port = attempted ? lerta_port_of(&address) : -1;
  bool bound = bound_port > 0 &&
               uv_fileno((uv_handle_t *)handle->stream, &socket) == 0 &&
               lerta_os_listen((int64_t)(intptr_t)socket);
  set_address(handle, lerta_address_text(name, bound ? bound_port : port));
  free(name);
  if (!bound) lerta_raise_with(LERTA_IO_ERROR, LERTA_STR(cannot_listen), handle->address);
  return bound_port;
}

// The pipe of the fourth stream, from the program that ran this one, and the handle that takes the
// socket that comes over it.
typedef struct {
  uv_pipe_t channel;
  Handle *socket;
  LertaPromise *promise;
} Inheriting;

static void free_inheriting(uv_handle_t *channel) { free(channel->data); }

static void fail_inherit(LertaPromise *promise) {
  lerta_raise(LERTA_IO_ERROR, LERTA_STR(cannot_inherit));
  lerta_promise_reject(promise);
}

static void allocate_message(uv_handle_t *handle, size_t suggested_size, uv_buf_t *buffer) {
  (void)handle;
  *buffer = uv_buf_init(lerta_checked_malloc(suggested_size), (unsigned int)suggested_size);
}

// A listener takes its address, whose port it gives, and accepts as any does, which starts libuv's
// watch of it; a connected socket takes its peer's, and gives -1; or -2 if it cannot be taken.
static int64_t take_socket(uv_stream_t *channel, Handle *socket, bool listening) {
  if (uv_pipe_pending_count((uv_pipe_t *)channel) == 0 ||
      uv_accept(channel, socket->stream) != 0)
    return -2;
  if (!listening) {
    take_peer(socket, true);
    return -1;
  }
  struct sockaddr_storage address;
  int length = sizeof(address);
  char host[INET6_ADDRSTRLEN];
  // On Windows, the socket taken is a handle of its own, which takes one accept at a time as the
  // sender's did (see send_socket).
  bool listens = uv_tcp_simultaneous_accepts(tcp_of(socket), 0) == 0 &&
                 uv_tcp_getsockname(tcp_of(socket), (struct sockaddr *)&address, &length) == 0 &&
                 lerta_host_of(&address, host);
  if (!listens) return -2;
  int64_t port = lerta_port_of(&address);
  set_address(socket, lerta_address_text(host, port));
  return port;
}

static void end_inherit(uv_stream_t *channel, ssize_t count, const uv_buf_t *buffer) {
  if (count == 0) {
    free(buffer->base);
    return;
  }
  Inheriting *inheriting = channel->data;
  Handle *socket = inheriting->socket;
  uv_read_stop(channel);
  char kind = count > 0 ? buffer->base[0] : 0;
  free(buffer->base);
  // A socket closed meanwhile, as one that a task cancelled while it waited dropped, takes none.
  bool takes = socket->stream != NULL && (kind == 'L' || kind == 'S');
  int64_t port = takes ? take_socket(channel, socket, kind == 'L') : -2;
  if (port != -2) {
    lerta_promise_resolve_with(inheriting->promise, &port, sizeof port);
  } else {
    fail_inherit(inheriting->promise);
  }
  lerta_release(inheriting->promise);
  uv_close((uv_handle_t *)channel, free_inheriting);
  end_request(socket);
}

LertaPromise *lerta_tcp_inherit(int64_t pointer) {
  Handle *socket = handle_of(pointer);
  LertaPromise *promise = lerta_promise_new(LERTA_PLAIN_ITEMS);
  Inheriting *inheriting = lerta_checked_malloc(sizeof(Inheriting));
  uv_pipe_init(lerta_loop(), &inheriting->channel, 1);
  inheriting->channel.data = inheriting;
  inheriting->socket = socket;
  inheriting->promise = promise;
  uv_stream_t *channel = (uv_stream_t *)&inheriting->channel;
  if (uv_pipe_open(&inheriting->channel, 3) != 0 ||
      uv_read_start(channel, allocate_message, end_inherit) != 0) {
    uv_close((uv_handle_t *)channel, free_inheriting);
    fail_inherit(promise);
    return promise;
  }
  // The socket is kept until the socket comes, even if Lerta frees it first.
  socket->requests++;
  lerta_retain(promise);
  return promise;
}

bool lerta_handle_is_closed(int64_t pointer) { return handle_of(pointer)->stream == NULL; }

// The bytes that reads would give without waiting: those of a chunk kept, and those that the system
// holds for the stream. A closed one has none.
int64_t lerta_handle_available(int64_t pointer) {
  Handle *handle = handle_of(pointer);
  int64_t kept = handle->kept_count > 0 ? handle->kept_count : 0;
  uv_os_fd_t file;
  if (handle->stream == NULL || uv_fileno((uv_handle_t *)handle->stream, &file) != 0) return kept;
  return kept + lerta_os_available((int64_t)(intptr_t)file);
}

// Whether a read waits for what comes: not one that has been given its chunk, which the task that
// awaits it has yet to take.
bool lerta_handle_read_waits(int64_t pointer) { return handle_of(pointer)->pending != NULL; }

static void cancel_accept(void *context) {
  Handle *listener = context;
  stop_waiting(listener);
  listener->accepted = NULL;
  reject_cancelled(listener);
}

// std:net gives a new socket, which it holds until the promise is settled.
LertaPromise *lerta_tcp_accept(int64_t listener_pointer, int64_t socket_pointer) {
  Handle *listener = handle_of(listener_pointer);
  // As a Reader throws for a read while another is pending.
  if (listener->pending != NULL) {
    lerta_raise(LERTA_VALUE_ERROR, LERTA_STR(accepted_twice));
    return NULL;
  }
  LertaPromise *promise = lerta_promise_new(LERTA_PLAIN_ITEMS);
  if (listener->stream == NULL) {
    lerta_promise_reject_io(promise, LERTA_STR(cannot_accept), listener->address);
    return promise;
  }
  if (!listener->watching) {
    if (uv_listen(listener->stream, SOMAXCONN, come_connection) != 0) {
      lerta_promise_reject_io(promise, LERTA_STR(cannot_accept), listener->address);
      return promise;
    }
    listener->watching = true;
  }
  listener->accepted = handle_of(socket_pointer);
  if (listener->connections > 0) {
    take_connection(listener, promise);
    return promise;
  }
  uv_ref((uv_handle_t *)listener->stream);
  hold_pending(listener, promise, LERTA_STR(cannot_accept), cancel_accept);
  return promise;
}

static void free_addresses(Handle *socket) {
  uv_freeaddrinfo(socket->addresses);
  socket->addresses = NULL;
}

static void end_connect(Handle *socket, bool connected) {
  free_addresses(socket);
  LertaPromise *promise = take_pending(socket);
  if (connected) lerta_promise_resolve(promise);
  else lerta_promise_reject_io(promise, LERTA_STR(cannot_connect), socket->address);
  lerta_release(promise);
}

static void try_next_address(Handle *socket);

// A close cancels the attempt, which then ends with UV_ECANCELED.
static void end_connect_attempt(uv_connect_t *request, int status) {
  Handle *socket = request->data;
  socket->requests--;
  if (socket->stream == NULL) {
    free_addresses(socket);
    free_handle_if_done(socket);
  } else if (status == 0) {
    take_peer(socket, false);
    end_connect(socket, true);
  } else {
    reopen_tcp(socket);
    try_next_address(socket);
  }
}

static void try_next_address(Handle *socket) {
  for (struct addrinfo *address = socket->next_address; address != NULL;
       address = address->ai_next) {
    socket->next_address = address->ai_next;
    socket->connecting.data = socket;
    if (uv_tcp_connect(&socket->connecting, tcp_of(socket), address->ai_addr,
                       end_connect_attempt) == 0) {
      socket->requests++;
      return;
    }
    reopen_tcp(socket);
  }
  end_connect(socket, false);
}

static void end_resolve(uv_getaddrinfo_t *request, int status, struct addrinfo *addresses) {
  Handle *socket = request->data;
  socket->requests--;
  socket->addresses = addresses;
  if (socket->stream == NULL) {
    free_addresses(socket);
    free_handle_if_done(socket);
    return;
  }
  socket->next_address = status == 0 ? addresses : NULL;
  try_next_address(socket);
}

// The socket is closed, which gives up the connect.
static void cancel_connect(void *context) {
  Handle *socket = context;
  LertaPromise *promise = take_pending(socket);
  lerta_handle_close((int64_t)(intptr_t)socket);
  lerta_promise_reject_cancelled(promise);
  lerta_release(promise);
}

// The host is resolved on the thread pool, and each of its addresses is tried in turn until one
// connects.
LertaPromise *lerta_tcp_connect(int64_t pointer, const LertaString *host, int64_t port) {
  Handle *socket = handle_of(pointer);
  LertaPromise *promise = lerta_promise_new(LERTA_PLAIN_ITEMS);
  char *name = lerta_c_string(host);
  set_address(socket, lerta_address_text(name, port));
  if (socket->stream == NULL) {
    free(name);
    lerta_promise_reject_io(promise, LERTA_STR(cannot_connect), socket->address);
    return promise;
  }
  hold_pending(socket, promise, LERTA_STR(cannot_connect), cancel_connect);
  uint8_t buffer[LERTA_INT_TEXT_MAX + 1];
  socket->resolving.data = socket;
  int status = uv_getaddrinfo(lerta_loop(), &socket->resolving, end_resolve, name,
                              lerta_port_text(port, buffer), &tcp_hints);
  free(name);
  if (status == 0) socket->requests++;
  else end_connect(socket, false);
  return promise;
}

static void stop_reading(Handle *socket) {
  uv_read_stop(socket->stream);
  socket->reading = false;
}

static void allocate_chunk(uv_handle_t *stream, size_t suggested_size, uv_buf_t *buffer) {
  (void)stream;
  *buffer = uv_buf_init(lerta_checked_malloc(suggested_size), (unsigned int)suggested_size);
}

// The read gives the bytes, or nil at the end, or fails, by the count that libuv gave; the bytes
// are NULL for a negative count.
static void settle_read(Handle *socket, LertaPromise *promise, ssize_t count, LertaString *bytes) {
  if (count < 0 && count != UV_EOF) {
    lerta_promise_reject_io(promise, LERTA_STR(cannot_read), socket->address);
  } else {
    lerta_promise_resolve_with(promise, &bytes, sizeof bytes);
  }
}

// One chunk ends a read. One that comes while no read waits, as after a read cancelled, is kept for
// the next, and the reads stop until it takes it, so that none is lost and at most one chunk waits.
// libuv may give 0 bytes, which are none.
static void read_chunk(uv_stream_t *stream, ssize_t count, const uv_buf_t *buffer) {
  Handle *socket = stream->data;
  if (count == 0) {
    free(buffer->base);
    return;
  }
  LertaString *bytes = count > 0 ? lerta_string_from_bytes(buffer->base, count) : NULL;
  free(buffer->base);
  if (count < 0 || socket->pending == NULL) stop_reading(socket);
  if (socket->pending == NULL) {
    socket->kept_count = count;
    socket->kept = bytes;
    return;
  }
  // The socket's stream is referenced only while a read waits.
  uv_unref((uv_handle_t *)stream);
  LertaPromise *promise = take_pending(socket);
  settle_read(socket, promise, count, bytes);
  lerta_release(promise);
}

static void cancel_read(void *context) {
  Handle *socket = context;
  uv_unref((uv_handle_t *)socket->stream);
  reject_cancelled(socket);
}

LertaPromise *lerta_handle_read(int64_t pointer) {
  Handle *socket = handle_of(pointer);
  LertaPromise *promise = lerta_promise_new(LERTA_REFERENCE_ITEMS);
  if (socket->kept_count != 0) {
    settle_read(socket, promise, socket->kept_count, socket->kept);
    socket->kept = NULL;
    socket->kept_count = 0;
    return promise;
  }
  // A read while another waits fails, as libuv failed a start of reads that are under way.
  if (socket->pending != NULL) {
    lerta_promise_reject_io(promise, LERTA_STR(cannot_read), socket->address);
    return promise;
  }
  if (socket->stream != NULL && !socket->reading)
    socket->reading = uv_read_start(socket->stream, allocate_chunk, read_chunk) == 0;
  if (!socket->reading) {
    lerta_promise_reject_io(promise, LERTA_STR(cannot_read), socket->address);
    return promise;
  }
  uv_ref((uv_handle_t *)socket->stream);
  hold_pending(socket, promise, LERTA_STR(cannot_read), cancel_read);
  return promise;
}

// A write cannot be stopped once given to libuv: a cancelled one goes on, and its end settles
// nothing. It holds its bytes, which libuv writes in place, and the address, as the socket may be
// freed first.
typedef struct {
  uv_write_t request;
  Handle *socket;
  LertaPromise *promise;
  LertaString *bytes;
  LertaString *address;
  bool cancelled;
} Write;

static void end_write(uv_write_t *request, int status) {
  Write *write = request->data;
  if (write->cancelled) {
    // Settled already.
  } else if (status == 0) {
    lerta_promise_resolve(write->promise);
  } else {
    lerta_promise_reject_io(write->promise, LERTA_STR(cannot_write), write->address);
  }
  lerta_release(write->promise);
  lerta_release(write->bytes);
  lerta_release(write->address);
  end_request(write->socket);
  free(write);
}

static void cancel_write(void *context) {
  Write *write = context;
  write->cancelled = true;
  lerta_promise_reject_cancelled(write->promise);
}

// libuv copies the buffers, but not the bytes. An empty write is one empty buffer, as libuv takes
// at least one.
static int start_write(Write *write) {
  int64_t length = write->bytes->length;
  int64_t count = length == 0 ? 1 : (length + LERTA_IO_CHUNK - 1) / LERTA_IO_CHUNK;
  uv_buf_t *buffers = lerta_checked_malloc((size_t)count * sizeof(uv_buf_t));
  for (int64_t i = 0; i < count; i++) {
    int64_t start = i * LERTA_IO_CHUNK;
    unsigned int part = (unsigned int)lerta_io_chunk(length - start);
    buffers[i] = uv_buf_init((char *)write->bytes->bytes + start, part);
  }
  int status = uv_write(&write->request, write->socket->stream, buffers,
                        (unsigned int)count, end_write);
  free(buffers);
  return status;
}

LertaPromise *lerta_handle_write(int64_t pointer, const LertaString *bytes) {
  Handle *socket = handle_of(pointer);
  LertaPromise *promise = lerta_promise_new(LERTA_PLAIN_ITEMS);
  if (socket->stream == NULL) {
    lerta_promise_reject_io(promise, LERTA_STR(cannot_write), socket->address);
    return promise;
  }
  Write *write = lerta_checked_malloc(sizeof(Write));
  *write = (Write){.socket = socket, .promise = promise, .bytes = (LertaString *)bytes,
                   .address = socket->address};
  write->request.data = write;
  if (start_write(write) != 0) {
    free(write);
    lerta_promise_reject_io(promise, LERTA_STR(cannot_write), socket->address);
    return promise;
  }
  socket->requests++;
  lerta_retain(promise);
  lerta_retain((void *)bytes);
  lerta_retain(socket->address);
  lerta_promise_on_cancel(promise, cancel_write, write);
  return promise;
}

static void end_shutdown(uv_shutdown_t *request, int status) {
  (void)status;
  Handle *socket = request->data;
  free(request);
  end_request(socket);
}

// A failure is not reported: the peer reads the end once the socket is closed in any case.
void lerta_handle_end(int64_t pointer) {
  Handle *socket = handle_of(pointer);
  if (socket->stream == NULL) return;
  uv_shutdown_t *request = lerta_checked_malloc(sizeof(uv_shutdown_t));
  request->data = socket;
  if (uv_shutdown(request, socket->stream, end_shutdown) == 0) socket->requests++;
  else free(request);
}
