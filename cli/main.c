#include <stdio.h>
#include <string.h>

// #include "../core/include/argus/argus.h"
#include <argus/argus.h>

static void print_usage(const char *program_name) {
    printf("Usage: %s [--version | --help]\n", program_name);
}

int main(int argc, char *argv[]) {
    if (argc > 1) {
        if (strcmp(argv[1], "--version") == 0 || strcmp(argv[1], "-v") == 0) {
            printf("argus-cli %s (%s)\n", argus_version(), argus_platform_name());
            return 0;
        }
        if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        }
        fprintf(stderr, "Unknown option: %s\n", argv[1]);
        print_usage(argv[0]);
        return 1;
    }

    printf("Argus CLI v%s [%s] (read-only bootstrap)\n",
           argus_version(),
           argus_platform_name());
    return 0;
}
