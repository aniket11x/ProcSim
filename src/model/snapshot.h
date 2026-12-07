#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct CpuTimes {  // jiffies, from /proc/stat "cpu" line
  uint64_t user = 0, nice = 0, system = 0, idle = 0, iowait = 0, irq = 0, softirq = 0, steal = 0;
  uint64_t total() const { return user + nice + system + idle + iowait + irq + softirq + steal; }
  uint64_t idle_all() const { return idle + iowait; }
};

struct MemInfo {  // kB, from /proc/meminfo
  uint64_t total_kb = 0, free_kb = 0, available_kb = 0, buffers_kb = 0, cached_kb = 0,
           swap_total_kb = 0, swap_free_kb = 0;
};

struct SysInfo {
  double uptime_s = 0, load1 = 0, load5 = 0, load15 = 0;
};

struct ProcInfo {
  int pid = 0, ppid = 0, threads = 0;
  char state = '?';                  // stat
  std::string name;                  // status "Name:" (fallback: stat comm)
  uint32_t uid = 0;                  // status
  uint64_t utime = 0, stime = 0;     // jiffies, stat
  uint64_t vm_rss_kb = 0, vm_size_kb = 0, vm_swap_kb = 0;  // status
  double cpu_pct = 0;                // derived by Store
};

struct Snapshot {
  CpuTimes cpu;
  int ncpu = 1;
  MemInfo mem;
  SysInfo sys;
  std::vector<ProcInfo> procs;
  double cpu_pct = 0;                // derived by Store
};
