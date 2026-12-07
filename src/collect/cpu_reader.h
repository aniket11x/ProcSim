#pragma once
#include <string>
#include <utility>
#include "model/snapshot.h"

class CpuReader {
 public:
  explicit CpuReader(std::string root = "/proc") : root_(std::move(root)) {}
  bool read(Snapshot& s) const;  // false if the source is missing/unparsable
 private:
  std::string root_;
};
