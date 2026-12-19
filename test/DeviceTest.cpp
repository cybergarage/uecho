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

#include <uecho/_controller.h>
#include <uecho/device.h>

#include "TestDevice.h"

BOOST_AUTO_TEST_CASE(DeviceSuperClassMandatoryProperties)
{
  uEchoObject* obj = uecho_device_new();

  BOOST_REQUIRE(uecho_object_hasproperty(obj, uEchoDeviceAnnoPropertyMap));
  BOOST_REQUIRE(uecho_object_hasproperty(obj, uEchoDeviceSetPropertyMap));
  BOOST_REQUIRE(uecho_object_hasproperty(obj, uEchoDeviceGetPropertyMap));

  BOOST_REQUIRE(uecho_object_hasproperty(obj, uEchoDeviceOperatingStatus));
  BOOST_REQUIRE(uecho_object_hasproperty(obj, uEchoDeviceInstallationLocation));
  BOOST_REQUIRE(uecho_object_hasproperty(obj, uEchoDeviceStandardVersion));
  BOOST_REQUIRE(uecho_object_hasproperty(obj, uEchoDeviceFaultStatus));
  BOOST_REQUIRE(uecho_object_hasproperty(obj, uEchoDeviceManufacturerCode));

  uecho_object_delete(obj);
}

BOOST_AUTO_TEST_CASE(DeviceDefaultProperties)
{
  uEchoObject* obj = uecho_device_new();

  BOOST_REQUIRE_EQUAL(uecho_device_isoperatingstatus(obj), true);
  BOOST_REQUIRE_EQUAL(uecho_device_isfaultstatus(obj), false);
  BOOST_REQUIRE_EQUAL(uecho_device_getinstallationlocation(obj), (byte)uEchoDeviceInstallationLocationUnknown);
  BOOST_REQUIRE_EQUAL(uecho_device_getstandardversion(obj), (char)uEchoDeviceVersionAppendixDefault);
  BOOST_REQUIRE_EQUAL(uecho_device_getmanufacturercode(obj), (uEchoManufactureCode)uEchoManufactureCodeDefault);

  uecho_object_delete(obj);
}

BOOST_AUTO_TEST_CASE(DeviceAppendixReleaseDecoding)
{
  const byte releaseP2[] = { 0x00, 0x00, 0x50, 0x02 };
  const byte releaseF[] = { 0x00, 0x00, 0x46, 0x00 };
  const byte reserved[] = { 0x01, 0x00, 0x50, 0x02 };
  const byte reservedSecond[] = { 0x00, 0x01, 0x50, 0x02 };
  const byte invalidRelease[] = { 0x00, 0x00, 0x70, 0x02 };
  const byte middleware[] = { 0x01, 0x0D, 0x01, 0x00 };
  const byte futureRelease[] = { 0x00, 0x00, 0x5A, 0xFF };
  char release;
  byte revision;

  BOOST_REQUIRE(uecho_device_decode_standard_version(0x01, releaseP2, sizeof(releaseP2), &release, &revision));
  BOOST_CHECK_EQUAL(release, 'P');
  BOOST_CHECK_EQUAL(revision, 2);

  BOOST_REQUIRE(uecho_device_decode_standard_version(0x02, releaseF, sizeof(releaseF), &release, &revision));
  BOOST_CHECK_EQUAL(release, 'F');
  BOOST_CHECK_EQUAL(revision, 0);

  BOOST_REQUIRE(uecho_device_decode_standard_version(0x06, futureRelease, sizeof(futureRelease), &release, &revision));
  BOOST_CHECK_EQUAL(release, 'Z');
  BOOST_CHECK_EQUAL(revision, 255);

  BOOST_CHECK(!uecho_device_decode_standard_version(0x0E, releaseP2, sizeof(releaseP2), &release, &revision));
  BOOST_CHECK(!uecho_device_decode_standard_version(0x0E, middleware, sizeof(middleware), &release, &revision));
  BOOST_CHECK(!uecho_device_decode_standard_version(0x01, reserved, sizeof(reserved), &release, &revision));
  BOOST_CHECK(!uecho_device_decode_standard_version(0x01, reservedSecond, sizeof(reservedSecond), &release, &revision));
  BOOST_CHECK(!uecho_device_decode_standard_version(0x01, invalidRelease, sizeof(invalidRelease), &release, &revision));
  BOOST_CHECK(!uecho_device_decode_standard_version(0x01, releaseP2, 3, &release, &revision));
  BOOST_CHECK(!uecho_device_decode_standard_version(0x01, releaseP2, 5, &release, &revision));
  BOOST_CHECK(!uecho_device_decode_standard_version(0x01, NULL, 4, &release, &revision));
  BOOST_CHECK(!uecho_device_decode_standard_version(0x01, releaseP2, sizeof(releaseP2), NULL, &revision));
  BOOST_CHECK(!uecho_device_decode_standard_version(0x01, releaseP2, sizeof(releaseP2), &release, NULL));
  BOOST_CHECK_EQUAL(release, 'Z');
  BOOST_CHECK_EQUAL(revision, 255);
}

