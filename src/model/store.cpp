#include "model/store.h"
#include <algorithm>
#include <unordered_map>

void Store::push(Snapshot s) {
  if (has_cur_) {
    prev_ = std::move(cur_);
    has_prev_ = true;
  }
  cur_ = std::move(s);
  has_cur_ = true;
  if (has_prev_) derive();
}

// System CPU% = busy / total jiffies over the interval.
// Process CPU% is top-style (Irix): 100 = one full core, so it can exceed 100 on multi-core.
void Store::derive() {
  const uint64_t t1 = cur_.cpu.total(), t0 = prev_.cpu.total();
  if (t1 <= t0) return;  // no time elapsed or counters reset
  const uint64_t dt = t1 - t0;
  const uint64_t di = cur_.cpu.idle_all() >= prev_.cpu.idle_all()
                          ? cur_.cpu.idle_all() - prev_.cpu.idle_all() : 0;
  cur_.cpu_pct = 100.0 * static_cast<double>(dt - std::min(di, dt)) / dt;

  std::unordered_map<int, uint64_t> before;
  before.reserve(prev_.procs.size());
  for (const auto& p : prev_.procs) before[p.pid] = p.utime + p.stime;
  for (auto& p : cur_.procs) {
    auto it = before.find(p.pid);
    if (it == before.end()) continue;  // new process: no delta yet
    const uint64_t now = p.utime + p.stime;
    if (now < it->second) continue;    // PID reused
    p.cpu_pct = 100.0 * static_cast<double>(now - it->second) * cur_.ncpu / dt;
  }
}
