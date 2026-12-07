#include "ui/dashboard.h"
#include <sys/ioctl.h>
#include <unistd.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

struct Pal { const char *rst = "", *bold = "", *rev = "", *red = "", *grn = "", *yel = ""; };
Pal palette(bool on) {
  Pal p;
  if (on) { p.rst = "\x1b[0m"; p.bold = "\x1b[1m"; p.rev = "\x1b[7m";
            p.red = "\x1b[31m"; p.grn = "\x1b[32m"; p.yel = "\x1b[33m"; }
  return p;
}

template <class... A>
std::string fmt(const char* f, A... a) {
  char b[256];
  std::snprintf(b, sizeof b, f, a...);
  return b;
}

std::string fit(const std::string& s, size_t w) { return s.size() > w ? s.substr(0, w) : s; }

std::string human_kb(uint64_t kb) {
  if (kb < 1024) return fmt("%lluK", static_cast<unsigned long long>(kb));
  const double m = static_cast<double>(kb) / 1024.0;
  return m < 1024 ? fmt("%.0fM", m) : fmt("%.1fG", m / 1024.0);
}

std::string uptime_str(double s) {
  const long t = static_cast<long>(s), d = t / 86400, h = t % 86400 / 3600, m = t % 3600 / 60, x = t % 60;
  return d ? fmt("%ldd %02ld:%02ld:%02ld", d, h, m, x) : fmt("%02ld:%02ld:%02ld", h, m, x);
}

std::string bar(double pct, int w, const Pal& p) {
  pct = std::clamp(pct, 0.0, 100.0);
  const int f = static_cast<int>(std::lround(pct / 100.0 * w));
  const char* col = pct < 60 ? p.grn : pct < 85 ? p.yel : p.red;
  return "[" + std::string(col) + std::string(f, '#') + p.rst + std::string(w - f, '.') + "]";
}

}  // namespace

