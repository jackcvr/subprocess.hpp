# subprocess.hpp

A thin, safe, header-only C++20 RAII wrapper around
[sheredom/subprocess.h](https://github.com/sheredom/subprocess.h) for POSIX
platforms.

## Features

- **Zero object size overhead:** `sizeof(subprocess::Process) == sizeof(struct subprocess_s)` (enforced by `static_assert`).
- **Move-only RAII lifecycle:** Non-copyable; on destruction, any unjoined and non-detached child is terminated if alive, reaped via `subprocess_join`, and all pipes are closed via `subprocess_destroy`.
- **Safe by default:**
  - Prevents calling `subprocess_terminate` after reaping/joining (avoiding POSIX `kill(0, SIGKILL)` targeting the parent's process group).
  - Retries `EINTR` transparently on `Join()` and reads.
  - Validates command, environment (`KEY=VALUE`), and working directory inputs (rejecting empty executables, malformed environment entries, and embedded NUL bytes).
  - Guards against operations on empty, moved-from, or detached handles, closed `stdin`, separate `stderr` reads when combined, and `ReadAll*` with `Option::kEnableAsyncNoWait`.
- **Typed errors:** Throws `subprocess::Error` (carrying the `subprocess_error_e` code and `std::error_code` from `errno`), `std::invalid_argument`, or `std::logic_error`.
- **POSIX-only:** Fails at compile time on Windows (`#error`).

## Installation

Requires a C++20 compiler, CMake 3.25+, and a POSIX platform.

### Option 1: CMake `FetchContent`

```cmake
include(FetchContent)
FetchContent_Declare(
  subprocess
  GIT_REPOSITORY <repo-url>
  GIT_TAG main
  GIT_SUBMODULES_RECURSE TRUE
)
FetchContent_MakeAvailable(subprocess)

target_link_libraries(your_target PRIVATE subprocess::subprocess)
```

If you fetch a release tarball (or already manage `subprocess.h` yourself), pass `-DSUBPROCESS_H_INCLUDE_DIR=/path/to/dir` or ensure `subprocess.h` is on a standard include path.

### Option 2: System / Prefix Install (`find_package`)

```bash
git clone --recursive <repo-url> subprocess
cmake -S subprocess -B subprocess/build -DSUBPROCESS_BUILD_TESTS=OFF -DSUBPROCESS_BUILD_EXAMPLES=OFF
cmake --install subprocess/build --prefix /usr/local
```

Then in your `CMakeLists.txt`:

```cmake
find_package(subprocess CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE subprocess::subprocess)
```

### Option 3: Git Submodule (`add_subdirectory`)

```bash
git submodule add <repo-url> external/subprocess
git submodule update --init --recursive
```

```cmake
add_subdirectory(external/subprocess)
target_link_libraries(your_target PRIVATE subprocess::subprocess)
```

### Option 4: Single-Header Drop-In

Copy [include/subprocess/subprocess.hpp](include/subprocess/subprocess.hpp) into your include path alongside [subprocess.h](https://github.com/sheredom/subprocess.h/blob/main/subprocess.h) and compile with `-std=c++20`.

## Usage

Include `"subprocess/subprocess.hpp"` and link against the `subprocess::subprocess` CMake interface target.

### Run a command and capture output

```cpp
#include <iostream>
#include "subprocess/subprocess.hpp"

namespace sp = subprocess;

sp::Process proc({"echo", "Hello, subprocess!"},
                 {.flags = sp::Option::kSearchUserPath});
const int exit_code = proc.Join();
std::cout << proc.ReadAllStdout();
```

### Pipe to `stdin` and read `stdout`

```cpp
namespace sp = subprocess;

sp::Process proc(
    {"tr", "a-z", "A-Z"},
    {.flags = sp::Option::kSearchUserPath | sp::Option::kEnableAsync});
proc.WriteStdin("piped input\n");
proc.CloseStdin();
const std::string output = proc.ReadAllStdout();
const int exit_code = proc.Join();
```

### Custom environment, working directory, and combined streams

```cpp
namespace sp = subprocess;

sp::Process proc({"/bin/sh", "-c",
                  "printf 'cwd=%s greeting=%s\n' \"$(pwd)\" \"$GREET\""},
                 {.flags = sp::Option::kCombinedStdoutStderr,
                  .environment = std::vector<std::string>{"GREET=hi"},
                  .working_directory = "/"});
const int exit_code = proc.Join();
const std::string output = proc.ReadAllStdout();
```

> **Note:** Matching `subprocess.h`, child processes start with an **empty** environment unless `Option::kInheritEnvironment` is set or a custom `environment` is provided. Those two options are mutually exclusive.

### Error handling

```cpp
namespace sp = subprocess;

try {
  sp::Process proc({"/nonexistent_command"});
} catch (const sp::Error& err) {
  std::cerr << "code=" << err.code() << " os=" << err.os_error().message()
            << " what=" << err.what() << '\n';
}
```

See [src/main.cpp](src/main.cpp) and [tests/subprocess_test.cpp](tests/subprocess_test.cpp) for more examples (including `Option::kEnableAsyncNoWait`, `Terminate()`, and `Detach()`).

## API Overview

| Symbol | Description |
| --- | --- |
| `Option` | Bitmask enum: `kNone`, `kCombinedStdoutStderr`, `kInheritEnvironment`, `kEnableAsync`, `kSearchUserPath`, `kEnableAsyncNoWait` (`\|`, `&`, `\|=`). |
| `Options` | `{ flags, environment, working_directory }` spawn configuration. |
| `Error` | `std::runtime_error` subclass exposing `code()` (`subprocess_error_e` or `-1`) and `os_error()` (`std::error_code`). |
| `Process(command, options = {})` | Spawns the child process (throws on invalid input or spawn failure). |
| `operator bool()` / `native_handle()` | Checks whether the handle owns a process and exposes `const struct subprocess_s*`. |
| `IsAlive()` | Non-blocking liveness query (`subprocess_alive`). |
| `Join()` | Closes `stdin`, waits for exit (retrying `EINTR`), returns exit code (idempotent). |
| `Terminate()` | Forcefully terminates (`SIGKILL`) if alive; safe no-op if already exited/joined. |
| `Detach()` | Closes pipes without terminating or waiting so the child may outlive the object. |
| `WriteStdin(data)` / `CloseStdin()` | Writes and flushes `stdin`, or closes `stdin` to signal EOF (idempotent). |
| `ReadStdout(buf)` / `ReadStderr(buf)` | Reads up to `buf.size()` bytes into a `std::span<char>`. |
| `ReadAllStdout()` / `ReadAllStderr()` | Drains the stream until EOF into a `std::string` (disallowed with `kEnableAsyncNoWait`). |

## License

Released under the [MIT License](LICENSE). The underlying
[sheredom/subprocess.h](https://github.com/sheredom/subprocess.h) library is
released into the public domain (Unlicense).
