/******************************************************************
 *
 * uEcho for C
 *
 * Copyright (C) The uecho Authors 2015
 *
 * This is licensed under BSD-style license, see file COPYING.
 *
 ******************************************************************/

#include <boost/test/unit_test.hpp>

#include <array>
#include <string>
#include <uecho/net/interface.h>
#include <uecho/util/log.h>
#include <uecho/util/logs.h>

BOOST_AUTO_TEST_CASE(LogFunction)
{
  const char* msg = "hello";

  uecho_log_debug("%s", msg);
  uecho_log_warn("%s", msg);
  uecho_log_error("%s", msg);
  uecho_log_info("%s", msg);
}

BOOST_AUTO_TEST_CASE(LogOversizedPackets)
{
  std::array<byte, 512> packet;
  packet.fill(0xAB);
  std::string longText(1024, 'x');
  for (uEchoLogLevel level : { UECHO_LOG_NONE, UECHO_LOG_ALL }) {
    uecho_log_setlevel(level);
    for (size_t length : { size_t(1), size_t(109), size_t(110), size_t(111), packet.size() }) {
      uecho_net_socket_debug("R", UECHO_NET_IPV4_LOOPBACK, UECHO_NET_IPV4_LOOPBACK, packet.data(), length);
      uecho_net_socket_error(longText.c_str(), longText.c_str(), longText.c_str(), packet.data(), length);
    }
    uecho_net_socket_debug(nullptr, nullptr, nullptr, packet.data(), packet.size());
    uecho_net_socket_debug("R", "", "", nullptr, 1);
  }
  uecho_log_setlevel(UECHO_LOG_DEBUG);
}

namespace {
struct LogSink {
  std::string line;
  int calls = 0;
  int releases = 0;
};

void uecho_log_test_capture_jsonl(const char* line, size_t size, void* context)
{
  auto& sink = *static_cast<LogSink*>(context);
  sink.line.assign(line, size);
  ++sink.calls;
  // Never recursively redeliver an application log to the application.
  uecho_log_error("nested");
}
void uecho_log_test_release_jsonl(void* context)
{
  ++static_cast<LogSink*>(context)->releases;
}

void uecho_log_test_clear_self(const char*, size_t, void* context)
{
  auto& sink = *static_cast<LogSink*>(context);
  ++sink.calls;
  uecho_log_set_jsonl_handler(nullptr, nullptr, nullptr, UECHO_LOG_NONE, 0);
  BOOST_CHECK_EQUAL(sink.releases, 0);
}
}

BOOST_AUTO_TEST_CASE(LogJSONLRuntimeHandler)
{
  LogSink sink;
  uecho_log_clear_targets();
  uecho_log_set_jsonl_handler(nullptr, nullptr, nullptr, UECHO_LOG_NONE, 0);
  int evaluations = 0;
  uecho_log_debug("disabled %d", ++evaluations);
  BOOST_CHECK_EQUAL(evaluations, 0);

  BOOST_REQUIRE(uecho_log_set_jsonl_handler(uecho_log_test_capture_jsonl, &sink, uecho_log_test_release_jsonl, UECHO_LOG_ERROR, 0) > 0);
  uecho_log_debug("filtered %d", ++evaluations);
  BOOST_CHECK_EQUAL(evaluations, 0);
  uecho_log_error("a%c%c%c%s", 0, '\n', '"', "東京");
  BOOST_CHECK_EQUAL(sink.calls, 1);
  BOOST_CHECK(sink.line.find("\"schema_version\":1") != std::string::npos);
  BOOST_CHECK(sink.line.find("\"severity\":1") != std::string::npos);
  BOOST_CHECK(sink.line.find("\\u0000\\u000a\\\"東京") != std::string::npos);
  BOOST_CHECK_EQUAL(sink.line.find('\n'), sink.line.size() - 1);
  BOOST_CHECK_EQUAL(sink.releases, 0);
  uecho_log_set_jsonl_handler(nullptr, nullptr, nullptr, UECHO_LOG_NONE, 0);
  BOOST_CHECK_EQUAL(sink.releases, 1);
}

BOOST_AUTO_TEST_CASE(LogShareSafeTargetNeverReceivesRawPackets)
{
  LogSink sink;
  uecho_log_clear_targets();
  BOOST_REQUIRE(uecho_log_set_jsonl_handler(uecho_log_test_capture_jsonl, &sink, uecho_log_test_release_jsonl, UECHO_LOG_ALL, 1) > 0);
  const byte packet = 0xAB;
  uecho_net_socket_debug("R", "private", "private", &packet, 1);
  uecho_log_error("ordinary");
  BOOST_CHECK_EQUAL(sink.calls, 0);
  uecho_log_set_jsonl_handler(nullptr, nullptr, nullptr, UECHO_LOG_NONE, 0);
  BOOST_CHECK_EQUAL(sink.releases, 1);
}


BOOST_AUTO_TEST_CASE(LogHandlerMayClearItself)
{
  LogSink sink;
  uecho_log_clear_targets();
  BOOST_REQUIRE(uecho_log_set_jsonl_handler(uecho_log_test_clear_self, &sink, uecho_log_test_release_jsonl, UECHO_LOG_INFO, 0) > 0);
  uecho_log_info("clear callback");
  BOOST_CHECK_EQUAL(sink.calls, 1);
  BOOST_CHECK_EQUAL(sink.releases, 1);
  BOOST_CHECK_EQUAL(uecho_log_is_enabled(UECHO_LOG_INFO), 0);
}

BOOST_AUTO_TEST_CASE(LogBuiltInMasksAndLegacyThreshold)
{
  uecho_log_clear_targets();
  BOOST_REQUIRE(uecho_log_add_target("stdout", UECHO_LOG_ERROR) > 0);
  BOOST_REQUIRE(uecho_log_add_target("stderr", UECHO_LOG_DEBUG) > 0);
  BOOST_CHECK(uecho_log_is_enabled(UECHO_LOG_DEBUG));
  BOOST_CHECK(uecho_log_is_enabled(UECHO_LOG_ERROR));
  BOOST_CHECK(!uecho_log_is_enabled(UECHO_LOG_WARN));
  uecho_log_setlevel(UECHO_LOG_WARN);
  BOOST_CHECK(uecho_log_is_enabled(UECHO_LOG_WARN));
  BOOST_CHECK(!uecho_log_is_enabled(UECHO_LOG_INFO));
  uecho_log_clear_targets();
  BOOST_CHECK(!uecho_log_is_enabled(UECHO_LOG_ERROR));
}
