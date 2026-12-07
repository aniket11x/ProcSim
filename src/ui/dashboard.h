#pragma once
#include <termios.h>
#include <string>
#include <vector>
#include "alert/alert_engine.h"
#include "model/store.h"
#include "model/view_model.h"

// ANSI terminal dashboard. Construction enters raw mode + alternate screen; destruction restores both.
class Dashboard {
 public:
  Dashboard();
  ~Dashboard();
  Dashboard(const Dashboard&) = delete;
  Dashboard& operator=(const Dashboard&) = delete;

  void render(const Store& st, const ViewModel& vm, const std::vector<Alert>& alerts,
              const std::string& input, bool typing) const;

  // Pure: builds the whole frame as text (lines joined by '\n'). color=false -> no escapes.
  static std::string compose(const Store& st, const ViewModel& vm, const std::vector<Alert>& alerts,
                             const std::string& input, bool typing, int cols, int rows, bool color);
  static void terminal_size(int& cols, int& rows);  // leaves args untouched if unknown

 private:
  termios orig_{};
};
