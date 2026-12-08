# Only tests and benchmarks link the global allocation instrumentation.
add_library(ach_allocation_counter STATIC allocation_counter.cpp)
target_include_directories(ach_allocation_counter PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(ach_allocation_counter PRIVATE ach_options)
