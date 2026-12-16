add_executable(argus_unit_tests
    test_core.c
)

target_link_libraries(argus_unit_tests PRIVATE Argus::Core)

if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(argus_unit_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME unit.core COMMAND argus_unit_tests)
