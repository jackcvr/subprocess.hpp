#include <iostream>
#include <string>
#include <subprocess/subprocess.hpp>

int main() {
  std::string out;
  auto cmd = subprocess::command{"echo Hello, subprocess!"} > out;
  cmd.run();
  std::cout << out;
  return 0;
}
