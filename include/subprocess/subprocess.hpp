#pragma once

#if defined(_WIN32)
#error "Windows is not supported."
#endif

#include <subprocess.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace subprocess {

enum class Option : int {
  kNone = 0,
  kCombinedStdoutStderr = subprocess_option_combined_stdout_stderr,
  kInheritEnvironment = subprocess_option_inherit_environment,
  kEnableAsync = subprocess_option_enable_async,
  kSearchUserPath = subprocess_option_search_user_path,
  kEnableAsyncNoWait = subprocess_option_enable_async_no_wait,
};

[[nodiscard]] constexpr Option operator|(Option a, Option b) noexcept {
  return static_cast<Option>(static_cast<int>(a) | static_cast<int>(b));
}

[[nodiscard]] constexpr Option operator&(Option a, Option b) noexcept {
  return static_cast<Option>(static_cast<int>(a) & static_cast<int>(b));
}

constexpr Option& operator|=(Option& a, Option b) noexcept { return a = a | b; }

class Error : public std::runtime_error {
 public:
  Error(std::string_view context, int code, int os_err = 0)
      : std::runtime_error(os_err != 0
                               ? std::string(context) + ": " +
                                     std::system_category().message(os_err)
                               : std::string(context)),
        code_(code),
        os_error_(os_err, std::system_category()) {}

  [[nodiscard]] int code() const noexcept { return code_; }
  [[nodiscard]] std::error_code os_error() const noexcept { return os_error_; }

 private:
  int code_;
  std::error_code os_error_;
};

struct Options {
  Option flags = Option::kNone;
  std::optional<std::vector<std::string>> environment = std::nullopt;
  std::optional<std::string> working_directory = std::nullopt;
};

class Process {
 public:
  Process() noexcept = default;
  Process(const Process&) = delete;
  Process& operator=(const Process&) = delete;

  Process(Process&& other) noexcept : process_(other.process_) {
    other.process_ = {};
  }

  Process& operator=(Process&& other) noexcept {
    if (this != &other) {
      CleanupNoThrow();
      process_ = other.process_;
      other.process_ = {};
    }
    return *this;
  }

  ~Process() noexcept { CleanupNoThrow(); }

  explicit Process(const std::vector<std::string>& command,
                   const Options& options = {}) {
    if (command.empty() || command.front().empty()) {
      throw std::invalid_argument("Command and executable must not be empty.");
    }
    std::vector<const char*> argv;
    argv.reserve(command.size() + 1);
    for (const std::string& arg : command) {
      if (arg.find('\0') != std::string::npos) {
        throw std::invalid_argument("Arguments must not contain NUL bytes.");
      }
      argv.push_back(arg.c_str());
    }
    argv.push_back(nullptr);

    std::vector<const char*> envp;
    const char* const* env_ptr = nullptr;
    if (options.environment.has_value()) {
      envp.reserve(options.environment->size() + 1);
      for (const std::string& entry : *options.environment) {
        const std::size_t eq = entry.find('=');
        if (entry.find('\0') != std::string::npos || eq == std::string::npos ||
            eq == 0) {
          throw std::invalid_argument("Invalid environment entry.");
        }
        envp.push_back(entry.c_str());
      }
      envp.push_back(nullptr);
      env_ptr = envp.data();
    }

    const char* cwd_ptr = nullptr;
    if (options.working_directory.has_value()) {
      const std::string& cwd = *options.working_directory;
      if (cwd.empty() || cwd.find('\0') != std::string::npos) {
        throw std::invalid_argument("Invalid working directory.");
      }
      cwd_ptr = cwd.c_str();
    }

    errno = 0;
    const int rc =
        ::subprocess_create_ex(argv.data(), static_cast<int>(options.flags),
                               env_ptr, cwd_ptr, &process_);
    if (rc != subprocess_error_success) {
      process_ = {};
      throw Error("Failed to spawn subprocess", rc, errno);
    }
  }

  [[nodiscard]] explicit operator bool() const noexcept {
    return process_.stdout_file != nullptr;
  }

  [[nodiscard]] const struct subprocess_s* native_handle() const noexcept {
    return *this ? &process_ : nullptr;
  }

  [[nodiscard]] bool IsAlive() {
    EnsureValid();
    errno = 0;
    const int alive = ::subprocess_alive(&process_);
    if (alive < 0) {
      throw Error("Failed to query subprocess state", alive, errno);
    }
    return alive != 0;
  }

