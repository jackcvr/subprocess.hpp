#include <iostream>

#include "subprocess/subprocess.hpp"

int main() {
  namespace sp = subprocess;
  sp::Process proc({"echo", "Hello, subprocess!"},
                   {.flags = sp::Option::kSearchUserPath});
  const int code = proc.Join();
  std::cout << proc.ReadAllStdout();
  return code;
}
