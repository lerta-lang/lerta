# Standard modules for input and output

Files, streams, paths and processes. The other standard modules, and what they all share, are in [Standard modules](std.md).

## std:io

### Files

| Name | |
|---|---|
| `read_file(path: String): Promise<Binary>` | The contents of a file. Rejected with `cannot read file: <path>` on failure, including for a path that holds a NUL byte and for a file that is not regular, such as a FIFO or a device. |
| `read_text(path: String): Promise<String?>` | The contents as a `String`, read as `read_file` reads them, or nil if they are not valid UTF-8. Rejected as `read_file` is. |
| `write_file(path: String, data: String \| Binary): Promise` | Replaces the contents of a file, creating it if needed, with the data: a Binary's bytes, or a String's UTF-8. Rejected with `cannot write file: <path>` on failure. |
| `copy_file(from: String, to: String): Promise` | Copies the contents of a file, replacing a file at `to` (below). |
| `remove_tree(path: String): Promise` | Removes a file, or a directory with everything in it (below). |
| `remove_file(path: String)` | Removes a file, or a symbolic link, not what it links to. Throws `cannot remove file: <path>` on failure, including for a directory, a path that names nothing, an empty path or one that holds a NUL byte. |
| `is_file(path: String): Bool` | Whether the path names a regular file, through symbolic links. False where `stat` gives nil, and for a directory. |
| `is_dir(path: String): Bool` | Whether the path names a directory, through symbolic links. False where `stat` gives nil, and for a file. |
| `stat(path: String): FileStatus?` | What the path names, through symbolic links, or nil if nothing is there or its status cannot be read, as for a dangling link, a loop of links or a path that holds a NUL byte. |
| `FileStatus` | A struct of `kind: FileKind`, `size: Int`, in bytes, and `modified_time: Float`, when it was last modified, in seconds since the Unix epoch, as `time` of [std:time](std.md#stdtime) tells them. |
| `FileKind` | An enum of `FILE`, `DIR` and `OTHER`, as a device. |
| `list_dir(path: String): String[]` | The names of the entries of a directory (below). |
| `list_tree(path: String, enters: (String) -> Bool = (_) -> true): String[]` | The files under a directory, at any depth, as paths from it, entering only the directories whose names `enters` takes (below). |
| `make_dir(path: String)` | Makes a directory and any of its parents that are missing; a directory that is there already is no failure. Throws `cannot make directory: <path>` on failure, including for an empty path or one that holds a NUL byte. |
| `make_temp_dir(): String` | Makes a new, empty directory for temporary files, and gives its path (below). |
| `rename(from: String, to: String)` | Moves a file or a directory (below). |
| `make_link(target: String, path: String)` | Makes a symbolic link at `path` to `target` (below). |
| `real_path(path: String): String` | The absolute path of what the path names, without `.`, `..` or symbolic links (below). |

- `open` and `create` are under [open and create](#open-and-create).
- `read_file`, `write_file`, `remove_tree` and `copy_file` run on the event loop, at the same time as each other and as the program. So one that depends on another, as a read of a file that a write makes, awaits it first.

#### copy_file

- On POSIX systems, a new copy takes the permissions of the file, less the umask and without the setuid, setgid and sticky bits.
- A file replaced keeps those of its own permissions that the file has too, so that the copy of a private file is not readable by others.
- Rejected with `cannot copy file: <from>` on failure, including:
  - for a path that holds a NUL byte;
  - for a directory;
  - for a copy onto the file itself, which is left as it was;
  - on POSIX systems, for a copy onto a file that the user does not own and that the copy would make private.

#### remove_tree

- A symbolic link is removed, not what it links to; on POSIX systems, even when a `/` follows its name.
- Rejected with `cannot remove: <path>` on failure, including for a path that names nothing or holds a NUL byte, and, before anything is removed, for one whose last part is `.` or `..`.
- On Windows, a read-only file is removed too.

#### list_dir

- The names are without `.` and `..`, in the order of their bytes.
- Throws `cannot list directory: <path>` if the path does not name a directory that can be read, is empty or holds a NUL byte.
- Throws a `ValueError`, `a name is not valid UTF-8 in the directory: <path>`, if a name is not valid UTF-8.
- On Windows, whose names are UTF-16, a name that is not valid UTF-16 is read with U+FFFD in place of what is not, as the other paths that Windows gives are.

#### list_tree

- A file is anything that is not a directory, a link that leads nowhere among them.
- The paths are depth first, each directory's entries in the order that `list_dir` gives, and joined by `/`: `sub/a.txt`.
- Links are followed, but a link to a directory that is being listed, as `..` is, is not entered, as its listing would never end.
- Throws as `list_dir` does for the path and for each directory under it, and as `real_path` does.

#### make_temp_dir

- The directory is made in the system's directory for temporary files:
  - on POSIX systems, the first of `TMPDIR`, `TMP`, `TEMP` and `TEMPDIR` that is set, or else `/tmp`, also if that is set empty;
  - on Windows, `GetTempPathW`.
- Throws, as `real_path` does, if its path is not valid UTF-8.
- Throws `cannot make a temporary directory` on failure.

#### rename

- It replaces a file at `to`; on POSIX systems, the replacement is atomic.
- A directory also replaces an empty directory at `to` on POSIX systems, but not on Windows.
- Throws `cannot rename: <from>` on failure, including when `to` is a directory that is not empty, or a path holds a NUL byte.

#### make_link

- `target` is written as it is, relative to the link's directory unless it is absolute, and need not be there.
- On Windows, `/` in either is written `\`, and the link is to a directory if the target is one when it is made. Making it needs developer mode or the privilege to make links.
- Throws `cannot make link: <path>` on failure, as when something is at `path`.

#### real_path

- Throws `cannot resolve path: <path>, as its path is not valid UTF-8` if the real path is not, as a path a POSIX system gives may be: a `String` is UTF-8. On Windows, whose paths are UTF-16, what is not valid UTF-16 is read as U+FFFD, as `list_dir` reads a name.
- Throws `cannot resolve path: <path>` if it names nothing, or holds a NUL byte.
- On POSIX systems, the system works a path out as it reads it. So a `..` names the directory above the one that a symbolic link before it points into, and a path through a name that is not there names nothing.
- On Windows, it works `.` and `..` out as text first. So a `..` cancels the name before it, a link or not, there or not.

### open and create

| Name | |
|---|---|
| `open(path: String): Reader` | Opens a file for reading, at once, as it is one system call, and gives a [Reader](#reader) of it. Throws `cannot open file: <path>` on failure, including for a path that holds a NUL byte and for a file that is not regular, as `read_file` does. |
| `create(path: String): FileWriter` | Opens a file for writing, emptied or made, at once, and gives a `FileWriter` of it, a `Writer`. Throws `cannot create file: <path>` on failure, including for a path that holds a NUL byte. |
| `FileWriter` | A class of a `Writer` of a file, with `flush` (below). |

The `Reader` of `open`:

- It reads chunks of up to 64 KiB on the event loop, from where the chunks before it ended, so that a file larger than memory is read a piece at a time.
- A read that fails rejects the read with `cannot read file: <path>`, and every later one gives the end.
- A read that is cancelled lets the next read the same bytes.
- `close()` closes the file, once a read under way has ended; a read after it gives the end. A `Reader` that nothing holds any more closes it too.

The `FileWriter`:

- It gathers what is written in a buffer, which it writes out on the event loop once it holds 64 KiB.
- A write that fills the buffer is resolved once the bytes are written out, as for `stdout`.
- `flush(): Promise` is resolved once all that was written before it is in the file.
- A write out that fails rejects the write, the flush or the end that waits for it, and every later one, with `cannot write file: <path>`.
- `end(): Promise` writes out the rest, as a flush does, and closes the file, even if that write out fails; it is resolved once the file is closed. A write or a flush after it is rejected with `cannot write to a file that has ended`, and a later end is settled as the first.
- A writer that nothing holds any more writes out the rest at once, unless it has ended, and closes the file.
  - A failure then has no one to tell, so a program that needs to know, or that reads the file next, ends it first.

### Reader

A class, exported, that reads a stream in chunks through a buffer.

| Member | |
|---|---|
| `read_chunk: () -> Promise<Binary?>` | A field: gives the next chunk, or nil at the end. |
| `on_close: (() -> void)?` | A field: what `close` calls. |
| `read_line(max = INT_MAX, crlf = false): Promise<String?>` | The next line, without its `\n` and a `\r` before it, or nil at the end; with `crlf`, a line that only `\r\n` ends, as network protocols have it. |
| `read(max: Int): Promise<Binary?>` | The bytes there are to read, at most `max`, or nil at the end. |
| `read_exactly(count: Int): Promise<Binary?>` | `count` bytes, or nil at the end. |
| `read_all(): Promise<Binary>` | All that is left. |
| `buffered(): Int` | The bytes that `read_chunk` has given and no read has taken yet, including those that a read that threw left for the next. While a read is under way, whose bytes are not counted yet, it throws (see below). |
| `close()` | Tells the source that nothing reads it any more. |

- **read_line** throws:
  - a `ValueError` for a negative `max`;
  - a `ValueError`, `a line is not valid UTF-8`, for a line that is not;
  - with `crlf`, a `ValueError`, `a line holds a \r or a \n alone`, for a line whose `\n` has no `\r` before it, or that holds a `\r` that no `\n` follows; the last line, which the end ends, needs no `\r\n`;
  - each `ValueError` of a line takes the line, so that the next read goes on after it;
  - a `LineTooLongError`, exported too, `a line is longer than <max> bytes`, once more than `max` bytes, a `\r` among them, have come before its `\n`.
- **read** waits for bytes only if there are none. So `read(0)` takes none and tells whether the end has come.
- **read_exactly** throws an `IOError`, `the end came after <n> of <count> bytes`, once the end comes after some of them.
- `read` and `read_exactly` throw a `ValueError` for a negative `max` or `count`.
- **One read at a time.** A read must end before the next one starts: one that starts while another is pending throws a `ValueError`, `a Reader is read by another read that has not ended`, as `buffered` does then.
- **A read that throws or is cancelled** leaves what it has taken from the chunks for the next.
  - A cancel cancels the chunk it waits for, if it waits for one (see [cancellation](functions.md#cancellation)).
  - A chunk that `read_chunk` has given but the read has not taken yet is lost, unless `read_chunk` keeps it for the next call itself, as that of `stdin` does.
- A read of `stdin` keeps the program running until it ends, as a timer does, even if nothing awaits it.
- **close** calls `on_close`, if the `Reader` is made with it; it does nothing else.

### Writer

An interface, exported, of what data is written to, as a stream.

| Member | |
|---|---|
| `write(data: String \| Binary): Promise` | Writes the data. |
| `end(): Promise` | Closes it, so that its reader reads its end. Resolved once at least what it holds of the writes before it is written, or rejected if that failed; a write under way is settled on its own, which an end may not wait for, as those of a `Socket` and a `Pipe` do not. |

- A write after the end is rejected, but by `stdout` and `stderr`, whose `end` only flushes (see [stdout and stderr](#stdout-and-stderr)).
- `stdout`, `stderr`, a `Buffer`, a `FileWriter`, the `writer` of a `Pipe`, and a `Socket` of [std:net](std-net.md#stdnet) are `Writer`s.

### Buffer

A class, exported, of a `Writer` that keeps what is written, as `run` of [std:process](#stdprocess) keeps a program's output: `output := Buffer()`, then `run('tool', stdout: output)` and `output.text()`.

| Member | |
|---|---|
| `limit: Int?` | The most bytes that it keeps; else no limit. A negative one throws a `ValueError` at construction. |
| `binary: Binary` | What has been written. |
| `text(): String?` | That as text, or nil if it is not valid UTF-8. |

- A write is resolved at once. One that would take it past `limit` is rejected with an `IOError`, `more than <limit> bytes written to a buffer`, and adds nothing; given to `run`, that stops the program (see [the options of run](#the-options-of-run)).
- After the end, `binary` and `text` still read what it holds, and a write is rejected with an `IOError`, `cannot write to a buffer that has ended`.

### Pipe

A struct, exported, of a `writer` and a `reader`, a `Reader` that reads what the `writer` writes, in its order.

- Why: so that one program that `run` of [std:process](#stdprocess) starts may read what another writes: `run('a', stdout: pipe.writer)` beside `run('b', stdin: pipe.reader)`.
- **Writes.** A write is resolved once the reader has taken its chunk, so that a writer waits for its reader.
  - An empty one is resolved at once.
  - One that is cancelled before its chunk is taken writes nothing; one cancelled after is resolved, as its data has gone to the reader.
- **End.** Once the `writer` has ended, the reader reads nil after the rest, an `end` after it does nothing, and a write is rejected with an `IOError`, `cannot write to a pipe that has ended`.
- **fail.** The `writer` also has `fail(error: Error)`, which ends it so that the reader, after the rest, throws the error in place of reading nil, at every read.
  - Why: so that its reader can tell a stream cut short from one that ended.
  - A `fail` or an `end` after the end does nothing, and a `fail` once the reader has closed leaves it reading nil.
  - A program that reads a system pipe (below) reads its end.
- **A closed reader.** Once the `reader` of a pipe that is not a system pipe is closed, it reads nil after what its buffer still holds, and the chunks not taken yet are dropped.
  - Their writes and every later one are rejected with an `IOError`, `cannot write to a pipe whose reader has closed`, as a write to a system pipe whose reader has gone fails.

#### System pipes

- A `Pipe` that `run` is given itself, before anything has used it, becomes a pipe of the system, which the programs share, so that their data does not go through this program: `run('a', stdout: pipe)` beside `run('b', stdin: pipe)`.
- A program that takes an end holds it, and this program no longer does. So the program that reads reads the end once the program that writes has ended, and the program that writes fails, once the program that reads has ended, as a write to such a pipe does: by SIGPIPE on POSIX systems.
- An end is taken by one program, as a `writer` is ended by the first `run` it is given, but by both outputs of one.
- The `reader` and the `writer` read and write the ends that no program has taken, through the system; a write is resolved once the system has taken it.
- At an end that a program has taken, the `reader` reads nil, a write is rejected as after an end, and a `fail` does nothing, as after an end. A `run` given that end again reads nothing or fails so.
- The `reader`'s `close` and the `writer`'s `end` close this program's end. A write fails then with an `IOError` of the system, `cannot write to a pipe`, once no end that reads is left.
- A `Pipe` that `run` is given once it has been used is read or written as its `reader` and `writer` are.

### stdout and stderr

`Writer`s of the standard output and error, which also have:

| Method | |
|---|---|
| `flush(): Promise` | Resolved once all that was written before it is written out. |
| `is_terminal(): Bool` | Whether the stream goes to a terminal; a console on Windows, where the terminals of MSYS2 and Cygwin are pipes. |
| `uses_color(): Bool` | Whether to color what is written to it, as tools do: false if `NO_COLOR` is set and not empty, else true if `FORCE_COLOR` is set and not empty, else false if `TERM` is `dumb`, else `is_terminal()`. |
| `styled(text: String, styles: Style[]): String` | The text in the styles, as escape sequences of a terminal, if `uses_color()`; else, or with no style, the text as it is. `Style` has `BOLD` and the colors `BLACK`, `RED`, `GREEN`, `YELLOW`, `BLUE`, `MAGENTA`, `CYAN`, `WHITE` and `GRAY`. |

- **One buffer.** They write through one buffer for both, to a terminal or not, in the order of the writes, so that the output keeps its order where the two go to the same place.
- The buffer is written out on the event loop when it holds 64 KiB or more, on `flush`, before each `print` and `print_error` (see [builtins](builtins.md)), before `run` starts a program, and at exit.
- **Writes.** A write that leaves the buffer under 64 KiB is resolved at once. One that fills it is resolved once its bytes are written out, so that a program that writes faster than its reader reads waits for it.
- **Failures.** Once the bytes of a stream fail to be written out, the writes and flushes that wait for them, and every later write and flush of the stream, are rejected with an `IOError`, `cannot write to stdout` or `cannot write to stderr`. A write resolved at once is not.
  - Once a write to `stdout` or `stderr` fails, its later output is dropped.
  - Once one to `stdout` fails, the program exits with code 1 if it would exit with 0.
- **SIGPIPE.** A write to a pipe whose reader has closed it, as in `program | head -1`, ends the program on POSIX systems by the signal SIGPIPE, which shells report as status 141, as it does C programs, even if the program was started with SIGPIPE ignored.
  - Why: so that a program that writes on and on stops with its reader.
  - On Windows, which has no such signal, the write fails as any other.
- **Windows.** A write to a console is written as UTF-16, so it shows whatever the console's code page. No newline becomes CRLF.
- **Closed streams.** On POSIX systems, a stdout or stderr closed when the program starts is opened read-only on `/dev/null`, so writes to it fail.
- **end** only flushes, and so is rejected as a flush is, and leaves the stream open: the program writes on to them after a `run` that is given one, which ends it, and their reader does not read its end.
- On Windows, a console is set at start to show the escape sequences of colors, and left so at exit.
- Their type, `StandardOutput`, is a class that is not exported, so that no other is made, not even by a literal: code that flushes names `stdout` or `stderr` itself.

### stdin

- A `Reader` of the standard input, which reads it on the event loop in chunks of up to 64 KiB, through a buffer that its methods share.
- A closed stdin reads as empty.
- On Windows, a console is read as UTF-16 and given as UTF-8, and a line that begins with Ctrl-Z ends the input.
- A read that fails is rejected with an `IOError`, `cannot read stdin`.
- A program that `run` of [std:process](#stdprocess) starts may share it (see [the options of run](#the-options-of-run)).

## std:process

| Name | |
|---|---|
| `argv: String[]` | The command-line arguments, without the program name, read when the module runs, each part that is not valid UTF-8 read as U+FFFD (see [conversions](types.md#conversions)). |
| `program: String` | The last name of the path that the program was started by, as a usage message names the program: `tool` for `/usr/bin/tool`, and on Windows, where `\` separates names too, without `.exe`. Empty if the program was started without one. Read as `argv` is, where not valid UTF-8. |
| `executable(): String` | The absolute path of the program's executable file, as the system tells it: what the program runs to run itself again, as `run(executable(), 'worker')`. Throws an `IOError`, `cannot read the path of the program`, if the system does not tell it, or if it is not valid UTF-8. |
| `exit(code: Int): never` | Runs the functions of `at_exit` that have not run yet, writes out the buffer of `stdout` and `stderr` and ends the program with the exit code, from 0 to 255; another code throws a `ValueError`. A failed write to `stdout` turns 0 into 1 (see [stdout and stderr](#stdout-and-stderr)). |
| `at_exit(f: () -> Promise)` | Adds a function that the program awaits as it ends (below). |
| `run(command: String, args: String..., { stdin, stdout, stderr, cwd, env, kill_after, share }): Promise<Exit>` | Runs a program with the arguments, and the [named parameters](functions.md#named-parameters) below. |
| `Output` | An enum of where `run` sends a program's output or errors besides a `Writer` or a `Pipe`: `DISCARD` and `STDOUT` (see [the options of run](#the-options-of-run)). |
| `Exit` | A struct of how a program ended (below). |
| `cwd(): String` | The absolute path of the current directory, which relative paths start from. Throws `cannot read the current directory` on failure, and `cannot read the current directory, as its path is not valid UTF-8` if it is not. |
| `env: Map<String, String>` | The environment variables, by name, which `run` gives the programs that it runs: `env['HOME']`, `env['LANG'] = 'C'`, `env.remove 'LANG'` (below). |
| `Platform` | `enum Platform`: `'macos'`, `'linux'` and `'windows'`, the systems that a program may be built for. |
| `platform: Platform` | The system the program is built for, which the compiler writes in the code: a member of `enum Platform`, `'macos'`, `'linux'` or `'windows'`. |
| `optimized: Bool` | Whether the program is built optimized, as by `-O`, which the compiler writes in the code. |
| `cpu_count: Int` | The number of CPUs that the program may run on when the module runs, at least 1. |
| `process_id: Int` | The ID of the program's process. |
| `is_running(id: Int): Bool` | Whether a process with the ID is running, including one that the program may not signal. An ID of 0 or below, or beyond those the system gives, is not. |

### env

- `env` is read as the program starts, from the variables that it was given. A part of a name or a value that is not valid UTF-8 is read as U+FFFD (see [conversions](types.md#conversions)).
- A program changes it as any map, which changes what std reads, as `run`, and not the system's variables, which the runtime and the system's libraries go on reading, as for `TZ` or the resolving of host names. Why: they cannot be changed safely while threads of the runtime may read them.
- On Windows, which takes a name in any case, its names are upper-cased, by the simple case mappings, as `PATH` for `Path`, so that one spelling finds each; a name set in another case is given to a program once, with the value of the one added last.

### at_exit

- The functions that `at_exit` adds run as the program ends: once its top-level code has ended, or as `exit` is called.
- The last one added runs first, as each undoes what was set up before it, and each after the one before has ended. One added as they run runs too; one added after they have all run, as by work left going on, does not.
- One that calls `exit` ends there; the others still run, and the program then ends with the code that it gave.
- A program that an uncaught error or a signal ends runs none. An error that one of them throws ends the program as an uncaught error does.
- A signal, as Ctrl-C, cancels the one that runs, as it does the top-level code (see [signals](functions.md#signals)), whether the end of that code or `exit` runs them.
- Meanwhile the work that the program left going on, as that of `spawn`, goes on too. Such work that calls `exit` as they run as the top-level code ends runs the rest at once, while the one under way still runs; and one that calls `exit` while the top-level code still waits ends the program by it, though that code throws meanwhile.

```lerta
import at_exit from 'std:process'

at_exit -> print 'cleaned up'
print 'working'
```

### run

- **Finding the program.** It is found on `PATH` on every platform, unless the command holds a directory.
  - On Windows, `<command>.exe` is tried before `<command>` on `PATH`; with a directory, the name as it is, after it with `.com` and then `.exe` added.
  - On POSIX systems, the `PATH` is the one that the program is given, as `env` and its `env` option may change it; on Windows, the one that this program was given, which neither changes.
- It runs in the [event loop](functions.md#functions-that-await): programs run at the same time.
- The options are named arguments (see [functions](functions.md)).
- `stdout` is flushed first, so that output keeps its order.
- On Windows, the arguments reach the program as they were given, and so do the variables, even those that are not valid UTF-16.
- The `Promise` is resolved with how the program ended, an `Exit`, once it ends.
- **A cancel** stops the program: on POSIX systems, it is sent SIGTERM, then SIGKILL if it has not ended after `kill_after` seconds; on Windows, it is terminated at once.
  - The `Promise` is then rejected with the `CancelledError` once the program has ended, after what its pipes held then has reached the `Writer`s. What a program that it started writes after that is dropped, but for what a read takes along with the last of it.
  - A program that it started goes on.
- **Failures.** The `Promise` is rejected with:
  - `cannot run: <command>` if the program cannot start, including when the command, an argument, the directory or a variable's value holds a NUL byte, and on Windows when the file is a `.bat` or `.cmd` batch file, whose arguments `cmd.exe` would parse again;
  - `cannot read the output of: <command>` if its output or errors cannot be read;
  - the error of a `Reader` or a `Writer` (see stream errors below), as of a [Buffer](#buffer) past its limit.
  - Of several such failures, the first rejects it.
- It throws a `ValueError` for options that are not valid (below).

### The options of run

They are named parameters, and each may be left out.

| Option | |
|---|---|
| `stdin: Binary \| Reader \| Pipe?` | What the program reads as its standard input, through a pipe that is closed after it: the bytes, or what a `Reader` of [std:io](#stdio) gives until its end, or a `Pipe` of std:io. Else this program's standard input, which the two share. |
| `stdout: Output \| Writer \| Pipe?`, `stderr: Output \| Writer \| Pipe?` | Where the program's standard output or error goes: `DISCARD`, dropped; for `stderr` alone, `STDOUT`, where the output goes; a `Writer` that it is written to as it comes, such as a [Buffer](#buffer) that keeps it; or a `Pipe` of std:io. Else it is shared with this program. |
| `cwd: String?` | The directory the program runs in; else this program's. |
| `env: Map<String, String> = env` | The program's environment variables, all of them; else those of `env`. To change a few, write `{ env..., 'NAME': 'value' }`, or copy `env` and remove names from the copy. |
| `kill_after = 5.0` | The seconds that a cancel waits for the program to end before it kills it. |
| `share: Listener \| Socket \| SharedMemory?` | What the program shares with this one, which keeps it too: a TCP socket of [std:net](std-net.md#stdnet), as `inherit_socket` of std:net takes it, through a pipe of its own, not one of TLS, whose session it cannot be given; or memory of [std:shared](#stdshared), as `inherit_memory` takes it. |

- **A shared stdin.** While a read of `stdin` of std:io waits for input, as one that was cancelled still does until input comes, the read and the program each take a part of what comes.
- **Input.** A program that ends without reading all of its input is no failure, and a write to it that fails ends the input so, whatever the failure.
  - Once the program has started, `run` closes a `Reader` when it reads it no more, so that a `Pipe`'s writer fails then.
  - A program that cannot start leaves the `Reader` as it was, as it does a `Writer`.
- **Output.** `run` ends a `Writer` after the program, however the run ends once the program has started, and returns once the end has finished, so that a file's `writer` holds all of the output then; an end that is rejected fails the run with its error. A cancelled run waits for the ends too. So a run given `stdout` waits for its flush. A `Pipe`'s reader reads its end so too.
  - What reads the output reads its end alike whether the program ended well, failed, was killed or was cancelled; only the `Promise` of `run` tells which.
  - A program that cannot start leaves the `Writer` as it was.
- **Stream errors.** The error of the `Reader` or of a `Writer`, as a read of the program's output that fails, stops the program, and rejects the `Promise` once the program has ended.
  - Why: the program would otherwise go on with an input cut short, or wait for an output read no more.
- **Errors as output.** `stderr: STDOUT` gives the program's errors the very file of its output, as `2>&1` does, so the two are in the order the program writes them: with a `Buffer` as `stdout`, both are in it, and count together toward its `limit`.
- **Both outputs.** One `Writer` may take both outputs, as `2>&1` does. `run` ends the `Writer`s once both outputs have ended, so such a `Writer` is ended twice.
- **A waiting Writer.** A `run` given a `Writer` that waits for its reader, as a socket's does, must not be awaited before that reader reads, or a program that writes more than its pipe holds waits for ever.
- **A socket shared.** The two programs then share it: a `Listener` gives each connection to one of the programs that accept with it, which spread the connections across processors, as a server's processes do. Which of them takes a connection is the system's choice: on Windows, one that accepts again at once, as one with nothing else to do, may take them all while another waits. A program that has never accepted with it takes none, so this one may keep it to give to the next program, as a program that runs the others and runs again one that ends does.
  - A program that `run` runs given no socket takes none, even when this one was given one.
  - The socket comes through the program's fourth stream, which a program that does not take it holds open until it ends, as do the programs that it runs. A variable of the environment tells a program that it is given one, so a program given none takes none, but one given that variable by other means may read its fourth stream.
- On Windows, the names of variables are compared without case: of two names in `env` that differ in case alone, the program is given the one added last. As `env` holds the names that it reads upper-cased, a copy of it loses one by its upper-case name.
- `LERTA_INHERITED`, the variable that tells a program what it is given, `socket` for a socket and, for memory, `memory:` and what it opens it by, is given with `share` alone, whatever `env` holds.
- **Invalid options** throw a `ValueError`: `stdout: STDOUT` (`stdout cannot be Output.STDOUT`), a name in `env` that is empty or holds `=` other than first (as Windows's own `=C:` does) or a NUL byte, a negative `kill_after`, and a `share` of a TLS socket (`a TLS socket cannot be given to a program`). A closed socket in `share` rejects the `Promise` with an `IOError`, `cannot give a closed socket to <command>`.

### Exit

- `code: Int`: the exit code, which a signal makes 128 plus its number, as shells do.
- `signal: Int?`: that signal, on POSIX systems.
- On Windows, the code of a program that an exception or `TerminateProcess` ended is a non-negative 32-bit value, such as 3221225477 (0xC0000005) for an access violation.

## std:shared

```lerta
import SharedLayout, SharedMemory from 'std:shared'
import run from 'std:process'

# The worker describes the same layout, and takes the memory with inherit_memory().
layout := SharedLayout()
done := layout.atomics<UInt64>(1)
weights := layout.floats(1000)
memory := SharedMemory(layout.size())
memory.floats(weights).write Array(1000, 0.5)
await run('worker', share: memory)
print memory.atomics(done).load(0)
```

| Name | Description |
|---|---|
| `SharedMemory` | A class of `size: Int`: memory of `size` bytes, zeroed, which this program shares with the programs it gives it to, as `share` of [run](#the-options-of-run). `SharedMemory(size)` throws a `ValueError`, `shared memory of a negative size: <size>`, and an `IOError`, `cannot make shared memory of <size> bytes`, if the system cannot make it. The memory is unmapped once nothing holds it, in each program; it is gone once no program holds it. |
| `SharedLayout` | A class of no arguments: the regions of memory that programs share, one after another, which each program describes alike. Each region comes after those before it, at a multiple of its items' size. |
| `layout.atomics<T: Atomic>(length: Int): AtomicRegion<T>`, `layout.floats(length: Int): FloatRegion` | A region of `length` items, of the integer type T or of Floats. A negative length throws a `ValueError`, `a region of <length> items`. |
| `layout.barrier(): BarrierRegion` | A region of a barrier, of two UInt64 items, which `memory.barrier` waits at. |
| `BarrierRegion` | A class of one argument, an `AtomicRegion<UInt64>` of two items, which a layout gives; one made directly may lay the barrier over a region of the layout. |
| `layout.size(): Int` | The bytes that the regions take, of which memory of the layout is made: `SharedMemory(layout.size())`. |
| `AtomicRegion<T: Atomic>`, `FloatRegion` | Classes of `offset: Int` and `length: Int`, the region's first byte and its items, which a layout gives; one made directly may lay another type's items over a region of the layout. |
| `memory.atomics(region: AtomicRegion<T>): SharedAtomics<T>`, `memory.floats(region: FloatRegion): SharedFloats` | The items of the region. A region that the memory does not hold, as memory that a program inherits may be smaller than its layout, throws a `ValueError`, `a region of <length> items of <item size> bytes at <offset>, of <size> bytes`. |
| `SharedAtomics<T: Atomic>` | A class of `length: Int` and the methods below, which hold the memory while they are held. Each is atomic, and all of them, of all the programs that share the memory, happen in one order (sequentially consistent). An index out of the items throws an `IndexError`, `index <index>, of <length> items`. |
| `atomics.load(index: Int): T`, `atomics.store(index: Int, value: T)` | Reads and writes the item. |
| `atomics.add(index: Int, delta: T): T` | Adds to the item, wrapping as `wrapping_add` does, and gives the item before. |
| `atomics.compare_exchange(index: Int, expected: T, desired: T): Bool` | Stores `desired` if the item is `expected`, and tells whether it did. |
| `SharedFloats` | A class of `length: Int` and the methods below, which hold the memory while it is held. They copy, not atomically: a program sees the Floats that another wrote once it has seen, through a SharedAtomics, an item that the other stored after writing them. Items out of the region throw an `IndexError`, `items <first>..<end>, of <length> items`. |
| `floats.read(into: Float[], at = 0)`, `floats.write(items: Float[], at = 0)` | Copies the items from item `at` into `into`, as many as it holds, or copies `items` to them. |
| `memory.barrier(region: BarrierRegion, parties: Int): SharedBarrier` | The barrier of the region, at which `parties` programs wait for each other, one party each; each gives the same count, which nothing checks. Fewer than one party throws a `ValueError`, `a barrier of <parties> parties`, and a region of other than two items one, `a barrier of <length> items, not 2`. |
| `SharedBarrier` | A class of `parties: Int` and `wait()`, which holds the memory while it is held. |
| `barrier.wait()` | Waits until all the parties have come, again at each call: what a party wrote before it came, Floats among them, the others see once they leave. It holds the thread, spinning and then giving its time to others, as waking by the event loop would take far longer than parties at work together take to come: a party waits only for others that come soon. A party that never comes, as one that ended, holds the others for good, and the count of those that came stays wrong after one ends between coming and leaving. |
| `Atomic` | The interface of the integer types, which bounds T, as `Enum` bounds enums: another type is an error, `<type> does not satisfy Atomic: it is not an integer type`. It bounds type parameters alone: `'Atomic' can only bound a type parameter`. |
| `inherit_memory(): SharedMemory?` | Takes the memory that the program that ran this one gave it, at its size. Nil if it gave none, as `LERTA_INHERITED` does not start with `memory:` then, if it cannot be mapped, and for each call after the first. |

- On POSIX it has no name: a program reaches it only through its fourth stream, which `share` gives it. A program given it that does not take it holds it until it ends, as do the programs that it runs, as with a socket shared; one that takes it keeps it from the programs that it runs, unless it shares it with them.
- On Windows, where a program run inherits no file but its streams, it has a random name, which `share` tells the program. A program takes it only while another holds it, so a program that gives it holds it until the other has taken it.

## std:path

```lerta
import base_name, extension, join, relative from 'std:path'

source := join(dir, 'lib', 'util.lerta')
print "#{base_name(source)} #{extension(source)!}"
print relative(dir, source)
```

- Functions of file paths, which are `String`s, worked out as text, as those of Node's `path` module are: they read no file system, but `absolute` and `relative` take the current directory.
- They write `/` between names. On Windows, `\` separates names too, and an absolute path starts at a drive, `C:\`, or a network share, `\\server\share\`. A path relative to the current directory of a drive, as `C:a`, is not supported.
- Names compare as written, case and all, also on Windows, where the system takes them without case: `relative('C:/Foo', 'C:/foo/x')` is `../foo/x`. Real paths, as `real_path` gives them, write each name alike.

| Name | |
|---|---|
| `dir_name(path: String): String` | The path without its last name: `a/b` for `a/b/c`, `.` for a name alone, and the root for the root. |
| `base_name(path: String): String` | The last name: `c` for `a/b/c`, and `` for a root. |
| `extension(path: String): String?` | The last name's part after its last `.`, or nil if it has none: `gz` for `a.tar.gz`; nil for `.profile` or `..`, as the `.`s that start a name start none. |
| `stem(path: String): String` | The last name without its extension and that `.`: `a.tar` for `a.tar.gz`. |
| `join(first: String, rest: String...): String` | The paths one after another, normalized: `join('a', '../b', 'c')` is `b/c`. An empty one adds nothing, and a later absolute path does not start again, as in Node's `join`; a network share starts only where the first path that is not empty starts one, so `join('/', 'a', 'b')` is `/a/b`, also on Windows. |
| `normalize(path: String): String` | The path without `.` and empty names, and with each `..` removing the name before it, as text: a `..` after a symbolic link may name another directory than the system resolves it to, as `real_path` of [std:io](#stdio) does. `.` for nothing left. On Windows a relative path whose first name starts with a drive, as `C:`, is given `./` before it, without which it would start at that drive or its current directory: `normalize('./C:/x')` is `./C:/x`, and `normalize('C:a')`, of the current directory of a drive, which is not supported, `./C:a`. |
| `is_absolute(path: String): Bool` | Whether the path starts at a root. On Windows, one that starts at `\` alone names a file on the current drive, and is absolute too. |
| `absolute(path: String, base: String = cwd()): String` | The path as it is if absolute, else from `base`, normalized. |
| `relative(from: String, to: String, base: String = cwd()): String` | The path from the directory `from` to `to`, each from `base` unless absolute: `.` for the same one, and `to`, absolute, where they start at different roots. |