  int Join() {
    EnsureValid();
    int exit_code = 0;
    while (true) {
      errno = 0;
      const int rc = ::subprocess_join(&process_, &exit_code);
      if (rc == 0) {
        return exit_code;
      }
      if (errno == EINTR) {
        continue;
      }
      throw Error("Failed to join subprocess", rc, errno);
    }
  }

  void Terminate() {
    EnsureValid();
    if (!CanTerminate()) {
      return;
    }
    errno = 0;
    const int rc = ::subprocess_terminate(&process_);
    if (rc != 0 && errno != ESRCH) {
      throw Error("Failed to terminate subprocess", rc, errno);
    }
  }

  void Detach() {
    EnsureValid();
    errno = 0;
    const int rc = ::subprocess_destroy(&process_);
    process_ = {};
    if (rc != 0) {
      throw Error("Failed to detach subprocess", rc, errno);
    }
  }

  void WriteStdin(std::string_view data) {
    EnsureValid();
    FILE* const file = ::subprocess_stdin(&process_);
    if (file == nullptr) {
      throw std::logic_error("Subprocess stdin is closed.");
    }
    if (data.empty()) {
      return;
    }
    errno = 0;
    if (std::fwrite(data.data(), 1, data.size(), file) != data.size() ||
        std::fflush(file) != 0) {
      throw Error("Failed to write subprocess stdin", -1, errno);
    }
  }

  void CloseStdin() {
    EnsureValid();
    if (process_.stdin_file == nullptr) {
      return;
    }
    FILE* const file = process_.stdin_file;
    process_.stdin_file = nullptr;
    errno = 0;
    if (std::fclose(file) != 0) {
      throw Error("Failed to close subprocess stdin", -1, errno);
    }
  }

  [[nodiscard]] std::size_t ReadStdout(std::span<char> buffer) {
    EnsureValid();
    return ReadStream(buffer, /*is_stderr=*/false);
  }

  [[nodiscard]] std::size_t ReadStderr(std::span<char> buffer) {
    EnsureValid();
    return ReadStream(buffer, /*is_stderr=*/true);
  }

  [[nodiscard]] std::string ReadAllStdout() {
    return ReadAllStream(/*is_stderr=*/false);
  }

  [[nodiscard]] std::string ReadAllStderr() {
    return ReadAllStream(/*is_stderr=*/true);
  }

 private:
  void EnsureValid() const {
    if (!*this) {
      throw std::logic_error("Operation on empty or detached Process.");
    }
  }

  [[nodiscard]] bool CanTerminate() const noexcept {
    return *this && process_.alive != 0 && process_.child > 0;
  }

  void CleanupNoThrow() noexcept {
    if (!*this) {
      return;
    }
    if (CanTerminate()) {
      static_cast<void>(::subprocess_terminate(&process_));
    }
    if (process_.alive != 0) {
      while (true) {
        errno = 0;
        if (::subprocess_join(&process_, nullptr) == 0 || errno != EINTR) {
          break;
        }
      }
    }
    static_cast<void>(::subprocess_destroy(&process_));
    process_ = {};
  }

  [[nodiscard]] std::size_t ReadStream(std::span<char> buffer, bool is_stderr) {
    FILE* const file = is_stderr ? ::subprocess_stderr(&process_)
                                 : ::subprocess_stdout(&process_);
    if (file == nullptr) {
      throw std::logic_error("Requested subprocess stream is unavailable.");
    }
    if (buffer.empty()) {
      return 0;
    }
    const unsigned chunk = static_cast<unsigned>(std::min<std::size_t>(
        buffer.size(), std::numeric_limits<unsigned>::max()));
    while (true) {
      errno = 0;
      const unsigned n =
          is_stderr ? ::subprocess_read_stderr(&process_, buffer.data(), chunk)
                    : ::subprocess_read_stdout(&process_, buffer.data(), chunk);
      if (n == 0 && errno == EINTR) {
        continue;
      }
      if (n == 0 && errno != 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
        throw Error("Failed to read subprocess stream", -1, errno);
      }
      return n;
    }
  }

  [[nodiscard]] std::string ReadAllStream(bool is_stderr) {
    EnsureValid();
    if (process_.no_wait != 0) {
      throw std::logic_error(
          "ReadAll is unsupported with Option::kEnableAsyncNoWait.");
    }
    std::array<char, 4096> buf{};
    std::string out;
    while (const std::size_t n = ReadStream(buf, is_stderr)) {
      out.append(buf.data(), n);
    }
    return out;
  }

  struct subprocess_s process_{};
};

static_assert(sizeof(Process) == sizeof(struct subprocess_s));

}  // namespace subprocess
