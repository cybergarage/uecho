/******************************************************************
 *
 * uEcho for C
 *
 * Copyright (C) The uecho Authors 2015
 *
 * This is licensed under BSD-style license, see file COPYING.
 *
 ******************************************************************/

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <uecho/util/_log.h>
#include <uecho/util/mutex.h>

#if defined(WIN32)
#define snprintf _snprintf
#define vsnprintf _vsnprintf
#endif

#if defined(WIN32) && !defined(WINCE)
static SRWLOCK logMutex = SRWLOCK_INIT;
#define UECHO_LOG_LOCK() AcquireSRWLockExclusive(&logMutex)
#define UECHO_LOG_UNLOCK() ReleaseSRWLockExclusive(&logMutex)
#elif defined(WINCE) || defined(BTRON) || defined(ITRON) || defined(TENGINE)
#include <stdatomic.h>
static atomic_flag logMutex = ATOMIC_FLAG_INIT;
static void uecho_log_lock(void) { while (atomic_flag_test_and_set(&logMutex)) {} }
#define UECHO_LOG_LOCK() uecho_log_lock()
#define UECHO_LOG_UNLOCK() atomic_flag_clear(&logMutex)
#else
static pthread_mutex_t logMutex = PTHREAD_MUTEX_INITIALIZER;
#define UECHO_LOG_LOCK() pthread_mutex_lock(&logMutex)
#define UECHO_LOG_UNLOCK() pthread_mutex_unlock(&logMutex)
#endif

#if defined(_MSC_VER)
#define LOG_THREAD_LOCAL __declspec(thread)
#else
#define LOG_THREAD_LOCAL _Thread_local
#endif

struct Handler {
  struct Handler* next;
  uEchoLogJSONLHandler callback;
  uEchoLogContextRelease release;
  void* context;
  char* fileName; /* NULL for the application callback. */
  unsigned refs;
  int mask;
  int safeOnly;
};

static struct Handler* targets;
static LOG_THREAD_LOCAL int insideHandler;
static uEchoLogLevel legacyLevel = UECHO_LOG_NONE;

void uecho_log_setlevel(uEchoLogLevel level)
{
  UECHO_LOG_LOCK();
  legacyLevel = level;
  UECHO_LOG_UNLOCK();
}

static void uecho_log_release_handler(struct Handler* target)
{
  if (!target)
    return;
  UECHO_LOG_LOCK();
  unsigned remaining = --target->refs;
  UECHO_LOG_UNLOCK();
  if (!remaining) {
    if (target->release)
      target->release(target->context);
    free(target->fileName);
    free(target);
  }
}

int uecho_log_set_jsonl_handler(uEchoLogJSONLHandler callback, void* context,
    uEchoLogContextRelease release, int severityMask, int shareSafeOnly)
{
  struct Handler* target = NULL;
  if (callback) {
    target = calloc(1, sizeof(*target));
    if (!target)
      return -1;
    target->callback = callback;
    target->release = release;
    target->context = context;
    target->refs = 1;
    target->mask = severityMask;
    target->safeOnly = shareSafeOnly;
  }
  UECHO_LOG_LOCK();
  struct Handler** link = &targets;
  while (*link && (*link)->fileName)
    link = &(*link)->next;
  struct Handler* previous = *link;
  if (previous)
    *link = previous->next;
  if (target) {
    target->next = targets;
    targets = target;
  }
  UECHO_LOG_UNLOCK();
  uecho_log_release_handler(previous);
  return 1;
}

static int uecho_log_target_enabled(const struct Handler* target, int severity, int safe)
{
  return severity && (severity & target->mask) == severity
      && (safe || !target->safeOnly) && (!insideHandler || target->fileName);
}

static int uecho_log_is_enabled_internal(int severity, int safe)
{
  UECHO_LOG_LOCK();
  int enabled = severity > 0 && severity <= (int)legacyLevel;
  for (struct Handler* target = targets; target && !enabled; target = target->next)
    enabled = uecho_log_target_enabled(target, severity, safe);
  UECHO_LOG_UNLOCK();
  return enabled;
}

int uecho_log_is_enabled(int severity)
{
  return uecho_log_is_enabled_internal(severity, 0);
}

static void uecho_log_file_line(const char* line, size_t size, void* context)
{
  (void)size;
  fputs(line, context);
}

static void uecho_log_close_file(void* context)
{
  fclose(context);
}

int uecho_log_add_target(const char* name, int mask)
{
  if (!name || !*name)
    return -1;
  struct Handler* target = calloc(1, sizeof(*target));
  if (!target)
    return -1;
  size_t nameLength = strlen(name) + 1;
  target->fileName = malloc(nameLength);
  if (!target->fileName) {
    free(target);
    return -1;
  }
  memcpy(target->fileName, name, nameLength);
  UECHO_LOG_LOCK();
  for (struct Handler* old = targets; old; old = old->next) {
    if (old->fileName && strcmp(name, old->fileName) == 0) {
      old->mask |= mask;
      UECHO_LOG_UNLOCK();
      free(target->fileName);
      free(target);
      return 1;
    }
  }
  FILE* file = strcmp(name, "stdout") == 0 ? stdout : strcmp(name, "stderr") == 0 ? stderr : fopen(name, "w");
  if (!file) {
    UECHO_LOG_UNLOCK();
    free(target->fileName);
    free(target);
    return -1;
  }
  target->context = file;
  target->callback = uecho_log_file_line;
  target->release = (file == stdout || file == stderr) ? NULL : uecho_log_close_file;
  target->refs = 1;
  target->mask = mask;
  target->next = targets;
  targets = target;
  UECHO_LOG_UNLOCK();
  return 1;
}

