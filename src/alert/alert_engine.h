#pragma once
#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>
#include "model/store.h"

// CLI form (repeatable):  --alert cpu>90  --alert mem>80  --alert proc.rss>2048
// Metrics: cpu, mem (used %), swap (used %), load (1-min), proc.cpu (%), proc.rss (MB)
enum class Metric { Cpu, Mem, Swap, Load, ProcCpu, ProcRssMb };

struct Rule {
  Metric metric = Metric::Cpu;
  bool greater = true;   // '>' or '<'
  double threshold = 0;
};

bool parse_rule(const std::string& spec, Rule& out);  // false on bad syntax/metric/number

struct Alert {
  std::string msg;
  bool is_new;  // not fired within the cooldown window (UI can beep / highlight)
};

class AlertEngine {
 public:
  using Clock = std::chrono::steady_clock;
  explicit AlertEngine(std::vector<Rule> rules, std::chrono::seconds cooldown = std::chrono::seconds(30))
      : rules_(std::move(rules)), cooldown_(cooldown) {}

  // Returns every alert whose condition holds right now (banner), flagged new or repeat.
  std::vector<Alert> evaluate(const Store& st, Clock::time_point now = Clock::now());

 private:
  std::vector<Rule> rules_;
  std::chrono::seconds cooldown_;
  std::unordered_map<std::string, Clock::time_point> last_;  // key: rule[:pid]
};
