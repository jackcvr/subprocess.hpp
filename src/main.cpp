#include <iostream>
#include <string>
#include <vector>

#include "subprocess/subprocess.hpp"

int main() {
  namespace sp = subprocess;

  // 1. Run a command via PATH and capture stdout.
  {
    sp::Process p({"echo", "Hello, subprocess!"},
                  {.flags = sp::Option::kSearchUserPath});
    const int code = p.Join();
    std::cout << "[1] echo (exit " << code << "): " << p.ReadAllStdout();
  }

  // 2. Write to stdin, close it for EOF, and read transformed stdout.
  {
    sp::Process p({"tr", "a-z", "A-Z"}, {.flags = sp::Option::kSearchUserPath |
                                                  sp::Option::kEnableAsync});
    p.WriteStdin("piped input\n");
    p.CloseStdin();
    const std::string output = p.ReadAllStdout();
    const int code = p.Join();
    std::cout << "[2] tr   (exit " << code << "): " << output;
  }

  // 3. Custom environment, working directory, and combined stdout/stderr.
  {
    sp::Process p({"/bin/sh", "-c",
                   "printf 'cwd=%s greeting=%s\n' \"$(pwd)\" \"$GREET\""},
                  {.flags = sp::Option::kCombinedStdoutStderr,
                   .environment = std::vector<std::string>{"GREET=hi"},
                   .working_directory = "/"});
    const int code = p.Join();
    std::cout << "[3] env  (exit " << code << "): " << p.ReadAllStdout();
  }

  // 4. Catch spawn errors cleanly.
  try {
    sp::Process p({"/nonexistent_command"});
  } catch (const sp::Error& err) {
    std::cout << "[4] caught error (code " << err.code() << "): " << err.what()
              << '\n';
  }

  return 0;
}
