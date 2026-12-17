#include <iostream>
#include <subprocess.hpp>

int main() {
  namespace sp = subprocess;
  const sp::CompletedProcess proc =
      sp::run({"echo", "Hello, subprocess!"},
              sp::RunBuilder().cout(sp::PipeOption::pipe));
  std::cout << proc.cout;
  return proc.returncode;
}
