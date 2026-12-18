# Standard modules for the network

TCP, UDP and TLS, HTTP over them, and URLs. The other standard modules, and what they all share, are in [Standard modules](std.md).

## std:http

An HTTP/1.1 server and client over [std:net](#stdnet). The server's handler takes a `Request` and gives a `Response`, and the client's `fetch` gives a `Response`, as in JavaScript.

```lerta
import fetch, Request, Response, Server from 'std:http'

handle := (request: Request) -> Response(body: "hello, #{request.url}")

server := Server.create(port: 8080)
serving := server.serve(handle)
response := await fetch('http://127.0.0.1:8080/', method: 'POST', body: 'hi')
print (await response.text())!
await server.close()
await serving
```

### Messages

| Name | |
|---|---|
| `Request` | A struct of `method: String`, `url: String`, `headers: Headers`, `body: Body` and `remote_host: String?`, and the methods `text(): Promise<String?>` and `binary(): Promise<Binary>`, which read the body to its end; `text` gives nil if it is not valid UTF-8. |
| `Response` | A struct of `body: Body = ''`, `status = 200` and `headers = Headers()`, and `text()` and `binary()`, as those of `Request`. |
| `Body` | `String \| Binary \| Reader`, the `Reader` of [std:io](std-io.md#stdio). |
| `Headers` | A class of `fields: (String, String)[]`, each name in lower case with its value, and the methods below. |

- **Request.**
  - Its `url` is the target in absolute form as it is, or else `http://`, or `https://` for a server over TLS, with the `Host` field and the target.
  - In place of a `Host` that an HTTP/1.0 request leaves out, it takes the host that `Server.create` was given and the port, an IPv6 address in brackets: `http://0.0.0.0:8080/` for a server that listens at every address.
  - Its `body` is a `Reader` in a request that the server gives the handler.
  - Its `remote_host`, in a request that the server gives the handler, is the numeric host of the client, as `peer` of its [Socket](#stdnet) gives it, or nil if the peer had gone. In a request that a program makes, it is nil unless the program gives one.
  - Behind a proxy, `remote_host` is the proxy's. What the client's is, as `X-Forwarded-For` tells, is the program's to read, as only it knows which proxies to trust.
- **Response.** Its `body` is a `Reader` in a response that `fetch` gives.
- **Body.**
  - A body that comes is a `Reader`, read as it comes.
  - One that is sent as a `Reader` is sent as it comes, each read of it awaiting the write of the one before, so that it goes no faster than the peer takes it.
  - It is closed once sent, or once it is not to be, as for a response that has no body.

#### Headers

| Method | |
|---|---|
| `get(name): String?` | The values of the name joined by `, `, or nil. |
| `get_all(name): String[]` | The values apart, as those of `Set-Cookie`, which may hold `, `. |
| `contains(name)` | Whether the name has a value; `name in headers` calls it. |
| `set(name, value)` | Replaces the name's values. |
| `append(name, value)` | Adds a value. |
| `remove(name)` | Removes the name's values, and tells whether it had any. |

- Names are told apart regardless of case.
- `set` and `append` throw a `ValueError`:
  - `not a header name: <name>` for a name that is not a token of HTTP;
  - `a header value holds a control character: <name>` for a value that holds an ASCII control character other than a tab, or DEL.
  - Why: RFC 9110 allows none, and so a value taken from a request cannot add fields to a response.

### The server

| Name | |
|---|---|
| `Server.create({ host, port, ... }): Server` | A server that listens at once, as `listen_tcp` does, or `listen_tls` with `certificates` and `key`. The connections wait, unaccepted, until `serve`. The options below are [named parameters](functions.md#named-parameters): `Server.create(port: 8080)`. |
| `Server` | A class of `port: Int`, the port it listens at, `serve(handler: (Request) -> Promise<Response>): Promise` and `close(): Promise` (below). |

A program that is a server awaits `serve`, so that a signal closes it (see [Server.serve](#serverserve)):

```lerta
server := Server.create(port: 8080)
await server.serve(handle)
```

#### The options of Server.create

| Option | |
|---|---|
| `host = '127.0.0.1'`, `port = 0` | Where the server listens; at a free port for 0. |
| `max_line = 8192` | The bytes of the request line and of each field, before its CR LF. It answers 414 for a longer request line and 431 for a longer field. |
| `max_fields = 100` | The fields of a request. Beyond them it answers 431. |
| `max_body = 10485760` | The length of a body (below). |
| `idle_timeout = 5.0` | Seconds until the request line of a request has come. After them, the connection is closed without a response. |
| `head_timeout = 30.0` | Seconds until the rest of its head has come. After them it answers 408. |
| `body_timeout = 30.0` | Seconds for each chunk of its body, which for a body in chunks includes the lines read before it, as the trailer. After them the handler's read fails with an `IOError`, `a body timed out`. |
| `write_timeout = 30.0` | Seconds until the client takes each part of a response, of at most 128 KiB, or a `100 Continue`. After them the connection ends, as after a response (see [closing](#connections)); a `100 Continue` sent as the handler reads the body fails that read, with an `IOError`, `a write timed out`. |
| `certificates: String?`, `key: String?` | The chain of certificates and the private key in PEM, as `listen_tls` of [std:net](#tls) takes them, with which the server serves over TLS; without them, over TCP. A connection's handshake goes on as it waits for its first request line, within `idle_timeout`, and one that fails ends the connection, as a client that has gone does. |
| `listener: Listener?` | A listener of [std:net](#stdnet) that the server serves through, such as the one that `inherit_socket` gives a program that another runs, rather than one of its own at `host` and `port`, so `port` is not used; `host` still names the server in the URL of a request without Host. With `certificates` and `key`, it serves over TLS through one of TCP. Closing the server closes it. |
| `max_connections = 100` | The connections served at once. Past them, the next one waits, accepted, for one to end, and those after it wait in the system, as do those that come faster than they are accepted. A connection keeps its place while it waits for its next request, for up to `idle_timeout`, and while it lingers after its last, for up to 2 seconds. |
| `on_error = (error) -> print_trace(error)` | What is called with what a handler throws (see [errors of the handler](#errors-of-the-handler)), an `(Error) -> void`. |

- A body beyond `max_body` is answered 413 before the body is read.
- For a body in chunks, the handler's read fails with an `IOError`, `a body too large`, once its data goes beyond `max_body`, or once its lines go beyond it and 64 KiB more together: the sizes, the line end after each chunk and the trailer, each counted with CR LF.
- A negative option throws a `ValueError`, `a negative <name>: <value>`, as `Server.create` makes the server, and a `max_connections` below 1 one of `max_connections below 1: <value>`. So do `certificates` without `key`, `certificates without a key`, `key` without `certificates`, `a key without certificates`, certificates or a key that `listen_tls` refuses, and `certificates` with a `listener` of TLS, `certificates for a listener of TLS`. A closed `listener` throws an `IOError`, `cannot serve through a closed listener`.
- `max_connections` keeps the server within the system's limit of open files only if the files of a connection, times `max_connections`, plus those of the rest of the program, stay below it. A connection holds its socket and the files that the handler opens, as the one that `serve_files` sends or the connections of `fetch`.
  - Why 100: a connection of `serve_files` holds two files, and a process may open 256 by default on macOS.
- `write_timeout` bounds each part, not the whole response: a client that takes each part within it keeps its connection, however long the whole takes, and `max_connections` bounds such connections.
  - A part is taken once the system has buffered it, which may first wait for much of what it buffers to drain: on Linux, by default, up to half of its 4 MB, so a `write_timeout` must also cover that at the slowest rate a client is to keep up with.

#### Server.serve

- It accepts the connections and serves each with the handler until the server is closed, and is resolved once every connection has ended.
- A cancel of it, as that of SIGINT, SIGTERM or SIGHUP in a program whose top-level code awaits it (see [signals](functions.md#signals)), closes the server, as `close` does, and it is resolved once the requests being served have gone on to their response, through the handlers' `finally` blocks.
- A server closed before `serve` is resolved at once, accepting nothing.
- A server serves once, with one handler: a second call throws a `ValueError`, `a server serves with one handler, once`.

#### Server.close

- It stops listening and closes the connections that wait for their next request, before the whole of its request line has come.
- It also closes those that read and drop what the client still sends after their last response, even if what one leaves unread resets it.
- A request being served gets its response, with `Connection: close`, and its connection ends then, as it ends after any response.
- It resolves once every connection has ended, as does a `close` of a closed server.

#### Connections

- A connection serves its requests one after another.
- It goes on after a response to HTTP/1.1 unless the request's `Connection` holds `close`, and after one to HTTP/1.0 only if it holds `keep-alive`.
- What the handler leaves unread of a body is read and dropped before the next request, for up to 2 seconds and 64 KiB of its data; if that read fails, or the body goes beyond them, the connection is closed after the response, though its `Connection` may have said `keep-alive`.
- **100-continue.** To an HTTP/1.1 request with a body and `Expect: 100-continue`, the server sends `100 Continue` as the handler starts to read the body, or before the head of a response whose body is a `Reader`, which may read it.
  - If the handler answers without reading it, the client may not send it, so the connection is closed after the response.
- **Closing.** A connection is closed once what the client still sends, as a body that the server did not read, has been read and dropped, for up to 2 seconds and 64 KiB, after the server has ended its writing side.
  - Why: so that the client gets the response rather than a reset. Closing the server cuts this short.
- Each connection is served in a function of its own that catches what it throws.
- **A failed accept.** A failure of an accept while the server is open rejects a promise that nothing awaits, which ends the program (see [functions that await](functions.md#functions-that-await)).
  - This happens on Windows, where libuv stops listening once it cannot make a socket for the next connection, as when the system runs out of them.
  - Elsewhere libuv drops a connection it cannot take, and one that its peer resets is served (see [std:net](#stdnet)).

#### Reading a request

- A body is read by `Content-Length`, or by its last chunk for `Transfer-Encoding: chunked`, whose extensions and trailer fields are dropped.
- A read of a body fails with an `IOError`:
  - `a body ended early` once the connection ends before it;
  - `a malformed body` for a chunk that is malformed, as a size that is not hexadecimal, which only spaces and tabs may follow, and only before its extensions; a line longer than 64 KiB; or a line of the chunks or the trailer that ends with a lone LF or holds a lone CR, as RFC 9112 has each end with CR LF.
    - Why: a proxy before the server that takes a lone LF or CR otherwise, as a line end where the server does not or the other way round, would find another end of the body, and so another request after it.
- After a read that fails, every later one fails so too, and the response gives `Connection: close` and closes the connection.

#### Requests answered without the handler

The server answers these without calling the handler, and closes the connection after each:

| Status | Request |
|---|---|
| 400 | A request line that is not three words. |
| | A method that is not a token. |
| | A target that holds a character that is not printable ASCII, or that neither starts with `/` nor is a URL of `http` or `https`, as `*`. |
| | A field that `Headers` does not take, or that has no `:`. |
| | A line that is not UTF-8, or that ends with a lone LF or holds a lone CR. |
| | A `Content-Length` that is not digits alone. |
| | A `Host` that is empty, holds a character that is not printable ASCII, or holds `/`, `\`, `?`, `#` or `@`, as it would change the path of the URL; a second `Host`; an HTTP/1.1 request without one. |
| | An HTTP/1.0 request with `Transfer-Encoding`; one whose `Transfer-Encoding` names no coding, its empty elements dropped, or `chunked` more than once; one with both `Transfer-Encoding` and `Content-Length`, which could tell another end of the body to a proxy before the server. |
| 505 | A version other than HTTP/1.1 and HTTP/1.0. |
| 501 | A `Transfer-Encoding` other than `chunked`. |

These responses, and the 500 below, have an empty body.

- Why a lone LF or CR is refused: RFC 9112 has each line of the head end with CR LF, and a proxy before the server that ended a line otherwise would read other fields than the server.

#### Errors of the handler

- A handler that throws is answered 500, as one does that reads a body that ends before its `Content-Length`. What it throws is handed to the option `on_error` before the response is written, which by default writes it to stderr with its trace, as [`print_trace`](builtins.md#print_trace) does; what `on_error` throws is dropped.
- So is a `Response` of a status outside 200 to 599, of a `Reader` as its body, or of fields that `Headers` would not take, put in `fields` directly. Nothing is thrown then, so `on_error` is not called.
- The connection is closed then.

#### Writing a response

- The server writes `Content-Length` and `Connection` itself, in place of those the handler gives, but the `Content-Length` of a `Reader` body (below), and leaves out its `Transfer-Encoding`.
- It writes `Date`, the time of the response in the form of RFC 9110, `Thu, 29 Oct 2026 08:00:00 GMT`, unless the handler gives one.
- It writes the names of these fields as they are written here, and those of `Headers` as its `fields` hold them.
- **A `Reader` body** of a length that the handler gives in a `Content-Length` is sent with it, as it comes, and the connection may go on after it. One that ends before the length, or goes on after it, is sent up to where it ends or to the length, and ends the connection then, as the client cannot tell where the next response starts. A `Content-Length` that is not a length, or given twice, is answered 500.
- **A `Reader` body** without one has no `Content-Length`. It is sent with `Transfer-Encoding: chunked`, or to an HTTP/1.0 request as it is, ended by closing the connection.
  - What its reads give at once, without waiting, is joined, up to 64 KiB, into one chunk and one write, the last chunk with it once they give the end, so that a `Reader` of small pieces takes few writes.
  - What comes after a read that waits goes in the next, so it is not held back.
  - A read of it that fails closes the connection. That leaves its last chunk unsent, or, for HTTP/1.0, the body cut short, which the client cannot tell from a whole one.
- A response to `HEAD` has no body but its `Content-Length` or `Transfer-Encoding`; one of 204 or 304 has neither.

### Files

```lerta
import Server, serve_files from 'std:http'

await Server.create(port: 8080).serve(serve_files('public'))
```

`serve_files(root: String, { outside_links = false }): (Request) -> Promise<Response>` gives a handler that serves the files under a directory, as a static web server does. An empty `root` throws a `ValueError`, `serve the files under an empty root`, as the paths under it would start at the root of the file system; on Windows a drive alone, as `C:`, serves the current directory of that drive, as the system takes it. `outside_links`, a named parameter, as in `serve_files(root, outside_links: true)`, tells whether a symbolic link under `root` is followed outside it (see Symbolic links below).

- **Methods.** It takes `GET` and `HEAD`, and answers any other method 405, with `Allow: GET, HEAD`.
- **Paths.** The path of the URL, what follows its host up to the first `?` or `#`, is split at its `/`s, and each part decoded from `%XX`. The file is the parts joined under `root` with a single `/`, the empty parts and `.` left out: the separators that end `root`, as in `/` or `C:\`, are left out, since on Windows two at the start of a path would start a network share.
  - A path that has a `..` part, a part that holds `/`, `\` or a NUL once decoded, an escape that is not `%` and two hexadecimal digits, or a part that is not UTF-8 once decoded, is answered 400. So a request never reaches outside `root`, but through a symbolic link under it (below).
  - What names nothing, nor a file or a directory, is answered 404, with a body of text.
  - **Symbolic links** under `root` are followed, but what one names outside `root`, or hidden under it (below), is answered 404: what the path names, and a directory's `index.html`, are served only if their real paths, with every link resolved, are `root`'s real path or under it, and not hidden there. So a link put under `root` by mistake, or by one who may write there but not read outside, gives nothing.
    - The file is read by that real path, so that a link put in its place after the check is not followed, though one that replaces a directory on the way to it still is.
    - Its `Content-Type` is that of the name in the path, not of the file that a link names.
    - A path that cannot be resolved, as of a file removed meanwhile, or of a link that names nothing, is answered 404 too.
    - `outside_links: true` has links followed wherever they lead, as they are, with only the path's own names checked for hidden ones.
  - **Hidden files** are answered 404 too, as the files of a site often hold some that they do not mean to give, as `.git` or `.env`:
    - A path that has a part that starts with `.`, but for a first part of `.well-known`, which RFC 8615 gives the sites.
    - A path that has a part that holds a `~` followed by a digit, as the short names do that Windows gives files, as `GIT~1` for `.git`, which a FAT volume or a share of Windows also finds on other systems.
- **Directories.** A directory is served by its `index.html`, at a path that ends with `/`, so that the page's relative links resolve inside it. At a path without the `/`, it is answered 301 to the path with it, the query kept, by a `Location` relative to the path, as `./dir/` of `/a/dir`, so that it stays under a prefix that the path was served at, as by a proxy or a router that took it away. A directory without `index.html` is answered 404: no listing is made.
- **The response** has the file's contents as its body, a `Reader` of `open` of the size that `stat` gave as its `Content-Length` (above), and a `Content-Type` by the extension of its name, in any case: `text/html`, `text/css`, `text/javascript`, `text/plain` and `text/markdown` with `charset=utf-8`, the common types of images, fonts, JSON, XML, PDF and WebAssembly, and `application/octet-stream` for any other.
- **Validators.** It gives an `ETag`, `"<modified>-<size>"` of the file's modified time in whole seconds and its size in bytes, both in hexadecimal, a time before 1970 in the 64 bits of its two's complement, and a `Last-Modified`, the modified time in the form of `Date`.
  - It answers 304, without a body, with those two fields, where the client's copy is still good, as RFC 9110 tells: if the request has `If-None-Match`, where one of its tags, or `*`, is the ETag, `W/` left out of each; otherwise, where its `If-Modified-Since` is at or after the modified time.
  - An `If-Modified-Since` that is not in the form of `Date`, as the obsolete forms that RFC 9110 also reads, which no client sends now, is taken as none.
  - Why from the modified time and the size, not the contents: a request is answered without reading the file, as nginx does. A change within one second that keeps the size is not seen.

### The client

| Name | |
|---|---|
| `fetch(url: String, { method, headers, body, follow_redirects, timeout }): Promise<Response>` | Sends a request with a client that the program shares, as `Client().fetch` does. |
| `Client` | A class of `idle_timeout = 4.0`, the seconds it keeps a connection, `max_idle = 8`, the connections it keeps to each scheme, host and port, and `trusted: String? = nil`, the certificates in PEM that its `https` connections trust in place of the system's (see [connect_tls](#tls)), and the methods below. |

- `Client.fetch(url: String, { method = 'GET', headers: Headers = Headers(), body: Body = '', follow_redirects = true, timeout = 30.0 }): Promise<Response>` is resolved once the head of the response has come. Its [named parameters](functions.md#named-parameters) are given as `fetch(url, method: 'POST', body: 'hi')`; for `timeout`, see [timeouts](#timeouts).
- `Client.close()` closes the connections kept; the client keeps those it uses after.
- Cookies are not stored or sent by the client: a program reads `Set-Cookie` with `get_all` and writes `Cookie` itself.

#### URLs

- A URL is parsed as [std:url](#stdurl) parses it, of the scheme `http` or `https`, with a host and no user; its port is 80 or 443 if none is written. Its path and its query, `/` for an empty path, make the target of the request line.
- An `https` URL is fetched over a connection of `connect_tls` (see [TLS](#tls)), whose failure, as of a certificate that is not trusted, rejects the request.
- The fragment is left out.
- `fetch` throws a `ValueError`, `not an http URL: <url>`, for a text that `URL.parse` does not take, another scheme, a URL without a host or with a user.
- The path and the query are sent as `URL.parse` escapes them.

#### Sending a request

- Before it connects, it throws a `ValueError`, `not a method: <method>`, for a method that is not a token, and for fields that `Headers` would not take, put in `fields` directly.
- The client writes `Host` and `Content-Length` itself, in place of those it is given in any case.
- It writes the names of these, and of `Transfer-Encoding`, as they are written here, and those of `Headers` as its `fields` hold them.
- It leaves out `Connection`, as connections are kept alive by default in HTTP/1.1, and `Transfer-Encoding`.
- It writes a `Content-Length` for a body that is not empty, and for an empty one of `POST`, `PUT` and `PATCH`.
- **A `Reader` body** is sent with `Transfer-Encoding: chunked`, its chunks joined as the server's are.
  - It is sent on a new connection, as it cannot be sent again on one that the server has closed meanwhile.
  - The client reads the response while it sends it, as a server may answer before it has read the body. What is left of the body is then not sent, and the connection is not kept.
  - The `Reader` is closed once the final response has come, past those of redirects, or the request has failed.
  - A read of it that fails fails the request with its error.

#### Reading a response

- A response's body ends by its `Content-Length`; by its last chunk for `Transfer-Encoding: chunked`, whose extensions and trailer fields are dropped, and which goes before a `Content-Length`; or else with the connection.
- A `Content-Length` written twice is malformed, even with one value.
- A response to `HEAD`, and one of 204 or 304, has no body.
- A response of 100 to 199 is passed over for the one that follows it. A 101, which switches to another protocol, is rejected with an `IOError`, `switching protocols not supported`.
- It is rejected with an `IOError`:
  - `a malformed response` for a malformed response;
  - `a transfer coding not supported: <coding>` for another transfer coding;
  - `a response ended early` for a body read past where the connection ended;
  - `the connection closed before a response` for a connection that ends before the response.
- Malformed are: a line longer than 64 KiB, more than 256 lines of fields, and the chunks that the server would take as malformed, their lines and the trailer included.
- A field folded onto lines that start with a space or a tab is read as one, its lines joined by a space. It is malformed if longer than 64 KiB so joined; such a line before any field is malformed.

#### Timeouts

- `timeout` bounds each wait of a request, in seconds: for its connection, for each part of what it writes, of at most 128 KiB, for the head of each response, and for each chunk of the body as it is read.
- A wait that takes longer fails the request, or the read of the body, with an `IOError`, `a connection timed out`, `a write timed out` or `a response timed out`, and closes the connection.
- A negative `timeout` throws a `ValueError`, `a negative timeout: <value>`, before it connects. One of `0.0` fails each request, as no wait ends at once, and `INFINITY` of [std:math](std.md#stdmath) bounds none.
- A request that times out on a kept connection is not sent again, as the server has not closed it.
- It bounds each wait, not the whole: a server that sends each chunk within it keeps the request going, however long the whole takes. So does a body that is a `Reader`, each part of it written within it: each head of a response, as of a 100 and of the final one, is waited for within it once the body has been sent, unless it has come before. `timeout` of [std:async](std.md#stdasync) bounds the whole, as `await timeout(fetch(url), 10.0)` does up to the head of the response.
- A host's name is resolved on libuv's threads, which a timeout does not stop: one that takes longer fails the request, and holds its thread until the name is resolved.

#### Kept connections

- A connection is kept alive once the body of its response has been read to its end, or at once for a response without a body by its framing.
- It is not if the response ends with the connection, holds `close` in its `Connection` field, or is HTTP/1.0 without `keep-alive` there.
- The next request to the same host and port, as the URL writes them, is sent on the latest kept.
- One kept for `idle_timeout` seconds is closed instead, before the server, whose timeout may be about as long, closes it.
- A request of `GET`, `HEAD`, `PUT`, `DELETE`, `OPTIONS` or `TRACE` that fails on a kept connection before any of its response comes, as when the server has closed it meanwhile, is sent again on a new one.
- A connection that is not kept is closed once its body ends, and on a failure.
- A body left unread holds its connection, which closes once nothing holds it, or once the body, a `Reader`, is closed before its end.
- A read of a body that is cancelled, as by `timeout`, leaves its connection open, and the next read goes on from where it stopped.

#### Redirects

- A 301, 302, 303, 307 or 308 with a `Location` is followed to the URL it names, resolved against the request's as `resolve` of [std:url](#stdurl) does, unless `follow_redirects` is false, up to 20 in a row.
- It is rejected with an `IOError`:
  - `too many redirects: <url>` for one more;
  - `a malformed redirect: <location>` for a `Location` that is not an http URL, as `fetch` would take it.
- A 303 to a method other than `HEAD`, and a 301 or a 302 to `POST`, is followed with a `GET` without the body or its `Content-Type`.
- Another is followed with the method and the body, unless the body is a `Reader`, which has been read: the response is then given as it is.
- A redirect to another scheme, host or port leaves out `Authorization`, `Cookie` and `Proxy-Authorization`.
- The body of each response redirected is read to its end and dropped, so that its connection is kept, unless it is longer than 1 MiB: its connection is then closed.

## std:net

TCP and UDP over IPv4 and IPv6, and TLS over TCP, on the [event loop](functions.md#functions-that-await).

| Name | |
|---|---|
| `listen_tcp(host: String, port = 0): Listener` | Listens, at once, at the first address that the host resolves to, and at a free port if `port` is 0. Throws `cannot listen at <host>:<port>` on failure, including for a host that holds a NUL byte. |
| `connect_tcp(host: String, port: Int): Promise<Socket>` | Resolves the host and connects to each of its addresses in turn until one connects. Rejected with `cannot connect to <host>:<port>` if none does, including for a host that holds a NUL byte. A cancel gives up the connect. |
| `Listener` | A struct of `port: Int`, the port it listens at, and the methods `accept(): Promise<Socket>` and `close()`. |
| `inherit_socket(): Promise<(Listener \| Socket)?>` | Takes the TCP socket that the program that ran this one gave it, as `share` of [run](std-io.md#the-options-of-run): a `Listener`, with its port, or a connected `Socket`. Nil if it gave none, as `LERTA_INHERITED` is not `socket` then, and for each call after the first. Rejected with an `IOError`, `cannot take the socket that the program was given`, if it cannot be taken. |
| `Socket` | A struct of `reader: Reader`, of [std:io](std-io.md#stdio), `peer: Peer?`, and the methods `write(data: String \| Binary): Promise`, `end(): Promise` and `close()`. |
| `bind_udp(host: String, port = 0): UDPSocket` | Binds, at once, at the first address that the host resolves to, and at a free port if `port` is 0. Throws `cannot bind at <host>:<port>` on failure, including for a host that holds a NUL byte. |
| `UDPSocket` | A struct of `port: Int`, the port it is bound at, and the methods `send(data: String \| Binary, host: String, port: Int): Promise`, `receive(): Promise<Datagram>` and `close()` (see [UDP](#udp)). |
| `Peer` | A struct of `host: String`, a numeric address without brackets, and `port: Int`: where the other end of a connection is. |
| `Datagram` | A struct of `data: Binary`, and `host: String` and `port: Int`, where it came from, `host` a numeric address without brackets. |

- **accept** gives the next connection. It is rejected with `cannot accept at <host>:<port>` on failure.
  - It throws a `ValueError`, `a Listener is accepted by another accept that has not ended`, while another accept is pending, as a `Reader` does.
- **A Socket.**
  - Its `reader` reads what comes in chunks, nil at the peer's end.
  - `write` is resolved once the data has been handed to the system, so that a writer faster than the network waits.
  - `end()` closes the writing side, read by the peer as its end once what was written has gone.
  - `close()` closes both.
  - Its `peer` is read once it is connected, of a socket that `accept` gives and one that connects alike, and nil for a peer that had gone (below). A peer of IPv4 is written as IPv4, as `127.0.0.1`, also to a listener at an address of IPv6, as `::`, which the system gives it as `::ffff:127.0.0.1`.
  - A failure of a read or a write is rejected with `cannot read from <address>` or `cannot write to <address>`, the address that of the peer.
  - A write to a peer that has gone fails so, rather than ending the program by SIGPIPE.
- A port outside 0 to 65535 throws a `ValueError`.
- An address is written `<host>:<port>`, with an IPv6 address in brackets, as `[::1]:80`.
- **Lifetime.** A socket or a listener closes once nothing holds it.
  - It keeps the program running only while a read or an accept of it waits, so that one left open does not keep the program from ending; a write that is under way does.
- **close** fails what waits for the socket or the listener, a read or an accept, and what is asked of it after the close, but `close` itself, which does nothing then. A write that is under way may still go out.
- **Cancels.** A cancelled read loses nothing, as the next read gets what comes. A cancelled accept leaves the connection for the next. A cancelled write goes on, which cannot be stopped.
- **A peer that has gone.** A connection whose peer's address cannot be read, as one that its peer resets before an accept takes it, is given all the same, its address `a peer that has gone`. Its reads fail or end, so that a server goes on accepting.
- **Accepting.** The connections that come wait in the system's queue until an `accept` takes them: a listener that has never accepted takes none, so that one given to another program (see `share` of [run](std-io.md#the-options-of-run)) leaves them all to the programs that accept. Once it has accepted, it may take one that comes while no accept waits, which the next `accept` gives.
- **Serving.** A server serves each connection in a function of its own that it does not await, `spawn serve(await listener.accept())`. That function must catch what it throws, since a rejected promise that nothing awaits ends the program (see [functions that await](functions.md#functions-that-await)).

### IP addresses

| Name | |
|---|---|
| `IPAddress` | A struct of `bytes: Binary`, the 4 of an IPv4 address or the 16 of an IPv6 one; another length throws a `ValueError`, and so do the 16 of an IPv4-mapped address, which is held as IPv4 alone, so that one address has one value. |
| `IPAddress.parse(text: String): IPAddress?` | The address of the text, as a `Peer`'s host writes it, or nil. |
| `IPNetwork` | A struct of `address: IPAddress` and `prefix: Int`: the addresses whose first `prefix` bits are those of `address`. A prefix outside 0 to the bits of the address throws a `ValueError`. |
| `IPNetwork.parse(text: String): IPNetwork?` | The network of `<address>/<prefix>`, as CIDR writes it, `10.0.0.0/8` or `2001:db8::/32`, or of an address alone, of all its bits; or nil. |
| `network.contains(address: IPAddress): Bool` | Whether the address is in the network. |

- **parse** takes IPv4 as four decimal numbers up to 255 apart by `.`, without leading zeros, which some read as octal; and IPv6 as RFC 3986 writes it, without brackets nor a zone, as `%eth0`, an IPv4 address at its end written as IPv4 alone is.
  - An IPv4-mapped IPv6 address, `::ffff:192.0.2.1`, is taken as the IPv4 address, as a `Peer` writes it, so that a network of IPv4 contains it. Of a network, its prefix counts the 96 bits before the IPv4 address, which are left out: `::ffff:10.0.0.0/104` is `10.0.0.0/8`, and one under 96, as `::ffff:0:0/80`, which would take addresses that are not IPv4-mapped, gives nil.
- **to_string** writes IPv4 as `192.0.2.1`, and IPv6 as RFC 5952 does: in lower case, without leading zeros, the first longest run of two zero groups or more as `::`. A network is written `<address>/<prefix>`.
- **contains** compares the first `prefix` bits, so the bits of `address` after them do not count: `10.1.2.3/8` is the network of `10.0.0.0/8`, as nginx and others take it. A network of one version contains no address of the other.
  - Why a struct of the address and the prefix, and not a mask too: one constructed with its fields could hold a mask that differs from its prefix; comparing the bits costs no more.

### TLS

```lerta
import connect_tls from 'std:net'

socket := await connect_tls('example.com', 443)
await socket.write("HEAD / HTTP/1.1\r\nHost: example.com\r\nConnection: close\r\n\r\n")
print await socket.reader.read_line() else 'end'
```

| Name | |
|---|---|
| `connect_tls(host: String, port: Int, { trusted: String? }): Promise<Socket>` | Connects as `connect_tcp` does, then does the TLS handshake, and is resolved once it has verified the server's certificate. `trusted` holds the certificates in PEM that the connection trusts in place of the system's: `connect_tls(host, port, trusted: pem)`. |
| `upgrade_tls(socket: Socket, host: String, { trusted: String? }): Promise<Socket>` | Starts TLS as a client on a TCP socket whose protocol says so in plain text first, as STARTTLS does, and is resolved as `connect_tls` is, with a `Socket` over the same connection, verified for the host. Nothing reads or writes the plain socket after it. |
| `listen_tls(host: String, { certificates: String, key: String, port = 0 }): Listener` | Listens as `listen_tcp` does, for TLS connections: `certificates` is the chain of certificates in PEM that the server presents, its own first, and `key` the private key of its certificate in PEM. |

- TLS 1.2 and 1.3, through [Mbed TLS](../internals/platforms.md#mbed-tls), with ECDHE key exchange, AES-GCM and ChaCha20-Poly1305, and certificates of ECDSA or RSA keys.
- A TLS connection is a `Socket` as a TCP one is, and its `Listener` accepts `Socket`s; what is read and written goes encrypted over the TCP connection.
- **Verification.** The client verifies that the server's certificate is valid now, names the host, as a name or an IP address, and is signed through its chain by a trusted certificate, and sends the host as the server's name (SNI), but not an IP address, which RFC 6066 forbids there. The server asks no certificate of the client.
  - The trusted certificates are the system's without `trusted`: on Windows, those of its store of trusted roots, which holds only the roots that Windows has fetched, so a chain that none of them signs is checked by Windows itself, which fetches the root, or a certificate of the chain that the server leaves out, as Edge's chains are (the program waits for each fetch, at most 5 seconds); elsewhere, those of the first of the files where the systems keep them, `/etc/ssl/certs/ca-certificates.crt`, `/etc/pki/tls/certs/ca-bundle.crt`, `/etc/ssl/ca-bundle.pem`, `/etc/pki/tls/cacert.pem`, `/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem` and `/etc/ssl/cert.pem`, as Go looks for them. They are read once, at the first connection that needs them.
  - A connect whose handshake fails is rejected with `cannot connect to <host>:<port> by TLS: <reason>`, the reason one of `the certificate has expired`, `the certificate is not valid yet`, `the certificate is not of the host`, `the certificate is not signed by a trusted authority`, `the certificate is not valid`, `the connection ended during the TLS handshake`, or what Mbed TLS tells.
  - An `upgrade_tls` whose handshake fails is rejected with `cannot start TLS with <host>: <reason>`, of the same reasons; a host that holds a NUL byte, with `cannot start TLS with <host>`.
  - It throws an `IOError`, `no trusted certificates on the system`, where none of those files is there.
- **Starting TLS** refuses, with a `ValueError`, a socket that is already of TLS, `the socket is already of TLS`, an empty host, `no host to verify the certificate of`, and a socket that has bytes from before TLS that no read has taken, in its reader or come since, `bytes came before TLS that no read has taken`: a peer, or one in the middle, could send them in plain text to have them read as if TLS had brought them. A read under way throws as a second read does (see [Reader](std-io.md#reader)).
- **The server's handshake** starts as `accept` gives the socket, without holding up the next accept, and its reads and writes wait for it. A failed one, as with a client that does not trust the certificate, fails each read and write with what Mbed TLS tells.
- **Certificates and keys** that do not parse throw a `ValueError`: `no certificate in the trusted certificates`, `not a certificate chain in PEM`, `not a private key in PEM, or not one of the certificate`, or `a NUL byte in the certificates` or `the key`.
- **The end.** `end()` tells the peer that nothing more is sent before it ends the writing side, and a read gives nil once the peer has told so. Before the handshake is done, `end()` ends the writing side alone, without waiting for it, which fails the handshake, and the writes that wait for it. The end of the TCP connection without it is an end too: a protocol over it that knows its lengths, as HTTP does, tells one cut short.
- **Failures** of reads and writes are those of TCP, or what Mbed TLS tells of what the peer sent, as of a TLS 1.3 key update, which Mbed TLS does not take; a close, cancels and the lifetime are as of a TCP `Socket`.

### UDP

```lerta
import bind_udp from 'std:net'

socket := bind_udp('127.0.0.1')
await socket.send('ping', '127.0.0.1', socket.port)
datagram := await socket.receive()
print datagram.data.text()!
```

- **send** sends the data as one datagram to the first address of the socket's family, IPv4 or IPv6, that the host resolves to. It is resolved once the datagram has been handed to the system, and rejected with `cannot send to <host>:<port>` on failure, as for a datagram too large or a host of the other family.
  - A numeric host is not resolved. A name is resolved on the thread pool, and the socket keeps the address of the name that it resolved last, with its port, for a second, so that the sends that follow to it are not resolved again.
- **receive** gives the next datagram, whole, an empty one too. It is rejected with `cannot receive at <host>:<port>`, where the socket is bound, on failure.
  - It throws a `ValueError`, `a UDPSocket is received by another receive that has not ended`, while another receive is pending, as a `Reader` does.
- **Lifetime, close and cancels** are as of a `Socket`, a receive for a read and a send for a write, but a cancelled send to a name that is still being resolved is given up.

## std:url

URLs, by the generic syntax of RFC 3986.

```lerta
import URL from 'std:url'

url := URL.parse('https://example.com/a/b%20c?q=x+y#top')!
print url.host!
print url.path_parts()!
print url.query_pairs()!
print url.resolve('../d')!
```

```output
example.com
['a', 'b c']
[('q', 'x y')]
https://example.com/d
```

| Name | |
|---|---|
| `URL` | A struct of its parts as they are written, escapes and all: `scheme: String`, in lower case; `user: String?`, the part of the authority before its `@`; `host: String?`, without the brackets of an IPv6 address, nil without an authority (`mailto:x@y`) and empty for an empty one (`file:///etc`); `port: Int?`; `path: String`, which may be empty; `query: String?` and `fragment: String?`, after their `?` and `#`, nil without them and empty for `?` or `#` alone. |
| `URL.parse(text: String): URL?` | The URL of the text, which starts with its scheme, or nil if it is not one. |
| `url.to_string(): String` | The URL as text, from its parts, so that `{ url..., path: '/b' }` makes another. It is [converted](std-data.md#a-types-own-conversion) as this text, as std:json writes it: one that `URL.parse` does not take is an error, `not a URL: <text>`. |
| `url.path_parts(): String[]?` | The parts of the path between its `/`s, each as `percent_decode` gives it: `/a/b%20c` gives `a` and `b c`, `/` one empty part, an empty path none. Nil if one does not decode. A part may be `.` or `..` decoded from escapes, as `%2E%2E`, which parsing does not take out: a program that makes a file's path of them refuses those. |
| `url.query_pairs(): (String, String)[]?` | The names and values of the query, as an HTML form encodes them, decoded: a `+` is a space; a pair without `=` has an empty value; empty pairs are skipped. Nil if one does not decode. |
| `url.resolve(reference: String): URL?` | The URL that the reference names relative to this one, as RFC 3986 resolves it, or nil if it does not parse. |
| `encode_query(pairs: (String, String)[]): String` | The pairs as an HTML form encodes them: a space as `+`, and each byte of the UTF-8 of other characters but ASCII letters and digits, `-`, `.`, `_`, `~` and `*` as `%XX`. |
| `percent_encode(text: String): String` | The text with each byte of the UTF-8 of its characters but ASCII letters and digits, `-`, `.`, `_` and `~` as `%XX`, as a part of a path or a value of a query is written. |
| `percent_decode(text: String): String?` | The text with each `%XX` as its byte, or nil if a `%` starts no such escape or the bytes are not UTF-8. |

- **What parses.** A scheme of a letter and then letters, digits, `+`, `-` and `.`; a user of printable ASCII without `\`, and a host of printable ASCII without `/`, `\`, `?`, `#`, `@`, `[`, `]`, `:`, `%`, `|`, `^`, `<` and `>`, which a browser would read as another host, or an IPv6 address in brackets, of eight groups of hex digits or fewer with `::`, the last two of which may be an IPv4 address; a port of up to five digits, at most 65535, or none after a `:`. A host that is not ASCII, which needs IDNA, does not parse.
- **Escapes.** In the path, the query and the fragment, the characters that the WHATWG URL Standard escapes are written as `%XX` of each byte of their UTF-8 as they are parsed: controls and those beyond ASCII; a space, `"`, `<` and `>`; `^`, `` ` ``, `{` and `}` in the path, `'` in the query and `` ` `` in the fragment. A `%` is kept, as it may start an escape already written.
- **Dot segments** of the path, `.` and `..`, are taken out as it is parsed, and as a reference is resolved, as RFC 3986 does: `http://h/a/./b/../c` has the path `/a/c`.
- A `URL` that a program makes is written as its parts are: `to_string` escapes nothing, and leaves out a user and a port without a host. A path that does not start with `/` with a host is written after a `/`, so that it is not read back as a part of the host. A path that starts with `//` without a host, as `..//x` resolved against `foo:/a` gives, is written after `/.`, `foo:/.//x`, so that it is not read back as a host, as the WHATWG URL Standard writes it.
- Why the parts as they are written: decoded, an escaped `/` of a path, `%2F`, could not be told from one that separates its parts, nor an escaped `&` of a query from one that separates its pairs.
- A request's `url` (see [std:http](#stdhttp)) is a `String`, which `URL.parse` parses.

