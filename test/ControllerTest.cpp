/******************************************************************
 *
 * uEcho for C
 *
 * Copyright (C) The uecho Authors 2015
 *
 * This is licensed under BSD-style license, see file COPYING.
 *
 ******************************************************************/

#include <array>
#include <boost/test/unit_test.hpp>
#include <thread>

#include <uecho/_controller.h>
#include <uecho/_node.h>
#include <uecho/net/interface.h>
#include <uecho/profile.h>
#include <uecho/util/timer.h>

#include "TestDevice.h"

static uEchoMessage* uecho_test_response(uEchoMessage* request, uEchoEsv esv)
{
  uEchoMessage* response = uecho_message_copy(request);
  uecho_message_setesv(response, esv);
  uecho_message_setsourceobjectcode(response, uecho_message_getdestinationobjectcode(request));
  uecho_message_setdestinationobjectcode(response, uecho_message_getsourceobjectcode(request));
  uecho_message_setsourceaddress(response, "192.0.2.1");
  return response;
}

BOOST_AUTO_TEST_CASE(ControllerResponseIdentity)
{
  uEchoController* controller = uecho_controller_new();
  uEchoMessage* request = uecho_message_new();
  uEchoMessage* result = uecho_message_new();
  uecho_message_settid(request, 42);
  uecho_message_setsourceobjectcode(request, uEchoNodeProfileObject);
  uecho_message_setdestinationobjectcode(request, 0x001101);
  uecho_message_setdestinationaddress(request, "192.0.2.1");
  uecho_message_setesv(request, uEchoEsvReadRequest);
  uecho_message_setproperty(request, 0x80, nullptr, 0);
  uecho_controller_setpostrequestmessage(controller, request);
  uecho_controller_setpostresponsemessage(controller, result);
  uEchoMessage* response = uecho_test_response(request, uEchoEsvReadResponse);
  BOOST_CHECK(uecho_controller_ispostresponsemessage(controller, response));
  uecho_message_setsourceaddress(response, "192.0.2.2");
  BOOST_CHECK(!uecho_controller_ispostresponsemessage(controller, response));
  uecho_controller_servermessagelistener(controller, response);
  BOOST_CHECK(!uecho_controller_ispostresponsereceived(controller));
  uecho_message_setsourceaddress(response, "192.0.2.1");
  uecho_message_setsourceobjectcode(response, 0x001102);
  BOOST_CHECK(!uecho_controller_ispostresponsemessage(controller, response));
  uecho_message_setsourceobjectcode(response, 0x001101);
  uecho_message_setdestinationobjectcode(response, 0x001101);
  BOOST_CHECK(!uecho_controller_ispostresponsemessage(controller, response));
  uecho_message_setdestinationobjectcode(response, uEchoNodeProfileObject);
  uecho_message_settid(response, 43);
  BOOST_CHECK(!uecho_controller_ispostresponsemessage(controller, response));
  uecho_message_settid(response, 42);
  uecho_message_setesv(response, uEchoEsvWriteResponse);
  BOOST_CHECK(!uecho_controller_ispostresponsemessage(controller, response));
  uecho_message_setesv(response, uEchoEsvReadResponse);
  uecho_property_setcode(uecho_message_getproperty(response, 0), 0x81);
  BOOST_CHECK(!uecho_controller_ispostresponsemessage(controller, response));
  uecho_property_setcode(uecho_message_getproperty(response, 0), 0x80);
  byte first = 0x30;
  byte second = 0x31;
  uecho_message_setproperty(response, 0x80, &first, 1);
  uecho_controller_servermessagelistener(controller, response);
  BOOST_CHECK(uecho_controller_ispostresponsereceived(controller));
  uecho_message_setproperty(response, 0x80, &second, 1);
  uecho_controller_servermessagelistener(controller, response);
  BOOST_CHECK_EQUAL(uecho_property_getdata(uecho_message_getproperty(result, 0))[0], first);
  uecho_controller_setpostrequestmessage(controller, nullptr);
  uecho_controller_setpostresponsemessage(controller, nullptr);
  uecho_message_delete(response);
  uecho_message_delete(result);
  uecho_message_delete(request);
  uecho_controller_delete(controller);
}

