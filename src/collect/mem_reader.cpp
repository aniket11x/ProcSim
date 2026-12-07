#include "collect/mem_reader.h"
#include <fstream>

bool MemReader::read(Snapshot& s) const {
  std::ifstream f(root_ + "/meminfo");
  if (!f) return false;
  MemInfo m;
  std::string key, rest;
  uint64_t v;
  while (f >> key >> v) {
    std::getline(f, rest);  // unit + newline
    if (key == "MemTotal:") m.total_kb = v;
    else if (key == "MemFree:") m.free_kb = v;
    else if (key == "MemAvailable:") m.available_kb = v;
    else if (key == "Buffers:") m.buffers_kb = v;
    else if (key == "Cached:") m.cached_kb = v;
    else if (key == "SwapTotal:") m.swap_total_kb = v;
    else if (key == "SwapFree:") m.swap_free_kb = v;
  }
  if (m.total_kb == 0) return false;
  s.mem = m;
  return true;
}
