#include "argus/argus.h"
#include "argus_platform.h"

#ifndef ARGUS_VERSION_STRING
#define ARGUS_VERSION_STRING "0.1.0"
#endif

const char *argus_version(void) {
    return ARGUS_VERSION_STRING;
}

const char *argus_platform_name(void) {
    return argus_platform_internal_name();
}