BOOST_AUTO_TEST_CASE(ControllerResponseServicesAndSetGetCopy)
{
  for (uEchoEsv esv : { uEchoEsv(uEchoEsvWriteRequest), uEchoEsv(uEchoEsvWriteRequestResponseRequired), uEchoEsv(uEchoEsvReadRequest), uEchoEsv(uEchoEsvNotificationRequest), uEchoEsv(uEchoEsvWriteReadRequest), uEchoEsv(uEchoEsvNotificationResponseRequired) }) {
    uEchoMessage* request = uecho_message_new();
    uecho_message_settid(request, 1);
    uecho_message_setsourceobjectcode(request, uEchoNodeProfileObject);
    uecho_message_setdestinationobjectcode(request, 0x001101);
    uecho_message_setesv(request, esv);
    if (esv == uEchoEsvWriteReadRequest) {
      byte value = 0x30;
      uecho_message_setpropertyset(request, 0x80, &value, 1);
      uecho_message_setpropertyget(request, 0x81, nullptr, 0);
    }
    else
      uecho_message_setproperty(request, 0x80, nullptr, 0);
    uEchoEsv success;
    uEchoEsv error;
    if (uecho_message_requestesv2responseesv(esv, &success)) {
      uEchoMessage* response = uecho_test_response(request, success);
      BOOST_CHECK(uecho_message_isresponsemessage(request, response));
      uecho_message_clear(response);
      BOOST_CHECK(!uecho_message_isresponsemessage(request, response));
      uecho_message_delete(response);
    }
    if (uecho_message_requestesv2errorresponseesv(esv, &error)) {
      uEchoMessage* response = uecho_test_response(request, error);
      BOOST_CHECK(uecho_message_isresponsemessage(request, response));
      uecho_message_delete(response);
    }
    uEchoMessage* unrelated = uecho_test_response(request, uEchoEsvWriteRequest);
    BOOST_CHECK(!uecho_message_isresponsemessage(request, unrelated));
    uecho_message_delete(unrelated);
    uecho_message_delete(request);
  }
  uEchoMessage* request = uecho_message_new();
  uecho_message_setsourceobjectcode(request, uEchoNodeProfileObject);
  uecho_message_setdestinationobjectcode(request, 0x001100);
  uecho_message_setesv(request, uEchoEsvReadRequest);
  uEchoMessage* response = uecho_test_response(request, uEchoEsvReadResponse);
  uecho_message_setsourceobjectcode(response, 0x001101);
  BOOST_CHECK(uecho_message_isresponsemessage(request, response));
  uecho_message_setsourceobjectcode(response, 0x001201);
  BOOST_CHECK(!uecho_message_isresponsemessage(request, response));
  uecho_message_delete(response);
  uecho_message_delete(request);
}

BOOST_AUTO_TEST_CASE(ControllerFailedPostClearsPendingState)
{
  uEchoController* controller = uecho_controller_new();
  uEchoNode* peer = uecho_node_new();
  uecho_node_setaddress(peer, "");
  uEchoMessage* request = uecho_message_search_new();
  uEchoMessage* response = uecho_message_new();
  BOOST_CHECK(!uecho_controller_postmessage(controller, peer, request, response));
  BOOST_CHECK(!uecho_controller_ispostresponsewaiting(controller));
  uecho_message_delete(request);
  uecho_message_delete(response);
  uecho_node_delete(peer);
  uecho_controller_delete(controller);
}

