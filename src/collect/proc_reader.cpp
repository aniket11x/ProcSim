#include "collect/proc_reader.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;

// /proc/[pid]/stat: "pid (comm) state ppid ... utime stime ... num_threads ..."
// comm may contain spaces and ')', so split on the FIRST '(' and LAST ')'.
static bool parse_stat(const std::string& path, ProcInfo& p) {
  std::ifstream f(path);
  std::string line;
  if (!std::getline(f, line)) return false;
  auto lp = line.find('('), rp = line.rfind(')');
  if (lp == std::string::npos || rp == std::string::npos || rp < lp) return false;
  p.name = line.substr(lp + 1, rp - lp - 1);
  std::istringstream is(line.substr(rp + 1));
  std::vector<std::string> t;
  for (std::string tok; is >> tok;) t.push_back(tok);
  if (t.size() < 18) return false;  // need up to num_threads (field 20)
  try {
    p.state = t[0][0];
    p.ppid = std::stoi(t[1]);
    p.utime = std::stoull(t[11]);
    p.stime = std::stoull(t[12]);
    p.threads = std::stoi(t[17]);
  } catch (...) {
    return false;
  }
  return true;
}

// /proc/[pid]/status: "Key:\tvalue [kB]". Kernel threads have no Vm* lines.
static void parse_status(const std::string& path, ProcInfo& p) {
  std::ifstream f(path);
  std::string line;
  while (std::getline(f, line)) {
    auto c = line.find(':');
    if (c == std::string::npos) continue;
    std::string k = line.substr(0, c), v = line.substr(c + 1);
    v.erase(0, v.find_first_not_of(" \t"));
    if (k == "Name") p.name = v;
    else if (k == "Uid") p.uid = static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 10));
    else if (k == "VmRSS") p.vm_rss_kb = std::strtoull(v.c_str(), nullptr, 10);
    else if (k == "VmSize") p.vm_size_kb = std::strtoull(v.c_str(), nullptr, 10);
    else if (k == "VmSwap") p.vm_swap_kb = std::strtoull(v.c_str(), nullptr, 10);
  }
}

bool ProcReader::read(Snapshot& s) const {
  std::error_code ec;
  fs::directory_iterator it(root_, ec), end;
  if (ec) return false;
  s.procs.clear();
  for (; it != end; it.increment(ec)) {
    if (ec) break;
    const std::string name = it->path().filename().string();
    if (name.empty() || !std::all_of(name.begin(), name.end(),
                                     [](unsigned char c) { return std::isdigit(c); }))
      continue;
    ProcInfo p;
    if (!parse_stat(it->path().string() + "/stat", p)) continue;  // exited mid-scan
    parse_status(it->path().string() + "/status", p);              // optional
    p.pid = std::atoi(name.c_str());
    s.procs.push_back(std::move(p));
  }
  return true;
}
