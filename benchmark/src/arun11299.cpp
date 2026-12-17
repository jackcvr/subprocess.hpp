#include <iostream>

#include "cpp-subprocess/subprocess.hpp"

int main() {
  namespace sp = subprocess;
  auto proc = sp::Popen({"echo", "Hello, subprocess!"}, sp::output{sp::PIPE});
  const auto obuf = proc.communicate().first;
  std::cout.write(obuf.buf.data(), static_cast<std::streamsize>(obuf.length));
  return proc.retcode();
}
