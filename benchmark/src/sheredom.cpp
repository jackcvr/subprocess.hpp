#include <subprocess.h>

#include <cstddef>
#include <cstdio>
#include <iostream>
#include <string>

int main() {
  const char* const cmd[] = {"echo", "Hello, subprocess!", nullptr};
  struct subprocess_s proc{};
  if (subprocess_create(cmd, subprocess_option_search_user_path, &proc) != 0) {
    return 1;
  }
  int code = 0;
  if (subprocess_join(&proc, &code) != 0) {
    subprocess_destroy(&proc);
    return 1;
  }
  FILE* const out = subprocess_stdout(&proc);
  std::string buf;
  char chunk[4096];
  std::size_t n = 0;
  while ((n = std::fread(chunk, 1, sizeof(chunk), out)) > 0) {
    buf.append(chunk, n);
  }
  subprocess_destroy(&proc);
  std::cout << buf;
  return code;
}
