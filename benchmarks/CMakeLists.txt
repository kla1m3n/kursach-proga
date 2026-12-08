add_executable(ach_benchmark benchmark.cpp)
target_link_libraries(ach_benchmark PRIVATE ach::library ach_allocation_counter)
