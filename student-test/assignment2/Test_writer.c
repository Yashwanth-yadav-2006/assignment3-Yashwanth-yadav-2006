#include "unity.h"
#include <stdio.h>
#include <stdlib.h>

void test_writer(void)
{
    char buffer[100];
    FILE *file;

    int result = system("./finder-app/writer /tmp/writer_test.txt \"Hello World\"");
    TEST_ASSERT_EQUAL_INT(0, result);

    file = fopen("/tmp/writer_test.txt", "r");
    TEST_ASSERT_NOT_NULL(file);

    if (file != NULL) {
        TEST_ASSERT_NOT_NULL(fgets(buffer, sizeof(buffer), file));
        TEST_ASSERT_EQUAL_STRING("Hello World", buffer);
        fclose(file);
    }
}
