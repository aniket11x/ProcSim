#include <cstdio>
#include "app.h"

int main(int argc, char** argv) {
  Options o;
  std::string err;
  if (!parse_args(argc, argv, o, err)) {
    std::fprintf(stderr, "procsim: %s\n\n", err.c_str());
    print_usage(stderr);
    return 2;
  }
  if (o.help) {
    print_usage(stdout);
    return 0;
  }
  return run(o);
}