BOOST_AUTO_TEST_CASE(ControllerPostTimeoutAndInvalidInputs)
{
  uEchoController* controller = uecho_controller_new();
  uEchoNode* peer = uecho_node_new();
  uecho_node_setaddress(peer, UECHO_NET_IPV4_LOOPBACK);
  uEchoMessage* request = uecho_message_search_new();
  uEchoMessage* response = uecho_message_new();
  BOOST_CHECK(!uecho_controller_postmessage(nullptr, peer, request, response));
  BOOST_CHECK(!uecho_controller_postmessage(controller, nullptr, request, response));
  BOOST_CHECK(!uecho_controller_postmessage(controller, peer, nullptr, response));
  BOOST_CHECK(!uecho_controller_postmessage(controller, peer, request, nullptr));
  BOOST_CHECK(!uecho_controller_postmessage(controller, peer, request, request));
  BOOST_CHECK(!uecho_controller_ispostresponsemessage(nullptr, response));
  BOOST_CHECK(!uecho_controller_ispostresponsemessage(controller, nullptr));
  // An unstarted controller sends UDP but has no receiver to complete the post.
  uecho_controller_setpostwaitemilitime(controller, CLOCKS_PER_SEC / 50);
  BOOST_CHECK(!uecho_controller_postmessage(controller, peer, request, response));
  BOOST_CHECK(!uecho_controller_ispostresponsewaiting(controller));
  BOOST_CHECK_EQUAL(uecho_message_getesv(response), 0);
  BOOST_CHECK_EQUAL(uecho_message_gettid(response), 0);
  BOOST_CHECK_EQUAL(uecho_message_getdestinationaddress(request), UECHO_NET_IPV4_LOOPBACK);
  // A response from an object not present in the cached node must be ignored.
  uecho_controller_addnode(controller, peer);
  uecho_message_setsourceaddress(response, UECHO_NET_IPV4_LOOPBACK);
  uecho_message_setsourceobjectcode(response, 0x001101);
  uecho_message_setdestinationobjectcode(response, uEchoNodeProfileObject);
  uecho_message_setesv(response, uEchoEsvReadResponse);
  uecho_controller_servermessagelistener(controller, response);
  BOOST_CHECK_EQUAL(uecho_node_getobjectcount(peer), 1);
  uecho_message_delete(request);
  uecho_message_delete(response);
  uecho_controller_delete(controller);
}

BOOST_AUTO_TEST_CASE(ControllerDiscoversNodeFromInstanceListNotification)
{
  uEchoController* controller = uecho_controller_new();
  BOOST_REQUIRE(controller);
  uEchoMessage* announcement = uecho_message_new();
  BOOST_REQUIRE(announcement);
  uecho_message_setesv(announcement, uEchoEsvNotification);
  uecho_message_setsourceobjectcode(announcement, uEchoNodeProfileObject);
  uecho_message_setdestinationobjectcode(announcement, uEchoNodeProfileObject);
  uecho_message_setsourceaddress(announcement, "192.0.2.1");
  const std::array<byte, 7> instances = { 2, 0x0F, 0x20, 0x01, 0x02, 0x91, 0x01 };

  // A malformed instance list and an unrelated object's D5 do not discover a node.
  uecho_message_setproperty(announcement, uEchoNodeProfileClassInstanceListNotification, instances.data(), instances.size() - 1);
  uecho_controller_servermessagelistener(controller, announcement);
  BOOST_CHECK_EQUAL(uecho_controller_getnodecount(controller), 0);
  uecho_message_setsourceobjectcode(announcement, 0x029101);
  uecho_message_setproperty(announcement, uEchoNodeProfileClassInstanceListNotification, instances.data(), instances.size());
  uecho_controller_servermessagelistener(controller, announcement);
  BOOST_CHECK_EQUAL(uecho_controller_getnodecount(controller), 0);

  uecho_message_setsourceobjectcode(announcement, uEchoNodeProfileObject);
  uecho_message_setdestinationobjectcode(announcement, 0x029101);
  uecho_controller_servermessagelistener(controller, announcement);
  BOOST_CHECK_EQUAL(uecho_controller_getnodecount(controller), 0);
  uecho_message_setdestinationobjectcode(announcement, uEchoNodeProfileObject);

  uecho_node_setaddress(uecho_controller_getlocalnode(controller), "192.0.2.2");
  uecho_message_setsourceaddress(announcement, "192.0.2.2");
  uecho_controller_servermessagelistener(controller, announcement);
  BOOST_CHECK_EQUAL(uecho_controller_getnodecount(controller), 0);

  uecho_message_setsourceaddress(announcement, "192.0.2.1");
  uecho_controller_servermessagelistener(controller, announcement);
  uEchoNode* node = uecho_controller_getnodebyaddress(controller, "192.0.2.1");
  BOOST_CHECK(node);
  if (node) {
    BOOST_CHECK(uecho_node_hasobjectbycode(node, 0x0F2001));
    BOOST_CHECK(uecho_node_hasobjectbycode(node, 0x029101));
    uecho_controller_servermessagelistener(controller, announcement);
    BOOST_CHECK_EQUAL(uecho_controller_getnodecount(controller), 1);
    BOOST_CHECK_EQUAL(uecho_node_getobjectcount(node), 3);
  }
  uecho_message_setsourceobjectcode(announcement, uEchoNodeProfileObjectReadOnly);
  uecho_message_setsourceaddress(announcement, "192.0.2.3");
  uecho_controller_servermessagelistener(controller, announcement);
  BOOST_CHECK_EQUAL(uecho_controller_getnodecount(controller), 2);
  uecho_message_delete(announcement);
  uecho_controller_delete(controller);
}

