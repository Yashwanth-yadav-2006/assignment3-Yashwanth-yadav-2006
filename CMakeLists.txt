cmake_minimum_required(VERSION 3.0.0)
project(aesd-assignments)

set(AUTOTEST_SOURCES
    test/assignment1/Test_hello.c
    test/assignment1/Test_assignment_validate.c
    ../student-test/assignment1/Test_validate_username.c
    test/assignment3/Test_systemcalls.c
)

set(TESTED_SOURCE
    ../examples/autotest-validate/autotest-validate.c
    ../examples/systemcalls/systemcalls.c
)

add_subdirectory(assignment-autotest)
