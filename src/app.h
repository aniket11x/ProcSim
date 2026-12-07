#pragma once
#include <cstdio>
#include <string>
#include <vector>
#include "alert/alert_engine.h"
#include "model/view_model.h"

struct Options {
  int interval_ms = 1000;
  std::vector<Rule> rules;
  int cooldown_s = 30;
  SortKey sort = SortKey::Cpu;
  std::string filter;
  std::string root = "/proc";
  bool once = false;
  bool help = false;
};

bool parse_args(int argc, char** argv, Options& o, std::string& err);
void print_usage(std::FILE* f);
int run(const Options& o);
