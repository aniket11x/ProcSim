#include "app.h"
#include <poll.h>
#include <signal.h>
#include <unistd.h>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <thread>
#include "collect/cpu_reader.h"
#include "collect/mem_reader.h"
#include "collect/proc_reader.h"
#include "collect/sys_reader.h"
#include "model/store.h"
#include "ui/dashboard.h"

namespace {
volatile sig_atomic_t g_stop = 0;
void on_signal(int) { g_stop = 1; }
}  // namespace

void print_usage(std::FILE* f) {
  std::fputs(
      "usage: procsim [options]\n"
      "  -i, --interval SEC   refresh interval (default 1, min 0.1)\n"
      "      --sort KEY       cpu | mem | pid | name (default cpu)\n"
      "      --filter TEXT    initial filter (process name or pid)\n"
      "      --alert RULE     repeatable: cpu>90 mem>80 swap>50 load>4 proc.cpu>80 proc.rss>2048\n"
      "      --cooldown SEC   alert re-notify cooldown (default 30)\n"
      "      --root DIR       proc root (default /proc)\n"
      "      --once           print one frame and exit\n"
      "  -h, --help\n"
      "keys: q quit | c m p n sort (again = reverse) | / filter (Enter apply, Esc cancel)\n",
      f);
}

bool parse_args(int argc, char** argv, Options& o, std::string& err) {
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    auto value = [&](std::string& v) {
      if (i + 1 >= argc) { err = "missing value for " + a; return false; }
      v = argv[++i];
      return true;
    };
    std::string v;
    if (a == "-h" || a == "--help") {
      o.help = true;
    } else if (a == "--once") {
      o.once = true;
    } else if (a == "-i" || a == "--interval") {
      if (!value(v)) return false;
      char* end = nullptr;
      const double sec = std::strtod(v.c_str(), &end);
      if (v.empty() || *end || sec <= 0) { err = "bad interval '" + v + "'"; return false; }
      o.interval_ms = std::max(100, static_cast<int>(sec * 1000));
    } else if (a == "--sort") {
      if (!value(v)) return false;
      if (v == "cpu") o.sort = SortKey::Cpu;
      else if (v == "mem") o.sort = SortKey::Mem;
      else if (v == "pid") o.sort = SortKey::Pid;
      else if (v == "name") o.sort = SortKey::Name;
      else { err = "bad sort key '" + v + "'"; return false; }
    } else if (a == "--filter") {
      if (!value(o.filter)) return false;
    } else if (a == "--alert") {
      if (!value(v)) return false;
      Rule r;
      if (!parse_rule(v, r)) { err = "bad alert rule '" + v + "'"; return false; }
      o.rules.push_back(r);
    } else if (a == "--cooldown") {
      if (!value(v)) return false;
      char* end = nullptr;
      const long c = std::strtol(v.c_str(), &end, 10);
      if (v.empty() || *end || c < 0) { err = "bad cooldown '" + v + "'"; return false; }
      o.cooldown_s = static_cast<int>(c);
    } else if (a == "--root") {
      if (!value(o.root)) return false;
    } else {
      err = "unknown option '" + a + "'";
      return false;
    }
  }
  return true;
}

int run(const Options& o) {
  using clk = std::chrono::steady_clock;
  using ms = std::chrono::milliseconds;

  CpuReader cpu(o.root);
  MemReader mem(o.root);
  SysReader sys(o.root);
  ProcReader proc(o.root);
  auto sample = [&](Snapshot& s) { return cpu.read(s) && mem.read(s) && sys.read(s) && proc.read(s); };

  Store store;
  ViewModel vm;
  vm.set_sort(o.sort, o.sort == SortKey::Cpu || o.sort == SortKey::Mem);
  vm.set_filter(o.filter);
  AlertEngine eng(o.rules, std::chrono::seconds(o.cooldown_s));

  Snapshot first;
  if (!sample(first)) {
    std::fprintf(stderr, "procsim: cannot read %s\n", o.root.c_str());
    return 1;
  }
  store.push(std::move(first));

  if (o.once) {  // two samples one interval apart, one plain frame
    std::this_thread::sleep_for(ms(o.interval_ms));
    Snapshot second;
    if (sample(second)) store.push(std::move(second));
    int cols = 100, rows = 30;
    if (isatty(STDOUT_FILENO)) Dashboard::terminal_size(cols, rows);
    std::puts(Dashboard::compose(store, vm, eng.evaluate(store), "", false, cols, rows,
                                 isatty(STDOUT_FILENO)).c_str());
    return 0;
  }

  if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
    std::fputs("procsim: interactive mode needs a terminal (use --once for a single frame)\n", stderr);
    return 1;
  }

  struct sigaction sa{};
  sa.sa_handler = on_signal;  // no SA_RESTART: poll() returns so we can exit promptly
  sigaction(SIGINT, &sa, nullptr);
  sigaction(SIGTERM, &sa, nullptr);

  Dashboard ui;  // raw mode on; restored by destructor on any exit path below
  std::vector<Alert> alerts = eng.evaluate(store);
  std::string input, saved;
  bool typing = false, redraw = true;
  auto next = clk::now() + ms(o.interval_ms);

  while (!g_stop) {
    auto now = clk::now();
    if (now >= next) {
      Snapshot s;
      if (sample(s)) store.push(std::move(s));
      alerts = eng.evaluate(store);
      next = now + ms(o.interval_ms);
      redraw = true;
    }
    if (redraw) {
      ui.render(store, vm, alerts, input, typing);
      for (auto& a : alerts) a.is_new = false;  // beep once per alert
      redraw = false;
    }

    int wait = static_cast<int>(std::chrono::duration_cast<ms>(next - clk::now()).count());
    if (wait < 0) wait = 0;
    pollfd pfd{STDIN_FILENO, POLLIN, 0};
    if (poll(&pfd, 1, wait) > 0 && (pfd.revents & (POLLIN | POLLHUP))) {
      char buf[64];
      const ssize_t n = read(STDIN_FILENO, buf, sizeof buf);
      if (n == 0) break;  // stdin closed
      for (ssize_t i = 0; i < n; ++i) {
        const char c = buf[i];
        if (typing) {
          if (c == '\r' || c == '\n') {
            typing = false;
          } else if (c == 27) {  // Esc: cancel, restore previous filter, drop rest of sequence
            vm.set_filter(saved);
            typing = false;
            break;
          } else if (c == 127 || c == 8) {
            if (!input.empty()) input.pop_back();
            vm.set_filter(input);
          } else if (std::isprint(static_cast<unsigned char>(c))) {
            input += c;
            vm.set_filter(input);
          }
        } else {
          switch (c) {
            case 'q': g_stop = 1; break;
            case 'c': vm.sort_by(SortKey::Cpu); break;
            case 'm': vm.sort_by(SortKey::Mem); break;
            case 'p': vm.sort_by(SortKey::Pid); break;
            case 'n': vm.sort_by(SortKey::Name); break;
            case '/': typing = true; saved = vm.filter(); input.clear(); vm.set_filter(""); break;
            case 27: i = n; break;  // ignore arrow-key escape sequences
            default: break;
          }
        }
      }
      redraw = true;
    }
  }
  return 0;
}
