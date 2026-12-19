/******************************************************************
 *
 * uEcho for C
 *
 * Copyright (C) The uecho Authors 2015
 *
 * This is licensed under BSD-style license, see file COPYING.
 *
 ******************************************************************/

#ifndef _UECHO_UTIL_LOG_H_
#define _UECHO_UTIL_LOG_H_

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  UECHO_LOG_NONE = 0x00,
  UECHO_LOG_ERROR = 0x01,
  UECHO_LOG_WARN = 0x02,
  UECHO_LOG_INFO = 0x04,
  UECHO_LOG_DEBUG = 0x08,
  UECHO_LOG_ALL = 0xFF,
} uEchoLogLevel;

/* Legacy threshold selects an implicit stdout target; NONE disables it. */
void uecho_log_setlevel(uEchoLogLevel level);

/* Built-in names stdout/stderr or a file path. The logger owns opened files. */
int uecho_log_add_target(const char* target, int severityMask);
int uecho_log_clear_targets(void);

/* One process-wide callback. A successful registration owns context until all
 * calls on that registration finish, then invokes release (outside the lock).
 * A callback may replace or clear itself. Nested logs skip callbacks on the
 * same thread. The line is borrowed and includes the terminating newline,
 * but the size does not include the trailing NUL. Pass NULL to clear.
 * Existing message records aren't share-safe and never reach safe-only targets. */
typedef void (*uEchoLogJSONLHandler)(const char* line, size_t size, void* context);
typedef void (*uEchoLogContextRelease)(void* context);
int uecho_log_set_jsonl_handler(uEchoLogJSONLHandler handler, void* context,
    uEchoLogContextRelease release, int severityMask, int shareSafeOnly);
int uecho_log_is_enabled(int severity);

#define uecho_log(severity, ...) do { \
  int uecho_log_severity_ = (severity); \
  if (uecho_log_is_enabled(uecho_log_severity_)) \
    uecho_log_output(uecho_log_severity_, __FILE__, __LINE__, __func__, __VA_ARGS__); \
} while (0)
#define uecho_log_error(...) uecho_log(UECHO_LOG_ERROR, __VA_ARGS__)
#define uecho_log_warn(...) uecho_log(UECHO_LOG_WARN, __VA_ARGS__)
#define uecho_log_info(...) uecho_log(UECHO_LOG_INFO, __VA_ARGS__)
#define uecho_log_debug(...) uecho_log(UECHO_LOG_DEBUG, __VA_ARGS__)

void uecho_log_output(int severity, const char* file, int lineN, const char* function, const char* format, ...);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* _UECHO_UTIL_LOG_H_ */