int uecho_log_clear_targets(void)
{
  UECHO_LOG_LOCK();
  struct Handler* removed = NULL;
  legacyLevel = UECHO_LOG_NONE;
  struct Handler** link = &targets;
  while (*link) {
    struct Handler* target = *link;
    if (!target->fileName) {
      link = &target->next;
      continue;
    }
    *link = target->next;
    target->next = removed;
    removed = target;
  }
  UECHO_LOG_UNLOCK();
  while (removed) {
    struct Handler* next = removed->next;
    uecho_log_release_handler(removed);
    removed = next;
  }
  return 1;
}

static void uecho_log_utc_timestamp(char output[21])
{
  time_t now = time(NULL);
  UECHO_LOG_LOCK();
  struct tm* tm = gmtime(&now);
  if (!tm || !strftime(output, 21, "%Y-%m-%dT%H:%M:%SZ", tm))
    memcpy(output, "1970-01-01T00:00:00Z", 21);
  UECHO_LOG_UNLOCK();
}

static void uecho_log_emit_line(int severity, int safe, const char* line)
{
  struct Handler* local[8];
  struct Handler** captured = local;
  size_t count = 0;
  UECHO_LOG_LOCK();
  for (struct Handler* target = targets; target; target = target->next)
    if (uecho_log_target_enabled(target, severity, safe))
      ++count;
  if (count > sizeof(local) / sizeof(*local)) {
    captured = calloc(count, sizeof(*captured));
    if (!captured) {
      UECHO_LOG_UNLOCK();
      return;
    }
  }
  size_t next = 0;
  for (struct Handler* target = targets; target; target = target->next) {
    if (uecho_log_target_enabled(target, severity, safe)) {
      ++target->refs;
      captured[next++] = target;
    }
  }
  int useLegacy = severity > 0 && severity <= (int)legacyLevel;
  for (size_t index = 0; index < count && useLegacy; ++index)
    if (captured[index]->fileName && captured[index]->context == stdout)
      useLegacy = 0;
  UECHO_LOG_UNLOCK();
  size_t length = strlen(line);
  if (useLegacy)
    uecho_log_file_line(line, length, stdout);
  for (size_t index = 0; index < count; ++index) {
    struct Handler* target = captured[index];
    int previous = insideHandler;
    if (!target->fileName)
      insideHandler = 1;
    target->callback(line, length, target->context);
    insideHandler = previous;
    uecho_log_release_handler(target);
  }
  if (captured != local)
    free(captured);
}

static size_t uecho_log_utf8_width(const unsigned char* bytes, size_t remaining)
{
  unsigned char c = bytes[0];
  size_t width = c >= 0xC2 && c <= 0xDF ? 2 :
      c >= 0xE0 && c <= 0xEF ? 3 : c >= 0xF0 && c <= 0xF4 ? 4 : 0;
  if (width > remaining)
    return 0;
  for (size_t i = 1; i < width; ++i)
    if ((bytes[i] & 0xC0) != 0x80)
      return 0;
  if (width > 1 && ((c == 0xE0 && bytes[1] < 0xA0) || (c == 0xED && bytes[1] >= 0xA0)
      || (c == 0xF0 && bytes[1] < 0x90) || (c == 0xF4 && bytes[1] >= 0x90)))
    return 0;
  return width;
}

/* Input bounded to MAX_LOG_BUF-1; output requires 6x that plus NUL. */
static void uecho_log_escape_message(char* output, const unsigned char* bytes, size_t count)
{
  static const char hex[] = "0123456789abcdef";
  const unsigned char* end = bytes + count;
  while (bytes < end) {
    unsigned char c = *bytes;
    if (c < 0x20) {
      memcpy(output, "\\u00", 4);
      output[4] = hex[c >> 4];
      output[5] = hex[c & 15];
      output += 6;
    }
    else if (c == '"' || c == '\\') {
      *output++ = '\\'; *output++ = (char)c;
    }
    else if (c < 0x80) {
      *output++ = (char)c;
    }
    else {
      size_t width = uecho_log_utf8_width(bytes, (size_t)(end - bytes));
      if (width) {
        memcpy(output, bytes, width);
        output += width;
        bytes += width;
        continue;
      }
      memcpy(output, "\\ufffd", 6);
      output += 6;
    }
    ++bytes;
  }
  *output = '\0';
}


void uecho_log_output(int severity, const char* file, int lineN, const char* function, const char* format, ...)
{
  (void)file; (void)lineN; (void)function;
  if (!format || !uecho_log_is_enabled(severity))
    return;

  /* Embedded logger threads must not carry a 12 KB escaping buffer. */
  const size_t jsonCapacity = MAX_LOG_BUF * 6 + 128;
  char* storage = malloc(MAX_LOG_BUF + jsonCapacity);
  if (!storage)
    return;
  char* message = storage;
  char* json = storage + MAX_LOG_BUF;
  char timestamp[21];
  va_list args;
  va_start(args, format);
  message[0] = '\0';
  int produced = vsnprintf(message, MAX_LOG_BUF, format, args);
  va_end(args);
  message[MAX_LOG_BUF - 1] = '\0';
  size_t count = produced < 0 ? strlen(message) : (size_t)produced;
  if (count >= MAX_LOG_BUF)
    count = MAX_LOG_BUF - 1;

  uecho_log_utc_timestamp(timestamp);
  int prefix = snprintf(json, jsonCapacity,
      "{\"schema_version\":1,\"timestamp\":\"%s\",\"severity\":%d,\"event\":\"message\",\"message\":\"",
      timestamp, severity);
  if (prefix > 0 && prefix < 128) {
    uecho_log_escape_message(json + prefix, (const unsigned char*)message, count);
    strcat(json, "\"}\n");
    uecho_log_emit_line(severity, 0, json);
  }
  free(storage);
}
