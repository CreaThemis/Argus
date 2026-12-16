#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "argus/argus.h"

#define ARGUS_TEST_ASSERT(cond)                                                \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "Assertion failed: %s (%s:%d)\n", #cond, __FILE__, \
                    __LINE__);                                                 \
            return 1;                                                          \
        }                                                                      \
    } while (0)

int main(void) {
    const char *version = argus_version();
    const char *platform = argus_platform_name();

    ARGUS_TEST_ASSERT(version != NULL);
    ARGUS_TEST_ASSERT(strlen(version) > 0);
    ARGUS_TEST_ASSERT(platform != NULL);
    ARGUS_TEST_ASSERT(strcmp(platform, "darwin") == 0);

    return 0;
}