std::string Dashboard::compose(const Store& st, const ViewModel& vm, const std::vector<Alert>& alerts,
                               const std::string& input, bool typing, int cols, int rows, bool color) {
  const Pal p = palette(color);
  const Snapshot& s = st.cur();
  const size_t W = static_cast<size_t>(std::max(cols, 20));
  const int bw = std::clamp(static_cast<int>(W) - 30, 5, 30);  // bar width shrinks on narrow terminals
  std::vector<std::string> L;

  L.push_back(p.bold + fit(fmt("ProcSim  up %s  load %.2f %.2f %.2f  tasks %zu",
                               uptime_str(s.sys.uptime_s).c_str(), s.sys.load1, s.sys.load5,
                               s.sys.load15, s.procs.size()), W) + p.rst);

  L.push_back(st.has_prev()
      ? "CPU   " + bar(s.cpu_pct, bw, p) + fmt(" %5.1f%%  %d %s", s.cpu_pct, s.ncpu, s.ncpu == 1 ? "core" : "cores")
      : "CPU   " + bar(0, bw, p) + "   n/a");

  const double total = static_cast<double>(s.mem.total_kb);
  if (total > 0) {
    const uint64_t avail = s.mem.available_kb ? s.mem.available_kb : s.mem.free_kb;
    const uint64_t used = s.mem.total_kb - std::min(avail, s.mem.total_kb);
    const double pct = 100.0 * static_cast<double>(used) / total;
    L.push_back("Mem   " + bar(pct, bw, p) +
                fmt(" %5.1f%%  %s / %s", pct, human_kb(used).c_str(), human_kb(s.mem.total_kb).c_str()));
  } else {
    L.push_back("Mem   n/a");
  }

  if (s.mem.swap_total_kb) {
    const uint64_t used = s.mem.swap_total_kb - std::min(s.mem.swap_free_kb, s.mem.swap_total_kb);
    const double pct = 100.0 * static_cast<double>(used) / static_cast<double>(s.mem.swap_total_kb);
    L.push_back("Swap  " + bar(pct, bw, p) +
                fmt(" %5.1f%%  %s / %s", pct, human_kb(used).c_str(), human_kb(s.mem.swap_total_kb).c_str()));
  } else {
    L.push_back("Swap  none");
  }

  if (alerts.empty()) {
    L.push_back("");
  } else {
    std::string a = "! " + alerts[0].msg;
    if (alerts.size() > 1) a += fmt("  (+%zu more)", alerts.size() - 1);
    L.push_back(std::string(p.bold) + p.red + fit(a, W) + p.rst);
  }

  auto mark = [&](SortKey k, const char* name) {
    std::string n = name;
    if (vm.key() == k) n += vm.desc() ? "v" : "^";
    return n;
  };
  std::string hdr = fit(fmt("%7s %6s %1s %7s %8s %8s %7s %4s %s",
                            mark(SortKey::Pid, "PID").c_str(), "UID", "S",
                            mark(SortKey::Cpu, "CPU%").c_str(), mark(SortKey::Mem, "RSS").c_str(),
                            "VSZ", "SWAP", "THR", mark(SortKey::Name, "NAME").c_str()), W);
  hdr.resize(W, ' ');
  L.push_back(p.rev + hdr + p.rst);

  const int n = std::max(0, rows - 7);  // 6 lines above the rows + 1 footer
  if (n > 0) {
    for (const ProcInfo* q : vm.rows(st, static_cast<size_t>(n)))
      L.push_back(fit(fmt("%7d %6u %c %7.1f %8s %8s %7s %4d %s", q->pid, q->uid, q->state, q->cpu_pct,
                          human_kb(q->vm_rss_kb).c_str(), human_kb(q->vm_size_kb).c_str(),
                          human_kb(q->vm_swap_kb).c_str(), q->threads, q->name.c_str()), W));
  }

  if (typing) {
    L.push_back(fit("filter> " + input + "_", W));
  } else {
    std::string f = "q quit  c cpu  m mem  p pid  n name  / filter";
    if (!vm.filter().empty()) f += "  [filter: " + vm.filter() + "]";
    L.push_back(fit(f, W));
  }

  std::string out;
  for (size_t i = 0; i < L.size(); ++i) out += (i ? "\n" : "") + L[i];
  return out;
}

void Dashboard::terminal_size(int& cols, int& rows) {
  winsize w{};
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0 && w.ws_col > 0 && w.ws_row > 0) {
    cols = w.ws_col;
    rows = w.ws_row;
  }
}

Dashboard::Dashboard() {
  tcgetattr(STDIN_FILENO, &orig_);
  termios raw = orig_;
  raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);  // keep ISIG so Ctrl-C still works
  raw.c_cc[VMIN] = 0;
  raw.c_cc[VTIME] = 0;
  tcsetattr(STDIN_FILENO, TCSANOW, &raw);
  std::fputs("\x1b[?1049h\x1b[?25l", stdout);  // alt screen, hide cursor
  std::fflush(stdout);
}

Dashboard::~Dashboard() {
  std::fputs("\x1b[?25h\x1b[?1049l", stdout);
  std::fflush(stdout);
  tcsetattr(STDIN_FILENO, TCSANOW, &orig_);
}

void Dashboard::render(const Store& st, const ViewModel& vm, const std::vector<Alert>& alerts,
                       const std::string& input, bool typing) const {
  int cols = 80, rows = 24;
  terminal_size(cols, rows);
  const std::string frame = compose(st, vm, alerts, input, typing, cols, rows, true);
  std::string out = "\x1b[H";
  for (char c : frame) {
    if (c == '\n') out += "\x1b[K";  // clear rest of line before moving down
    out += c;
  }
  out += "\x1b[K\x1b[J";             // clear to end of line and below
  for (const auto& a : alerts) if (a.is_new) { out += '\a'; break; }
  std::fwrite(out.data(), 1, out.size(), stdout);
  std::fflush(stdout);
}
