#include <cmath>
#include <cstdio>
#include "collect/cpu_reader.h"
#include "collect/mem_reader.h"
#include "collect/proc_reader.h"
#include "collect/sys_reader.h"
#include "model/store.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static const ProcInfo* find(const Snapshot& s, int pid) {
  for (const auto& p : s.procs) if (p.pid == pid) return &p;
  return nullptr;
}

int main() {
  const std::string root = std::string(FIXTURE_DIR) + "/basic";
  Snapshot s;

  CHECK(SysReader(root).read(s));
  CHECK(std::fabs(s.sys.uptime_s - 12345.67) < 1e-6);
  CHECK(std::fabs(s.sys.load1 - 0.52) < 1e-9);

  CHECK(MemReader(root).read(s));
  CHECK(s.mem.total_kb == 16000000 && s.mem.available_kb == 9000000 && s.mem.swap_free_kb == 1500000);

  CHECK(CpuReader(root).read(s));
  CHECK(s.cpu.total() == 9630 && s.ncpu == 2);

  CHECK(ProcReader(root).read(s));
  CHECK(s.procs.size() == 2);
  const ProcInfo* a = find(s, 1234);
  CHECK(a != nullptr);
  if (a) {
    CHECK(a->name == "my (app) x" && a->state == 'S' && a->ppid == 1 && a->threads == 4);
    CHECK(a->utime == 150 && a->stime == 50 && a->uid == 1000);
    CHECK(a->vm_rss_kb == 51200 && a->vm_size_kb == 204800 && a->vm_swap_kb == 1024);
  }
  const ProcInfo* k = find(s, 2);
  CHECK(k != nullptr);
  if (k) CHECK(k->name == "kthreadd" && k->vm_rss_kb == 0 && k->stime == 5);

  CHECK(!ProcReader(root + "/nope").read(s));

  // Store: total +200, idle +100 -> 50% system; proc +50 jiffies on 2 cores -> 50%
  Snapshot p0, p1;
  p0.ncpu = p1.ncpu = 2;
  p0.cpu.user = 100; p0.cpu.idle = 900;
  p1.cpu.user = 200; p1.cpu.idle = 1000;
  ProcInfo pi; pi.pid = 7; pi.utime = 100;
  p0.procs.push_back(pi);
  pi.utime = 150;
  p1.procs.push_back(pi);
  Store st;
  st.push(p0);
  CHECK(!st.has_prev());
  st.push(p1);
  CHECK(st.has_prev());
  CHECK(std::fabs(st.cur().cpu_pct - 50.0) < 1e-9);
  CHECK(std::fabs(st.cur().procs[0].cpu_pct - 50.0) < 1e-9);

  std::printf(fails ? "%d failure(s)\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}