BOOST_AUTO_TEST_CASE(ControllerDiscoveryKeepsKnownAndPrivateInstanceCodes)
{
  uEchoController* controller = uecho_controller_new();
  BOOST_REQUIRE(controller);
  uEchoMessage* response = uecho_message_search_new();
  BOOST_REQUIRE(response);
  uecho_message_setesv(response, uEchoEsvReadResponse);
  uecho_message_setsourceaddress(response, "192.0.2.1");
  const std::array<byte, 7> instances = { 2, 0x0F, 0x20, 0x01, 0x02, 0x91, 0x01 };
  uecho_message_setproperty(response, uEchoNodeProfileClassSelfNodeInstanceListS, instances.data(), instances.size());
  uecho_controller_servermessagelistener(controller, response);
  uEchoNode* node = uecho_controller_getnodebyaddress(controller, "192.0.2.1");
  BOOST_CHECK(node);
  if (node) {
    BOOST_CHECK(uecho_node_hasobjectbycode(node, 0x0F2001));
    BOOST_CHECK(uecho_node_hasobjectbycode(node, 0x029101));
  }
  uecho_message_delete(response);
  uecho_controller_delete(controller);
}

BOOST_AUTO_TEST_CASE(ControllerDiscoveryOmitsOwnEmptyD6ButKeepsOtherNodes)
{
  uEchoController* controller = uecho_controller_new();
  BOOST_REQUIRE(controller);
  uEchoNode* local = uecho_controller_getlocalnode(controller);
  const char* localAddress = "192.0.2.1";
  const char* remoteAddress = "192.0.2.2";
  uecho_node_setaddress(local, localAddress);
  // The controller is not started; these only prepare discovery transactions.
  BOOST_REQUIRE(uecho_controller_search(controller));
  const uEchoTID firstSearch = uecho_node_getlasttid(local);
  BOOST_REQUIRE(uecho_controller_search(controller));

  uEchoMessage* reply = uecho_message_search_new();
  BOOST_REQUIRE(reply);
  uecho_message_setesv(reply, uEchoEsvReadResponse);
  uecho_message_settid(reply, firstSearch);
  const byte empty = 0;
  uecho_message_setproperty(reply, uEchoNodeProfileClassSelfNodeInstanceListS, &empty, 1);
  uecho_message_setsourceaddress(reply, localAddress);
  uecho_controller_servermessagelistener(controller, reply);
  BOOST_CHECK_EQUAL(uecho_controller_getnodecount(controller), 0);

  // Same-host emulators may legitimately answer with equipment EOJs.
  const std::array<byte, 4> objects = { 1, 0x02, 0x91, 0x01 };
  uecho_message_setproperty(reply, uEchoNodeProfileClassSelfNodeInstanceListS, objects.data(), objects.size());
  uecho_controller_servermessagelistener(controller, reply);
  uEchoNode* emulator = uecho_controller_getnodebyaddress(controller, localAddress);
  BOOST_REQUIRE(emulator);
  BOOST_CHECK(uecho_node_hasobjectbycode(emulator, 0x029101));

  // A real remote empty profile is not a local echo.
  uecho_message_setproperty(reply, uEchoNodeProfileClassSelfNodeInstanceListS, &empty, 1);
  uecho_message_setsourceaddress(reply, remoteAddress);
  uecho_controller_servermessagelistener(controller, reply);
  BOOST_CHECK(uecho_controller_getnodebyaddress(controller, remoteAddress));
  BOOST_CHECK_EQUAL(uecho_controller_getnodecount(controller), 2);
  uecho_message_delete(reply);
  uecho_controller_delete(controller);
}

