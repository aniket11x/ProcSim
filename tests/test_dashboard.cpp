#include <cstdio>
#include <sstream>
#include "app.h"
#include "ui/dashboard.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static ProcInfo mk(int pid, const char* name, double cpu) {
  ProcInfo p; p.pid = pid; p.name = name; p.cpu_pct = cpu; p.state = 'S'; p.vm_rss_kb = 2048; return p;
}
static std::vector<std::string> lines(const std::string& s) {
  std::vector<std::string> v; std::istringstream is(s);
  for (std::string l; std::getline(is, l);) v.push_back(l);
  return v;
}

int main() {
  Snapshot s;
  s.mem.total_kb = 8 * 1024 * 1024; s.mem.available_kb = 2 * 1024 * 1024;
  s.mem.swap_total_kb = 0; s.ncpu = 4; s.sys.uptime_s = 90061; s.sys.load1 = 0.5;
  s.procs = {mk(1, "init", 1), mk(2, "busy", 90), mk(3, "mid", 40)};
  Store st; st.push(s);
  ViewModel vm;

  std::string f = Dashboard::compose(st, vm, {}, "", false, 80, 20, false);
  auto L = lines(f);
  CHECK(L.size() == 6 + 3 + 1);                                   // header block + 3 procs + footer
  CHECK(f.find('\x1b') == std::string::npos);                     // color off -> no escapes
  CHECK(L[0].find("up 1d 01:01:01") != std::string::npos);
  CHECK(L[1].find("n/a") != std::string::npos);                   // no CPU% before 2nd sample
  CHECK(L[2].find("75.0%") != std::string::npos && L[2].find("6.0G / 8.0G") != std::string::npos);
  CHECK(L[3].find("none") != std::string::npos);
  CHECK(L[5].find("CPU%v") != std::string::npos);                 // sort marker
  CHECK(L[6].find("busy") != std::string::npos && L[8].find("init") != std::string::npos);

  L = lines(Dashboard::compose(st, vm, {}, "", false, 80, 9, false));
  CHECK(L.size() == 9);                                           // rows clip the table: 2 procs
  CHECK(lines(Dashboard::compose(st, vm, {}, "", false, 80, 5, false)).size() == 7);  // no room: header only

  std::vector<Alert> al = {{"Memory 75.0% > 70%", true}, {"x", false}};
  L = lines(Dashboard::compose(st, vm, al, "", false, 80, 20, false));
  CHECK(L[4].find("! Memory") == 0 && L[4].find("(+1 more)") != std::string::npos);

  L = lines(Dashboard::compose(st, vm, {}, "ab", true, 80, 20, false));
  CHECK(L.back() == "filter> ab_");
  for (auto& l : lines(Dashboard::compose(st, vm, {}, "", false, 45, 20, false))) CHECK(l.size() <= 45);

  // parse_args
  Options o; std::string err;
  char a0[] = "procsim", a1[] = "--alert", a2[] = "cpu>90", a3[] = "--sort", a4[] = "mem", a5[] = "-i", a6[] = "0.5";
  char* ok[] = {a0, a1, a2, a3, a4, a5, a6, nullptr};
  CHECK(parse_args(7, ok, o, err));
  CHECK(o.rules.size() == 1 && o.sort == SortKey::Mem && o.interval_ms == 500);
  char b1[] = "--alert", b2[] = "bogus"; char* bad[] = {a0, b1, b2, nullptr};
  CHECK(!parse_args(3, bad, o, err));
  char c1[] = "--nope"; char* bad2[] = {a0, c1, nullptr};
  CHECK(!parse_args(2, bad2, o, err));

  std::printf(fails ? "%d failure(s)\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}