BOOST_AUTO_TEST_CASE(DeviceRequest)
{
  uEchoMessage* msg;
  byte propByte;

  // Create Controller (Disable UDP Server)

  uEchoController* ctrl = uecho_controller_new();
  BOOST_REQUIRE(uecho_controller_start(ctrl));
  BOOST_REQUIRE(uecho_controller_isrunning(ctrl));

  // Add Device

  uEchoNode* node = uecho_controller_getlocalnode(ctrl);
  uEchoObject* dev = uecho_test_createtestdevice();
  BOOST_REQUIRE(uecho_node_addobject(node, dev));

  // Start Controller and Device

  BOOST_REQUIRE(uecho_controller_start(ctrl));
  BOOST_REQUIRE(uecho_controller_isrunning(ctrl));

  // Search (NotificationRequest instead of ReadRequest)

  BOOST_REQUIRE(uecho_controller_searchwithesv(ctrl, uEchoEsvNotificationRequest));

  // Find device

  uEchoObject* foundObj = uecho_test_findlocaldevice(ctrl);
  BOOST_REQUIRE(foundObj);
  uEchoNode* foundNode = uecho_object_getparentnode(foundObj);
  BOOST_REQUIRE(foundNode);
  if (!foundNode)
    return;

  // Send Message (ReadRequest)

  msg = uecho_message_new();
  uecho_message_setesv(msg, uEchoEsvReadRequest);
  uecho_message_setdestinationobjectcode(msg, uecho_object_getcode(foundObj));
  BOOST_REQUIRE(uecho_message_setproperty(msg, UECHO_TEST_PROPERTY_SWITCHCODE, NULL, 0));
  BOOST_REQUIRE(uecho_controller_sendmessage(ctrl, foundNode, msg));
  uecho_message_delete(msg);

  // Check Property (Defult:ON)

  uEchoProperty* foundProp = uecho_object_getpropertywait(foundObj, UECHO_TEST_PROPERTY_SWITCHCODE, UECHO_TEST_RESPONSE_WAIT_MAX_MTIME);
  BOOST_REQUIRE(foundProp);
  for (int n = 0; n < uEchoWaitRetryCount; n++) {
    uecho_sleep(UECHO_TEST_RESPONSE_WAIT_MAX_MTIME / uEchoWaitRetryCount);
    if (!uecho_property_getbytedata(foundProp, &propByte))
      continue;
    if (propByte == UECHO_TEST_PROPERTY_SWITCH_DEFAULT)
      break;
  }
  BOOST_REQUIRE(uecho_property_getbytedata(foundProp, &propByte));
  BOOST_REQUIRE_EQUAL(propByte, UECHO_TEST_PROPERTY_SWITCH_DEFAULT);

  // Send Message (WriteRequest:OFF)

  propByte = UECHO_TEST_PROPERTY_SWITCH_OFF;
  msg = uecho_message_new();
  uecho_message_setesv(msg, uEchoEsvWriteRequest);
  uecho_message_setdestinationobjectcode(msg, uecho_object_getcode(foundObj));
  BOOST_REQUIRE(uecho_message_setproperty(msg, UECHO_TEST_PROPERTY_SWITCHCODE, &propByte, 1));
  BOOST_REQUIRE(uecho_controller_sendmessage(ctrl, foundNode, msg));
  uecho_message_delete(msg);

  // Send Message (ReadRequest)

  msg = uecho_message_new();
  uecho_message_setesv(msg, uEchoEsvReadRequest);
  uecho_message_setdestinationobjectcode(msg, uecho_object_getcode(foundObj));
  BOOST_REQUIRE(uecho_message_setproperty(msg, UECHO_TEST_PROPERTY_SWITCHCODE, NULL, 0));
  BOOST_REQUIRE(uecho_controller_sendmessage(ctrl, foundNode, msg));
  uecho_message_delete(msg);

  // Check Property Update (OFF)

  bool propChanged = false;
  for (int n = 0; n < uEchoWaitRetryCount; n++) {
    uecho_sleep(UECHO_TEST_RESPONSE_WAIT_MAX_MTIME / uEchoWaitRetryCount);
    if (!uecho_property_getbytedata(foundProp, &propByte))
      continue;
    if (propByte == UECHO_TEST_PROPERTY_SWITCH_OFF) {
      propChanged = true;
      break;
    }
  }
  BOOST_REQUIRE(propChanged);

  // Send Message (WriteReadRequest:ON)

  propByte = UECHO_TEST_PROPERTY_SWITCH_ON;
  msg = uecho_message_new();
  uecho_message_setesv(msg, uEchoEsvWriteReadRequest);
  uecho_message_setdestinationobjectcode(msg, uecho_object_getcode(foundObj));
  BOOST_REQUIRE(uecho_message_setpropertyset(msg, UECHO_TEST_PROPERTY_SWITCHCODE, &propByte, 1));
  BOOST_REQUIRE(uecho_message_setpropertyget(msg, UECHO_TEST_PROPERTY_SWITCHCODE, NULL, 0));
  BOOST_REQUIRE(uecho_controller_sendmessage(ctrl, foundNode, msg));
  uecho_message_delete(msg);

  // Check Property Update (ON)

  propChanged = false;
  for (int n = 0; n < uEchoWaitRetryCount; n++) {
    uecho_sleep(UECHO_TEST_RESPONSE_WAIT_MAX_MTIME / uEchoWaitRetryCount);
    if (!uecho_property_getbytedata(foundProp, &propByte))
      continue;
    if (propByte == UECHO_TEST_PROPERTY_SWITCH_ON) {
      propChanged = true;
      break;
    }
  }
  BOOST_REQUIRE(propChanged);

  // Teminate

  BOOST_REQUIRE(uecho_controller_stop(ctrl));
  uecho_controller_delete(ctrl);
}