BOOST_AUTO_TEST_CASE(ControllerDiscoveryLimits)
{
  uEchoController* controller = uecho_controller_new();
  uEchoMessage* response = uecho_message_search_new();
  uecho_message_setesv(response, uEchoEsvReadResponse);
  uecho_message_setsourceaddress(response, "192.0.2.1");
  std::array<byte, 4> entry = { 2, 0x00, 0x11, 0x01 };
  uecho_message_setproperty(response, uEchoNodeProfileClassSelfNodeInstanceListS, entry.data(), entry.size());
  uecho_controller_servermessagelistener(controller, response);
  BOOST_CHECK_EQUAL(uecho_controller_getnodecount(controller), 0);
  entry[0] = 1;
  uecho_message_setsourceobjectcode(response, 0x001101);
  uecho_message_setproperty(response, uEchoNodeProfileClassSelfNodeInstanceListS, entry.data(), entry.size());
  uecho_controller_servermessagelistener(controller, response);
  BOOST_CHECK_EQUAL(uecho_controller_getnodecount(controller), 0);
  uecho_message_setsourceobjectcode(response, uEchoNodeProfileObjectReadOnly);
  uecho_controller_servermessagelistener(controller, response);
  BOOST_CHECK_EQUAL(uecho_controller_getnodecount(controller), 1);
  BOOST_CHECK(uecho_node_hasobjectbycode(uecho_controller_getnodebyaddress(controller, "192.0.2.1"), 0x001101));
  uecho_message_setsourceobjectcode(response, uEchoNodeProfileObject);
  for (size_t n = 1; n <= UECHO_CONTROLLER_MAX_OBJECTS_PER_NODE + 8; n++) {
    unsigned int code = 0x001000 + n;
    entry[1] = (code >> 16) & 0xFF;
    entry[2] = (code >> 8) & 0xFF;
    entry[3] = code & 0xFF;
    uecho_message_setproperty(response, uEchoNodeProfileClassSelfNodeInstanceListS, entry.data(), entry.size());
    uecho_controller_servermessagelistener(controller, response);
  }
  uEchoNode* peer = uecho_controller_getnodebyaddress(controller, "192.0.2.1");
  BOOST_REQUIRE(peer);
  BOOST_CHECK_EQUAL(uecho_node_getobjectcount(peer), UECHO_CONTROLLER_MAX_OBJECTS_PER_NODE);
  BOOST_CHECK(uecho_node_hasobjectbycode(peer, 0x001001));
  for (size_t n = 2; n <= UECHO_CONTROLLER_MAX_NODES + 8; n++) {
    const struct in_addr peerAddress = { htonl(0xC0000200u + n) };
    std::array<char, INET_ADDRSTRLEN> address = {};
    BOOST_REQUIRE(inet_ntop(AF_INET, &peerAddress, address.data(), address.size()));
    uecho_message_setsourceaddress(response, address.data());
    std::array<byte, 1> empty = { 0 };
    uecho_message_setproperty(response, uEchoNodeProfileClassSelfNodeInstanceListS, empty.data(), empty.size());
    uecho_controller_servermessagelistener(controller, response);
  }
  BOOST_CHECK_EQUAL(uecho_controller_getnodecount(controller), UECHO_CONTROLLER_MAX_NODES);
  uecho_message_delete(response);
  uecho_controller_delete(controller);
}

