add_executable(ach_tests
    test_main.cpp
    test_manager.cpp
    test_rules.cpp
    test_containers.cpp
    test_memory.cpp
)
target_link_libraries(ach_tests PRIVATE ach::library ach_catch ach_allocation_counter)
add_test(NAME unit COMMAND ach_tests)
find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME cli COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/test_cli.py"
        "$<TARGET_FILE:achievements>")
endif()
