#include <chrono>
#include <cstdio>
#include "alert/alert_engine.h"
#include "model/view_model.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static ProcInfo mk(int pid, const char* name, double cpu, uint64_t rss) {
  ProcInfo p; p.pid = pid; p.name = name; p.cpu_pct = cpu; p.vm_rss_kb = rss; return p;
}
static std::vector<int> pids(const std::vector<const ProcInfo*>& v) {
  std::vector<int> o; for (auto* p : v) o.push_back(p->pid); return o;
}

int main() {
  Snapshot s;
  s.mem.total_kb = 1000; s.mem.available_kb = 100;  // 90% used
  s.procs = {mk(1, "alpha", 10, 100), mk(2, "Beta", 80, 50), mk(3, "alphabet", 5, 300)};
  Store st;
  st.push(s);

  // --- ViewModel
  ViewModel vm;
  CHECK((pids(vm.rows(st)) == std::vector<int>{2, 1, 3}));          // default: CPU desc
  vm.set_filter("ALPHA");
  CHECK((pids(vm.rows(st)) == std::vector<int>{1, 3}));             // case-insensitive
  vm.set_filter("2");
  CHECK((pids(vm.rows(st)) == std::vector<int>{2}));                // matches pid
  vm.set_filter("");
  vm.sort_by(SortKey::Mem);
  CHECK((pids(vm.rows(st)) == std::vector<int>{3, 1, 2}));
  vm.sort_by(SortKey::Name);
  CHECK((pids(vm.rows(st)) == std::vector<int>{1, 3, 2}));          // alpha, alphabet, Beta
  vm.sort_by(SortKey::Name);
  CHECK((pids(vm.rows(st)) == std::vector<int>{2, 3, 1}));          // flipped
  vm.sort_by(SortKey::Cpu);
  CHECK((pids(vm.rows(st, 2)) == std::vector<int>{2, 1}));          // top-N

  // --- parse_rule
  Rule r;
  CHECK(parse_rule("cpu>90", r) && r.metric == Metric::Cpu && r.greater && r.threshold == 90);
  CHECK(parse_rule("load<0.5", r) && r.metric == Metric::Load && !r.greater);
  CHECK(parse_rule("proc.rss>2048", r) && r.metric == Metric::ProcRssMb);
  CHECK(!parse_rule("foo>1", r));
  CHECK(!parse_rule("cpu=5", r));
  CHECK(!parse_rule("cpu>x", r));
  CHECK(!parse_rule(">5", r));

  // --- AlertEngine
  std::vector<Rule> rules(3);
  CHECK(parse_rule("mem>80", rules[0]) && parse_rule("proc.cpu>50", rules[1]) && parse_rule("cpu>90", rules[2]));
  AlertEngine eng(rules, std::chrono::seconds(30));
  const auto t0 = AlertEngine::Clock::now();

  auto a = eng.evaluate(st, t0);
  CHECK(a.size() == 1 && a[0].is_new);              // mem only: cpu rules need a previous sample

  Snapshot s2 = s; s2.cpu.user = 100; s2.cpu.idle = 100;   // second sample enables cpu rules
  s2.procs[1].utime = 1000;
  st.push(s2);
  st.push(s);                                       // cur has pre-set cpu_pct values; has_prev now true
  a = eng.evaluate(st, t0 + std::chrono::seconds(1));
  CHECK(a.size() == 2);                             // mem + proc.cpu(Beta 80%)
  for (auto& x : a) if (x.msg.find("Beta") != std::string::npos) CHECK(x.is_new);  // first time for pid 2
  a = eng.evaluate(st, t0 + std::chrono::seconds(10));
  for (auto& x : a) CHECK(!x.is_new);               // within cooldown
  a = eng.evaluate(st, t0 + std::chrono::seconds(40));
  for (auto& x : a) CHECK(x.is_new);                // cooldown expired

  std::printf(fails ? "%d failure(s)\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}