BOOST_AUTO_TEST_CASE(ControllerRun)
{
  uEchoController* ctrl = uecho_controller_new();

  BOOST_REQUIRE(!uecho_controller_getuserdata(ctrl));

  BOOST_REQUIRE(uecho_controller_start(ctrl));
  BOOST_REQUIRE(uecho_controller_stop(ctrl));

  uecho_controller_delete(ctrl);
}

BOOST_AUTO_TEST_CASE(ControllerOption)
{
  uEchoController* ctrl = uecho_controller_new();

  BOOST_REQUIRE_EQUAL(uecho_controller_isoptionenabled(ctrl, uEchoOptionNone), false);
  BOOST_REQUIRE_EQUAL(uecho_controller_isoptionenabled(ctrl, uEchoControllerOptionDisableUdpServer), false);

  uecho_controller_enableoption(ctrl, uEchoControllerOptionDisableUdpServer);
  BOOST_REQUIRE_EQUAL(uecho_controller_isoptionenabled(ctrl, uEchoControllerOptionDisableUdpServer), true);

  uecho_controller_disableoption(ctrl, uEchoControllerOptionDisableUdpServer);
  BOOST_REQUIRE_EQUAL(uecho_controller_isoptionenabled(ctrl, uEchoControllerOptionDisableUdpServer), false);

  uecho_controller_delete(ctrl);
}

BOOST_AUTO_TEST_CASE(ControllerUdpOption)
{
  uEchoController* ctrl = uecho_controller_new();

  BOOST_REQUIRE_EQUAL(uecho_controller_isudpserverenabled(ctrl), true);
  BOOST_REQUIRE_EQUAL(uecho_server_isudpserverenabled(ctrl->node->server), true);

  uecho_controller_disableudpserver(ctrl);
  BOOST_REQUIRE_EQUAL(uecho_controller_isudpserverenabled(ctrl), false);
  BOOST_REQUIRE_EQUAL(uecho_server_isudpserverenabled(ctrl->node->server), false);

  uecho_controller_enableudpserver(ctrl);
  BOOST_REQUIRE_EQUAL(uecho_controller_isudpserverenabled(ctrl), true);
  BOOST_REQUIRE_EQUAL(uecho_server_isudpserverenabled(ctrl->node->server), true);

  uecho_controller_delete(ctrl);
}

