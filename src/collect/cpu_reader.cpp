#include "collect/cpu_reader.h"
#include <fstream>
#include <sstream>

bool CpuReader::read(Snapshot& s) const {
  std::ifstream f(root_ + "/stat");
  if (!f) return false;
  std::string line;
  bool got = false;
  int n = 0;
  while (std::getline(f, line)) {
    if (line.compare(0, 3, "cpu") != 0) continue;
    std::istringstream is(line);
    std::string tag;
    is >> tag;
    if (tag == "cpu") {  // aggregate line; older kernels may lack trailing fields
      CpuTimes c;
      is >> c.user >> c.nice >> c.system >> c.idle >> c.iowait >> c.irq >> c.softirq >> c.steal;
      s.cpu = c;
      got = true;
    } else {
      ++n;  // cpu0, cpu1, ...
    }
  }
  s.ncpu = n > 0 ? n : 1;
  return got;
}
