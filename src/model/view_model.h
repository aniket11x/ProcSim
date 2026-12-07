#pragma once
#include <string>
#include <vector>
#include "model/snapshot.h"
#include "model/store.h"

enum class SortKey { Pid, Name, Cpu, Mem };

// Sort/filter state for the process table. Returned pointers point into the
// Store's current snapshot and are valid until the next Store::push().
class ViewModel {
 public:
  void sort_by(SortKey k);  // same key: flip order; new key: Cpu/Mem desc, Pid/Name asc
  void set_sort(SortKey k, bool desc) { key_ = k; desc_ = desc; }
  void set_filter(const std::string& f);  // case-insensitive substring of name or pid
  SortKey key() const { return key_; }
  bool desc() const { return desc_; }
  const std::string& filter() const { return filter_; }  // lowercase
  std::vector<const ProcInfo*> rows(const Store& st, size_t limit = 0) const;  // 0 = all

 private:
  bool match(const ProcInfo& p) const;
  SortKey key_ = SortKey::Cpu;
  bool desc_ = true;
  std::string filter_;  // lowercase
};
