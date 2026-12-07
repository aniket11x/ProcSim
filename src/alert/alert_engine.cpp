#include "alert/alert_engine.h"
#include <cstdio>
#include <cstdlib>

bool parse_rule(const std::string& spec, Rule& out) {
  auto op = spec.find_first_of("<>");
  if (op == std::string::npos || op == 0) return false;
  const std::string name = spec.substr(0, op), num = spec.substr(op + 1);
  Rule r;
  r.greater = spec[op] == '>';
  if (name == "cpu") r.metric = Metric::Cpu;
  else if (name == "mem") r.metric = Metric::Mem;
  else if (name == "swap") r.metric = Metric::Swap;
  else if (name == "load") r.metric = Metric::Load;
  else if (name == "proc.cpu") r.metric = Metric::ProcCpu;
  else if (name == "proc.rss") r.metric = Metric::ProcRssMb;
  else return false;
  if (num.empty()) return false;
  char* end = nullptr;
  r.threshold = std::strtod(num.c_str(), &end);
  if (*end != '\0') return false;
  out = r;
  return true;
}

template <class... A>
static std::string fmt(const char* f, A... a) {
  char b[160];
  std::snprintf(b, sizeof b, f, a...);
  return b;
}

std::vector<Alert> AlertEngine::evaluate(const Store& st, Clock::time_point now) {
  std::vector<Alert> out;
  const Snapshot& s = st.cur();
  if (s.mem.total_kb == 0) return out;  // nothing collected yet

  auto hit = [](double v, const Rule& r) { return r.greater ? v > r.threshold : v < r.threshold; };
  auto emit = [&](const std::string& key, std::string msg) {
    auto it = last_.find(key);
    const bool fresh = it == last_.end() || now - it->second >= cooldown_;
    if (fresh) last_[key] = now;
    out.push_back({std::move(msg), fresh});
  };

  const double avail = static_cast<double>(s.mem.available_kb ? s.mem.available_kb : s.mem.free_kb);
  const double mem_pct = 100.0 * (1.0 - avail / static_cast<double>(s.mem.total_kb));
  const double swap_pct = s.mem.swap_total_kb
      ? 100.0 * (1.0 - static_cast<double>(s.mem.swap_free_kb) / static_cast<double>(s.mem.swap_total_kb))
      : 0.0;

  for (size_t i = 0; i < rules_.size(); ++i) {
    const Rule& r = rules_[i];
    const std::string k = std::to_string(i);
    const char op = r.greater ? '>' : '<';
    switch (r.metric) {
      case Metric::Cpu:  // needs two samples
        if (st.has_prev() && hit(s.cpu_pct, r))
          emit(k, fmt("CPU %.1f%% %c %g%%", s.cpu_pct, op, r.threshold));
        break;
      case Metric::Mem:
        if (hit(mem_pct, r)) emit(k, fmt("Memory %.1f%% %c %g%%", mem_pct, op, r.threshold));
        break;
      case Metric::Swap:
        if (s.mem.swap_total_kb && hit(swap_pct, r))
          emit(k, fmt("Swap %.1f%% %c %g%%", swap_pct, op, r.threshold));
        break;
      case Metric::Load:
        if (hit(s.sys.load1, r)) emit(k, fmt("Load %.2f %c %g", s.sys.load1, op, r.threshold));
        break;
      case Metric::ProcCpu:
        if (!st.has_prev()) break;
        for (const auto& p : s.procs)
          if (hit(p.cpu_pct, r))
            emit(k + ":" + std::to_string(p.pid),
                 fmt("%s (%d) CPU %.1f%% %c %g%%", p.name.c_str(), p.pid, p.cpu_pct, op, r.threshold));
        break;
      case Metric::ProcRssMb:
        for (const auto& p : s.procs) {
          const double mb = static_cast<double>(p.vm_rss_kb) / 1024.0;
          if (hit(mb, r))
            emit(k + ":" + std::to_string(p.pid),
                 fmt("%s (%d) RSS %.0f MB %c %g MB", p.name.c_str(), p.pid, mb, op, r.threshold));
        }
        break;
    }
  }
  return out;
}
