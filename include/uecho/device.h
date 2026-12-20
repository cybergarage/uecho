/******************************************************************
 *
 * uEcho for C
 *
 * Copyright (C) The uecho Authors 2015
 *
 * This is licensed under BSD-style license, see file COPYING.
 *
 ******************************************************************/

#ifndef _UECHO_DEVICE_H_
#define _UECHO_DEVICE_H_

#include <uecho/object.h>

#ifdef __cplusplus
extern "C" {
#endif

/****************************************
 * Device
 ****************************************/

uEchoObject* uecho_device_new(void);

/****************************************
 * Device Object Super Class
 ****************************************/

enum {
  uEchoDeviceVersionAppendixA = 'A',
  uEchoDeviceVersionAppendixB = 'B',
  uEchoDeviceVersionAppendixC = 'C',
  uEchoDeviceVersionAppendixD = 'D',
  uEchoDeviceVersionAppendixE = 'E',
  uEchoDeviceVersionAppendixF = 'F',
  uEchoDeviceVersionAppendixG = 'G',
  uEchoDeviceVersionAppendixH = 'H',
  uEchoDeviceVersionAppendixI = 'I',
  uEchoDeviceVersionAppendixJ = 'J',
  uEchoDeviceVersionAppendixK = 'K',
  uEchoDeviceVersionAppendixL = 'L',
  uEchoDeviceVersionAppendixM = 'M',
  uEchoDeviceVersionAppendixN = 'N',
  uEchoDeviceVersionUnknown = 0,
  uEchoDeviceVersionAppendixDefault = uEchoDeviceVersionAppendixN,
};

typedef enum {
  uEchoDeviceOperatingStatus = 0x80,
  uEchoDeviceInstallationLocation = 0x81,
  uEchoDeviceStandardVersion = 0x82,
  uEchoDeviceIdentificationNumber = 0x83,
  uEchoDeviceMeasuredInstantaneousPowerConsumption = 0x84,
  uEchoDeviceMeasuredCumulativePowerConsumption = 0x85,
  uEchoDeviceManufacturerFaultCode = 0x86,
  uEchoDeviceCurrentLimitSetting = 0x87,
  uEchoDeviceFaultStatus = 0x88,
  uEchoDeviceFaultDescription = 0x89,
  uEchoDeviceManufacturerCode = uEchoObjectManufacturerCode,
  uEchoDeviceBusinessFacilityCode = 0x8B,
  uEchoDeviceProductCode = 0x8C,
  uEchoDeviceProductionNumber = 0x8D,
  uEchoDeviceProductionDate = 0x8E,
  uEchoDevicePowerSavingOperationSetting = 0x8F,
  uEchoDeviceRemoteControlSetting = 0x93,
  uEchoDeviceCurrentTimeSetting = 0x97,
  uEchoDeviceCurrentDateSetting = 0x98,
  uEchoDevicePowerLimitSetting = 0x99,
  uEchoDeviceCumulativeOperatingTime = 0x9A,
  uEchoDeviceAnnoPropertyMap = uEchoObjectAnnoPropertyMap,
  uEchoDeviceSetPropertyMap = uEchoObjectSetPropertyMap,
  uEchoDeviceGetPropertyMap = uEchoObjectGetPropertyMap,
} uEchoDeviceEPC;

typedef enum {
  uEchoDeviceOperatingStatusSize = 1,
  uEchoDeviceInstallationLocationSize = 1,
  uEchoDeviceStandardVersionSize = 4,
  uEchoDeviceIdentificationNumberSize = 9,
  uEchoDeviceMeasuredInstantaneousPowerConsumptionSize = 2,
  uEchoDeviceMeasuredCumulativePowerConsumptionSize = 4,
  uEchoDeviceManufacturerFaultCodeSize = 255,
  uEchoDeviceCurrentLimitSettingSize = 1,
  uEchoDeviceFaultStatusSize = 1,
  uEchoDeviceFaultDescriptionSize = 2,
  uEchoDeviceManufacturerCodeSize = uEchoObjectManufacturerCodeLen,
  uEchoDeviceBusinessFacilityCodeSize = 3,
  uEchoDeviceProductCodeSize = 12,
  uEchoDeviceProductionNumberSize = 12,
  uEchoDeviceProductionDateSize = 4,
  uEchoDevicePowerSavingOperationSettingSize = 1,
  uEchoDeviceRemoteControlSettingSize = 1,
  uEchoDeviceCurrentTimeSettingSize = 2,
  uEchoDeviceCurrentDateSettingSize = 4,
  uEchoDevicePowerLimitSettingSize = 2,
  uEchoDeviceCumulativeOperatingTimeSize = 5,
  uEchoDeviceAnnoPropertyMapSize = uEchoObjectAnnoPropertyMapMaxLen,
  uEchoDeviceSetPropertyMapSize = uEchoObjectSetPropertyMapMaxLen,
  uEchoDeviceGetPropertyMapSize = uEchoObjectGetPropertyMapMaxLen,
} uEchoDevicenEPCSize;

enum {
  uEchoDeviceOperatingStatusOn = 0x30,
  uEchoDeviceOperatingStatusOff = 0x31,
  uEchoDeviceFaultOccurred = 0x41,
  uEchoDeviceNoFaultOccurred = 0x42,
  uEchoDeviceInstallationLocationUnknown = 0x00,
};

bool uecho_device_addmandatoryproperties(uEchoObject* obj);

bool uecho_device_setoperatingstatus(uEchoObject* obj, bool stats);
bool uecho_device_setinstallationlocation(uEchoObject* obj, byte location);
/* Release byte of four-byte device superclass EPC 0x82, not a node-profile version. */
char uecho_decode_device_standard_release(const byte* data, size_t size);
bool uecho_device_setstandardversion(uEchoObject* obj, char ver);
bool uecho_device_setfaultstatus(uEchoObject* obj, bool stats);
bool uecho_device_setmanufacturercode(uEchoObject* obj, uEchoManufactureCode code);

bool uecho_device_isoperatingstatus(uEchoObject* obj);
byte uecho_device_getinstallationlocation(uEchoObject* obj);
char uecho_device_getstandardversion(uEchoObject* obj);
/**
 * Decode a device object's Standard Version Information (EPC 0x82) EDT.
 *
 * The device class group and four-byte 00 00 ASCII-letter revision form
 * are validated. Node Profile version data is not an Appendix release.
 * Both output pointers are required and remain unchanged on failure.
 */
bool uecho_device_decode_standard_version(byte groupCode, const byte* edt, size_t edtSize, char* release, byte* revision);
bool uecho_device_isfaultstatus(uEchoObject* obj);
uEchoManufactureCode uecho_device_getmanufacturercode(uEchoObject* obj);

#ifdef __cplusplus
} /* extern C */
#endif

#endif /* _UECHO_NODE_H_ */
