#define _GNU_SOURCE

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <subprocess.h>

int main(void) {
  const char* const cmd[] = {"echo", "Hello, subprocess!", NULL};
  struct subprocess_s proc = {0};
  if (subprocess_create(cmd, subprocess_option_search_user_path, &proc) != 0) {
    return 1;
  }
  int code = 0;
  if (subprocess_join(&proc, &code) != 0) {
    subprocess_destroy(&proc);
    return 1;
  }
  FILE* const out = subprocess_stdout(&proc);
  char* buf = NULL;
  size_t len = 0;
  size_t cap = 0;
  char chunk[4096];
  size_t n = 0;
  while ((n = fread(chunk, 1, sizeof(chunk), out)) > 0) {
    if (len + n > cap) {
      size_t new_cap = cap ? cap * 2 : 4096;
      while (new_cap < len + n) {
        new_cap *= 2;
      }
      char* const tmp = realloc(buf, new_cap);
      if (tmp == NULL) {
        free(buf);
        subprocess_destroy(&proc);
        return 1;
      }
      buf = tmp;
      cap = new_cap;
    }
    memcpy(buf + len, chunk, n);
    len += n;
  }
  subprocess_destroy(&proc);
  if (len > 0) {
    fwrite(buf, 1, len, stdout);
  }
  free(buf);
  return code;
}
