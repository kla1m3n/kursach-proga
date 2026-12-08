add_executable(achievements main.cpp command_line.cpp)
target_link_libraries(achievements PRIVATE ach::library)
