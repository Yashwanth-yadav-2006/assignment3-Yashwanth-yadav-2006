cmake_minimum_required(VERSION 3.0.0)
project(aesd-assignments)

# A list of all automated test source files
set(CMAKE_C_FLAGS "-pthread")

set(AUTOTEST_SOURCES
    test/assignment1/Test_hello.c
    test/assignment1/Test_assignment_validate.c
    ../student-test/assignment1/Test_validate_username.c
    test/assignment3/Test_systemcalls.c
    test/assignment4/Test_threading.c
)

set(TESTED_SOURCE
    ../examples/autotest-validate/autotest-validate.c
    ../examples/systemcalls/systemcalls.c
    ../examples/threading/threading.c
)

add_subdirectory(assignment-autotest)