BOOST_AUTO_TEST_CASE(ControllerRequest)
{
  // Create Controller (Disable UDP Server)

  uEchoController* ctrl = uecho_controller_new();
  BOOST_REQUIRE(uecho_controller_start(ctrl));
  BOOST_REQUIRE(uecho_controller_isrunning(ctrl));

  // Add Device

  uEchoNode* node = uecho_controller_getlocalnode(ctrl);
  uEchoObject* dev = uecho_test_createtestdevice();
  BOOST_REQUIRE(uecho_node_addobject(node, dev));

  // Search (NotificationRequest instead of ReadRequest)

  BOOST_REQUIRE(uecho_controller_searchwithesv(ctrl, uEchoEsvNotificationRequest));

  // Find device

  uEchoObject* foundObj = uecho_test_findlocaldevice(ctrl);
  BOOST_REQUIRE(foundObj);
  if (!foundObj)
    return;

  uEchoNode* foundNode = uecho_object_getparentnode(foundObj);
  BOOST_REQUIRE(foundNode);
  if (!foundNode)
    return;

  // Post Message (ReadRequest)

  uEchoMessage* msg = uecho_message_new();
  uecho_message_setesv(msg, uEchoEsvReadRequest);
  uecho_message_setdestinationobjectcode(msg, uecho_object_getcode(foundObj));
  BOOST_REQUIRE(uecho_message_setproperty(msg, UECHO_TEST_PROPERTY_SWITCHCODE, NULL, 0));

  uEchoMessage* res = uecho_message_new();

  BOOST_REQUIRE(uecho_controller_postmessage(ctrl, foundNode, msg, res));

  BOOST_REQUIRE_EQUAL(uecho_message_getopc(res), 1);
  BOOST_REQUIRE_EQUAL(uecho_message_getesv(res), uEchoEsvReadResponse);
  uEchoProperty* prop = uecho_message_getproperty(res, 0);
  BOOST_REQUIRE(prop);
  if (!prop)
    return;
  BOOST_REQUIRE_EQUAL(uecho_property_getcode(prop), UECHO_TEST_PROPERTY_SWITCHCODE);
  BOOST_REQUIRE_EQUAL(uecho_property_getdatasize(prop), 1);
  byte* propData = uecho_property_getdata(prop);
  BOOST_REQUIRE(propData);
  BOOST_REQUIRE_EQUAL(propData[0], UECHO_TEST_PROPERTY_SWITCH_DEFAULT);

  uecho_message_delete(res);
  uecho_message_delete(msg);

  // Post Write Message (WriteRequest:OFF)

  msg = uecho_message_new();
  uecho_message_setesv(msg, uEchoEsvWriteRequestResponseRequired);
  uecho_message_setdestinationobjectcode(msg, uecho_object_getcode(foundObj));
  byte postByte = UECHO_TEST_PROPERTY_SWITCH_OFF;
  BOOST_REQUIRE(uecho_message_setproperty(msg, UECHO_TEST_PROPERTY_SWITCHCODE, &postByte, 1));

  res = uecho_message_new();

  BOOST_REQUIRE(uecho_controller_postmessage(ctrl, foundNode, msg, res));

  BOOST_REQUIRE_EQUAL(uecho_message_getopc(res), 1);
  BOOST_REQUIRE_EQUAL(uecho_message_getesv(res), uEchoEsvWriteResponse);
  prop = uecho_message_getproperty(res, 0);
  BOOST_REQUIRE(prop);
  if (!prop)
    return;
  BOOST_REQUIRE_EQUAL(uecho_property_getcode(prop), UECHO_TEST_PROPERTY_SWITCHCODE);
  BOOST_REQUIRE_EQUAL(uecho_property_getdatasize(prop), 0);

  uecho_message_delete(res);
  uecho_message_delete(msg);

  // Post Message (ReadRequest)

  msg = uecho_message_new();
  uecho_message_setesv(msg, uEchoEsvReadRequest);
  uecho_message_setdestinationobjectcode(msg, uecho_object_getcode(foundObj));
  BOOST_REQUIRE(uecho_message_setproperty(msg, UECHO_TEST_PROPERTY_SWITCHCODE, NULL, 0));

  res = uecho_message_new();

  BOOST_REQUIRE(uecho_controller_postmessage(ctrl, foundNode, msg, res));

  BOOST_REQUIRE_EQUAL(uecho_message_getopc(res), 1);
  BOOST_REQUIRE_EQUAL(uecho_message_getesv(res), uEchoEsvReadResponse);
  prop = uecho_message_getproperty(res, 0);
  BOOST_REQUIRE(prop);
  if (!prop)
    return;
  BOOST_REQUIRE_EQUAL(uecho_property_getcode(prop), UECHO_TEST_PROPERTY_SWITCHCODE);
  BOOST_REQUIRE_EQUAL(uecho_property_getdatasize(prop), 1);
  propData = uecho_property_getdata(prop);
  BOOST_REQUIRE(propData);
  BOOST_REQUIRE_EQUAL(propData[0], UECHO_TEST_PROPERTY_SWITCH_OFF);

  uecho_message_delete(res);
  uecho_message_delete(msg);

  // A write to the read-only standard version must return the SetC error.
  msg = uecho_message_new();
  res = uecho_message_new();
  byte replacement = 0x31;
  uecho_message_setesv(msg, uEchoEsvWriteRequestResponseRequired);
  uecho_message_setdestinationobjectcode(msg, uecho_object_getcode(foundObj));
  uecho_message_setproperty(msg, 0x82, &replacement, 1);
  BOOST_REQUIRE(uecho_controller_postmessage(ctrl, foundNode, msg, res));
  BOOST_CHECK_EQUAL(uecho_message_getesv(res), uEchoEsvWriteRequestResponseRequiredError);
  uecho_message_delete(res);
  uecho_message_delete(msg);

  // Teminate

  BOOST_REQUIRE(uecho_controller_stop(ctrl));
  uecho_controller_delete(ctrl);
}

