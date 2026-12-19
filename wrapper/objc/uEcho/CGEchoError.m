/******************************************************************
 *
 * uEcho for ObjC
 *
 * Copyright (C) The uecho Authors 2015
 *
 * This is licensed under BSD-style license, see file COPYING.
 *
 ******************************************************************/

#import "CGEchoError.h"
#import "CGEchoTypes.h"
#import "Private/CGEchoInternal.h"
#include <uecho/device.h>

_Static_assert((int)CGEchoEPCInstallationLocation == (int)uEchoDeviceInstallationLocation, "EPC drift");
_Static_assert((int)CGEchoEPCStandardVersion == (int)uEchoDeviceStandardVersion, "EPC drift");
_Static_assert((int)CGEchoEPCIdentificationNumber == (int)uEchoDeviceIdentificationNumber, "EPC drift");
_Static_assert((int)CGEchoEPCManufacturerCode == (int)uEchoObjectManufacturerCode, "EPC drift");
_Static_assert((int)CGEchoEPCProductCode == (int)uEchoDeviceProductCode, "EPC drift");
_Static_assert((int)CGEchoEPCProductionNumber == (int)uEchoDeviceProductionNumber, "EPC drift");

uint16_t CGEchoEOJClassCode(CGEchoEOJ eoj)
{
  return uecho_eoj_getclasscode(eoj);
}

uint8_t CGEchoEOJInstanceCode(CGEchoEOJ eoj)
{
  return uecho_eoj_getinstancecode(eoj);
}

BOOL CGEchoEOJIsConcrete(CGEchoEOJ eoj)
{
  return uecho_eoj_isconcrete(eoj);
}

NSErrorDomain const CGEchoErrorDomain = @"org.cybergarage.uecho";

NSErrorUserInfoKey const CGEchoErrorOperationKey = @"CGEchoOperation";
NSErrorUserInfoKey const CGEchoErrorAddressKey = @"CGEchoAddress";
NSErrorUserInfoKey const CGEchoErrorEOJKey = @"CGEchoEOJ";
NSErrorUserInfoKey const CGEchoErrorEPCKey = @"CGEchoEPC";
NSErrorUserInfoKey const CGEchoErrorTIDKey = @"CGEchoTID";
NSErrorUserInfoKey const CGEchoErrorESVKey = @"CGEchoESV";
NSErrorUserInfoKey const CGEchoErrorResponseDataKey = @"CGEchoResponseData";

const CGEchoEOJ CGEchoNodeProfileEOJ = 0x0EF001;
const CGEchoEOJ CGEchoNodeProfileReadOnlyEOJ = 0x0EF002;
const CGEchoEOJ CGEchoControllerEOJ = 0x05FF01;
const uint16_t CGEchoUDPPort = 3610;

NSError* CGEchoMakeError(CGEchoErrorCode code, NSString* description, NSDictionary* _Nullable info)
{
  NSMutableDictionary* userInfo = [NSMutableDictionary dictionaryWithDictionary:info ?: @ { }];
  userInfo[NSLocalizedDescriptionKey] = description;
  return [NSError errorWithDomain:CGEchoErrorDomain code:code userInfo:userInfo];
}

NSNumber* CGEchoDecodeManufacturerCode(NSData* data)
{
  uEchoManufactureCode code;
  return uecho_decode_manufacturer_code(data.bytes, data.length, &code) ? @(code) : nil;
}

NSString* CGEchoDecodeDeviceStandardRelease(NSData* data)
{
  char release = uecho_decode_device_standard_release(data.bytes, data.length);
  return release ? [NSString stringWithFormat:@"%c", release] : nil;
}
