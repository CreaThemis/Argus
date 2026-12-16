#ifndef ARGUS_ARGUS_H
#define ARGUS_ARGUS_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum argus_status {
  ARGUS_STATUS_OK = 0,
  ARGUS_STATUS_ERR_INVALID_ARG = -1,
  ARGUS_STATUS_ERR_UNSUPPORTED = -2
} argus_status_t;

/**
 * Return the Argus core library version string (e.g. "0.1.0").
 */
const char *argus_version(void);

/**
 * Return the active target platform identifier (e.g. "darwin").
 */
const char *argus_platform_name(void);

#ifdef __cplusplus
}
#endif

#endif /* ARGUS_ARGUS_H */
