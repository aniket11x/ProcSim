#include "model/view_model.h"
#include <algorithm>
#include <cctype>

static std::string lower(std::string s) {
  for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

void ViewModel::sort_by(SortKey k) {
  if (k == key_) { desc_ = !desc_; return; }
  key_ = k;
  desc_ = (k == SortKey::Cpu || k == SortKey::Mem);
}

void ViewModel::set_filter(const std::string& f) { filter_ = lower(f); }

bool ViewModel::match(const ProcInfo& p) const {
  if (filter_.empty()) return true;
  return lower(p.name).find(filter_) != std::string::npos ||
         std::to_string(p.pid).find(filter_) != std::string::npos;
}

std::vector<const ProcInfo*> ViewModel::rows(const Store& st, size_t limit) const {
  std::vector<const ProcInfo*> v;
  for (const auto& p : st.cur().procs)
    if (match(p)) v.push_back(&p);

  auto sgn = [](auto a, auto b) { return (a > b) - (a < b); };
  auto less = [&](const ProcInfo* a, const ProcInfo* b) {
    int c = 0;
    switch (key_) {
      case SortKey::Pid:  c = sgn(a->pid, b->pid); break;
      case SortKey::Name: c = sgn(lower(a->name).compare(lower(b->name)), 0); break;
      case SortKey::Cpu:  c = sgn(a->cpu_pct, b->cpu_pct); break;
      case SortKey::Mem:  c = sgn(a->vm_rss_kb, b->vm_rss_kb); break;
    }
    if (c == 0) return a->pid < b->pid;  // stable, deterministic ties
    return desc_ ? c > 0 : c < 0;
  };

  if (limit && limit < v.size()) {
    std::partial_sort(v.begin(), v.begin() + limit, v.end(), less);
    v.resize(limit);
  } else {
    std::sort(v.begin(), v.end(), less);
  }
  return v;
}
