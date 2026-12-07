#pragma once
#include "model/snapshot.h"

// Holds the latest two snapshots and derives CPU% from their deltas.
class Store {
 public:
  void push(Snapshot s);
  bool has_prev() const { return has_prev_; }
  const Snapshot& cur() const { return cur_; }
  const Snapshot& prev() const { return prev_; }

 private:
  void derive();
  Snapshot cur_, prev_;
  bool has_cur_ = false, has_prev_ = false;
};
