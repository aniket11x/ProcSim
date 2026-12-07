#include "collect/sys_reader.h"
#include <fstream>

bool SysReader::read(Snapshot& s) const {
  std::ifstream up(root_ + "/uptime"), la(root_ + "/loadavg");
  SysInfo i;
  if (!(up >> i.uptime_s)) return false;
  if (!(la >> i.load1 >> i.load5 >> i.load15)) return false;
  s.sys = i;
  return true;
}