// Responses delivered by several server threads at once, including duplicates
// and late ones, must not touch the response message after postmessage() returns.

static void uecho_controller_test_postresponder(std::stop_token stop, uEchoController* ctrl)
{
  while (!stop.stop_requested()) {
    uEchoMessage* res = uecho_message_new();
    byte data = 0x30;
    uecho_mutex_lock(ctrl->node->mutex);
    uEchoTID tid = ctrl->node->lastTid;
    uecho_mutex_unlock(ctrl->node->mutex);
    uecho_message_settid(res, tid);
    uecho_message_setesv(res, uEchoEsvReadResponse);
    uecho_message_setsourceobjectcode(res, 0x029101);
    uecho_message_setdestinationobjectcode(res, uEchoNodeProfileObject);
    uecho_message_setsourceaddress(res, UECHO_NET_IPV4_LOOPBACK);
    uecho_message_setproperty(res, 0x80, &data, 1);
    uecho_controller_servermessagelistener(ctrl, res);
    uecho_controller_servermessagelistener(ctrl, res);
    uecho_message_delete(res);
  }
}

BOOST_AUTO_TEST_CASE(ControllerPostResponseRace)
{
  uEchoController* ctrl = uecho_controller_new();
  uEchoNode* dstNode = uecho_node_new();
  uecho_node_setaddress(dstNode, UECHO_NET_IPV4_LOOPBACK);
  uecho_controller_setpostwaitemilitime(ctrl, CLOCKS_PER_SEC / 200);

  std::jthread responder1(uecho_controller_test_postresponder, ctrl);
  std::jthread responder2(uecho_controller_test_postresponder, ctrl);

  int receivedCnt = 0;
  for (int n = 0; n < 500; n++) {
    uEchoMessage* msg = uecho_message_new();
    uecho_message_setesv(msg, uEchoEsvReadRequest);
    uecho_message_setdestinationobjectcode(msg, 0x029101);
    uecho_message_setproperty(msg, 0x80, nullptr, 0);
    uEchoMessage* res = uecho_message_new();
    if (uecho_controller_postmessage(ctrl, dstNode, msg, res)) {
      BOOST_REQUIRE_EQUAL(uecho_message_gettid(res), uecho_message_gettid(msg));
      BOOST_REQUIRE_EQUAL(uecho_message_getopc(res), 1);
      receivedCnt++;
    }
    uecho_message_delete(res);
    uecho_message_delete(msg);
  }

  responder1.request_stop();
  responder2.request_stop();
  responder1.join();
  responder2.join();

  BOOST_REQUIRE(0 < receivedCnt);

  uecho_node_delete(dstNode);
  uecho_controller_delete(ctrl);
}
