# ProcSim
C++17 Linux `/proc` monitor with an ANSI terminal dashboard (no dependencies).

    cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
    ./build/procsim --alert cpu\>90 --alert mem\>80 --alert proc.rss\>2048 --sort mem
    ./build/procsim --once                      # single plain frame (pipe-friendly)

Keys: `q` quit · `c m p n` sort (again = reverse) · `/` filter (Enter apply, Esc cancel)
Run `procsim --help` for all flags.
