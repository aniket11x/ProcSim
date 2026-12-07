cmake_minimum_required(VERSION 3.16)
project(procsim CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

add_library(procsim_core
  src/collect/cpu_reader.cpp
  src/collect/mem_reader.cpp
  src/collect/proc_reader.cpp
  src/collect/sys_reader.cpp
  src/model/store.cpp
  src/model/view_model.cpp
  src/alert/alert_engine.cpp
  src/ui/dashboard.cpp
  src/app.cpp)
target_include_directories(procsim_core PUBLIC src)

add_executable(procsim src/main.cpp)
target_link_libraries(procsim procsim_core)

enable_testing()
add_executable(test_readers tests/test_readers.cpp)
target_link_libraries(test_readers procsim_core)
target_compile_definitions(test_readers PRIVATE FIXTURE_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures")
add_test(NAME readers COMMAND test_readers)

add_executable(test_model tests/test_model.cpp)
target_link_libraries(test_model procsim_core)
add_test(NAME model COMMAND test_model)

add_executable(test_dashboard tests/test_dashboard.cpp)
target_link_libraries(test_dashboard procsim_core)
add_test(NAME dashboard COMMAND test_dashboard)
