/******************************************************************
 *
 * uEcho for ObjC
 *
 * Copyright (C) The uecho Authors 2015
 *
 * This is licensed under BSD-style license, see file COPYING.
 *
 ******************************************************************/

#import <CGEcho/CGEcho.h>
#import <XCTest/XCTest.h>
#import <uecho/property.h>

#import "CGEchoFrame.h"
#import "CGEchoInternal.h"

@interface CGEchoPropertyMapTests : XCTestCase
@end

static NSData* Bytes(NSArray<NSNumber*>* values)
{
  NSMutableData* data = [NSMutableData data];
  for (NSNumber* v in values) {
    uint8_t b = v.unsignedCharValue;
    [data appendBytes:&b length:1];
  }
  return data;
}

static NSData* Format2(NSIndexSet* epcs)
{
  NSMutableData* data = [NSMutableData dataWithLength:17];
  uint8_t* b = data.mutableBytes;
  b[0] = (uint8_t)epcs.count;
  for (NSUInteger epc = epcs.firstIndex; epc != NSNotFound; epc = [epcs indexGreaterThanIndex:epc]) {
    NSUInteger offset = epc - 0x80;
    b[1 + (offset & 0x0F)] |= (uint8_t)(1u << (offset >> 4));
  }
  return data;
}

@implementation CGEchoPropertyMapTests
- (void)testStandardMetadataOwnershipInheritanceAndIntersection
{
  XCTAssertNil([CGEchoStandardClass classWithGroupCode:0xFF classCode:0xFF]);
  CGEchoStandardClass* profile = [CGEchoStandardClass classWithGroupCode:0x0E classCode:0xF0];
  XCTAssertNotNil(profile);
  XCTAssertNil(profile.properties[@0x81]);
  XCTAssertNotNil(profile.properties[@0x80]);
  CGEchoStandardClass* appliance = [CGEchoStandardClass classWithGroupCode:0x01 classCode:0x30];
  if (![CGEchoStandardClass hasFullDatabase]) {
    XCTAssertNil(appliance);
    return;
  }
  XCTAssertNotNil(appliance);
  XCTAssertEqualObjects(appliance.properties[@0x80].name, @"Operation status");
#if defined(UECHO_DATABASE_VALUE_METADATA) && UECHO_DATABASE_VALUE_METADATA
  CGEchoStandardProperty* status = appliance.properties[@0x80];
  XCTAssertTrue(status.hasValueMetadata);
  XCTAssertTrue(status.standardAttributes & uEchoPropertyAttrWriteRequired);
  NSArray* alternatives = appliance.properties[@0xB3].valueSchema[@"oneOf"];
  XCTAssertEqualObjects(alternatives[0][@"$ref"], @"#/definitions/number_0-50Celsius");
  NSDictionary* number = [CGEchoStandardClass valueDefinitions][@"number_0-50Celsius"];
  XCTAssertEqualObjects(number[@"minimum"], @0);
  XCTAssertEqualObjects(number[@"maximum"], @50);
  XCTAssertEqualObjects(status.valueSchema[@"$ref"], @"#/definitions/state_ON-OFF_3031");
  NSDictionary* definition = [CGEchoStandardClass valueDefinitions][@"state_ON-OFF_3031"];
  XCTAssertEqualObjects(definition[@"type"], @"state");
  XCTAssertEqualObjects(definition[@"enum"][0][@"edt"], @"0x30");
  XCTAssertFalse([definition[@"enum"] isKindOfClass:NSMutableArray.class]);
  XCTAssertFalse([status.valueSchema isKindOfClass:NSMutableDictionary.class]);
  XCTAssertFalse([[CGEchoStandardClass valueDefinitions] isKindOfClass:NSMutableDictionary.class]);
#else
  XCTAssertFalse(appliance.properties[@0x80].hasValueMetadata);
  XCTAssertNil(appliance.properties[@0x80].valueSchema);
#endif
  XCTAssertTrue([appliance copy] == appliance);
  XCTAssertTrue([appliance.properties[@0x80] copy] == appliance.properties[@0x80]);
  CGEchoPropertyMap* map = [CGEchoPropertyMap mapWithEPC:CGEchoEPCGetPropertyMap rawData:Bytes(@[ @2, @0x80, @0xFE ])];
  NSDictionary* intersection = [appliance readableDefinitionsForMap:map];
  XCTAssertEqual(intersection.count, 1u);
  XCTAssertNotNil(intersection[@0x80]);
  XCTAssertTrue([map containsProperty:0xFE]);
  XCTAssertEqual([appliance readableDefinitionsForMap:[CGEchoPropertyMap unknownMapWithEPC:CGEchoEPCGetPropertyMap]].count, 0u);
  XCTAssertEqual([appliance readableDefinitionsForMap:[CGEchoPropertyMap mapWithEPC:CGEchoEPCSetPropertyMap rawData:Bytes(@[ @1, @0x80 ])]].count, 0u);
  NSMutableDictionary* mutable = [appliance.properties mutableCopy];
  [mutable removeAllObjects];
  XCTAssertNotNil(appliance.properties[@0x80]);
}

- (void)testTypedProtocolMetadataDoesNotConflateAccessOrProfiles
{
  XCTAssertEqual(CGEchoEOJClassCode(0x0F2001), 0x0F20);
  XCTAssertEqual(CGEchoEOJInstanceCode(0x029101), 1);
  XCTAssertTrue(CGEchoEOJIsConcrete(0x029101));
  XCTAssertFalse(CGEchoEOJIsConcrete(0x029100));
  XCTAssertFalse(CGEchoEOJIsConcrete(0x01029101));
  XCTAssertEqualObjects(CGEchoDecodeManufacturerCode(Bytes(@[ @0x01, @0x02, @0x03 ])), @0x010203);
  XCTAssertNil(CGEchoDecodeManufacturerCode(Bytes(@[ @0x02, @0x03 ])));
  XCTAssertEqualObjects(CGEchoDecodeDeviceStandardRelease(Bytes(@[ @0, @0, @0x52, @0 ])), @"R");
  XCTAssertNil(CGEchoDecodeDeviceStandardRelease(Bytes(@[ @0, @0, @1, @0 ])));
  XCTAssertNil(CGEchoDecodeDeviceStandardRelease(Bytes(@[ @0, @0, @0x52 ])));
  CGEchoStandardClass* light = [CGEchoStandardClass classWithGroupCode:2 classCode:0x90];
  if (light) {
    CGEchoStandardProperty* power = light.properties[@(CGEchoEPCOperationStatus)];
    CGEchoStandardProperty* level = light.properties[@0xB0];
    XCTAssertTrue(power.declaresReadAccess);
    XCTAssertTrue(power.declaresWriteAccess);
    XCTAssertTrue(power.standardAccess & CGEchoStandardAccessWriteRequired);
    XCTAssertTrue(level.declaresWriteAccess);
    XCTAssertTrue(level.standardAccess & CGEchoStandardAccessWrite);
    XCTAssertFalse(level.standardAccess & CGEchoStandardAccessWriteRequired);
    CGEchoStandardProperty* maker = light.properties[@(CGEchoEPCManufacturerCode)];
    XCTAssertTrue(maker.declaresReadAccess);
    XCTAssertFalse(maker.declaresWriteAccess);
  }
}

- (void)testMRAItemNamesAndExactStateDescriptions
{
  CGEchoStandardClass* ac = [CGEchoStandardClass classWithGroupCode:1 classCode:0x30];
  if (![CGEchoStandardClass hasFullDatabase])
    return;
  XCTAssertEqualObjects([ac localizedNameForLanguage:@"en-US"], @"Home air conditioner");
  XCTAssertNil([ac localizedNameForLanguage:@"fr"]);
#if defined(UECHO_DATABASE_VALUE_METADATA) && UECHO_DATABASE_VALUE_METADATA
  CGEchoStandardProperty* power = ac.properties[@0x80];
  XCTAssertEqualObjects([ac localizedNameForLanguage:@"ja-JP"], @"家庭用エアコン");
  XCTAssertEqualObjects(power.shortName, @"operationStatus");
  XCTAssertEqualObjects([power localizedNameForLanguage:@"ja_JP"], @"動作状態");
  XCTAssertNil([power localizedStateDescriptionForCode:0xFE language:@"ja"]);
#if defined(UECHO_DATABASE_CODEC_METADATA) && UECHO_DATABASE_CODEC_METADATA
  XCTAssertNotNil([power localizedStateDescriptionForCode:0x30 language:@"ja"]);
  CGEchoValue* decoded = [CGEchoValue decodeData:Bytes(@[ @0x30 ]) groupCode:1 classCode:0x30 epc:0x80 error:nil];
  XCTAssertNotNil(decoded.name);
  XCTAssertEqualObjects([CGEchoValue encodeState:decoded.name groupCode:1 classCode:0x30 epc:0x80 error:nil], Bytes(@[ @0x30 ]));
  XCTAssertNil([CGEchoValue encodeState:@"undefined" groupCode:1 classCode:0x30 epc:0xB3 error:nil]);
#endif
#endif
}

- (void)testNormalizedValueSchemasKeepAuthoredRangesAndUnsupportedShapes
{
  CGEchoStandardClass* ac = [CGEchoStandardClass classWithGroupCode:0x01 classCode:0x30];
  if (![CGEchoStandardClass hasFullDatabase])
    return;
  NSDictionary* temperature = ac.properties[@0xB3].normalizedValueSchema;
#if defined(UECHO_DATABASE_VALUE_METADATA) && UECHO_DATABASE_VALUE_METADATA
#if defined(UECHO_DATABASE_CODEC_METADATA) && UECHO_DATABASE_CODEC_METADATA
  XCTAssertEqualObjects(temperature[@"status"], @"supported");
  XCTAssertEqualObjects(temperature[@"kind"], @"numberWithStates");
  XCTAssertEqualObjects(temperature[@"declaringClass"], @0x0130);
  XCTAssertEqualObjects(temperature[@"provenance"], [CGEchoStandardClass sourceDescription]);
  XCTAssertEqualObjects(temperature[@"minimum"], @0);
  XCTAssertEqualObjects(temperature[@"maximum"], @50);
  XCTAssertEqualObjects(temperature[@"wireMaximum"], @50);
  XCTAssertEqualObjects(temperature[@"format"], @"uint8");
  XCTAssertEqualObjects(temperature[@"scale"], @1);
  XCTAssertEqualObjects(temperature[@"unit"], @"Celsius");
  XCTAssertNil(temperature[@"step"]);
  NSArray* states = temperature[@"states"];
  XCTAssertEqual(states.count, 1u);
  XCTAssertEqualObjects([states firstObject], (@{ @"code" : @0xFD, @"name" : @"undefined", @"readOnly" : @YES }));
  XCTAssertFalse([temperature isKindOfClass:NSMutableDictionary.class]);
  XCTAssertFalse([states isKindOfClass:NSMutableArray.class]);

  CGEchoStandardClass* light = [CGEchoStandardClass classWithGroupCode:0x02 classCode:0x90];
  NSDictionary* brightness = light.properties[@0xB0].normalizedValueSchema;
  XCTAssertEqualObjects(brightness[@"maximum"], @100);
  XCTAssertEqualObjects(brightness[@"unit"], @"%");
  XCTAssertEqualObjects(light.properties[@0xC0].normalizedValueSchema[@"reason"], @"structuredValue");
  XCTAssertNotNil(light.properties[@0xC0].valueSchema[@"properties"]);
  XCTAssertEqualObjects(ac.properties[@0xA0].normalizedValueSchema[@"status"], @"unsupported");
  CGEchoStandardClass* meter = [CGEchoStandardClass classWithGroupCode:0x02 classCode:0x88];
  XCTAssertEqualObjects(meter.properties[@0xE0].normalizedValueSchema[@"status"], @"unsupported");
  XCTAssertNotNil(meter.properties[@0xE0].valueSchema[@"oneOf"]);
#else
  XCTAssertEqualObjects(temperature[@"reason"], @"codecMetadataDisabled");
#endif
#else
  XCTAssertNil(temperature);
#endif
}

- (void)testEssentialProfileValueMetadataMatchesBuildMode
{
  CGEchoStandardProperty* property = [CGEchoStandardClass classWithGroupCode:0x0E classCode:0xF0].properties[@0x80];
#if defined(UECHO_DATABASE_VALUE_METADATA) && UECHO_DATABASE_VALUE_METADATA
  XCTAssertTrue(property.hasValueMetadata);
  XCTAssertNotNil([CGEchoStandardClass valueDefinitions]);
#else
  XCTAssertFalse(property.hasValueMetadata);
  XCTAssertNil([CGEchoStandardClass valueDefinitions]);
#endif
}

- (void)testFormat1EmptyIsValid
{
  NSError* error = nil;
  NSIndexSet* set = [CGEchoPropertyMap decodePropertyMapData:Bytes(@[ @0 ]) error:&error];
  XCTAssertNotNil(set);
  XCTAssertEqual(set.count, 0u);
  XCTAssertNil(error);
}

- (void)testFormat1List
{
  NSIndexSet* set = [CGEchoPropertyMap decodePropertyMapData:Bytes(@[ @3, @0x80, @0x81, @0xFF ]) error:NULL];
  XCTAssertEqual(set.count, 3u);
  XCTAssertTrue([set containsIndex:0xFF]);
}

- (void)testFormat1FifteenEntries
{
  NSMutableArray* values = [NSMutableArray arrayWithObject:@15];
  for (int n = 0; n < 15; n++)
    [values addObject:@(0x80 + n)];
  XCTAssertEqual([CGEchoPropertyMap decodePropertyMapData:Bytes(values) error:NULL].count, 15u);
}

- (void)testFormat1Rejected
{
  NSError* error = nil;
  XCTAssertNil([CGEchoPropertyMap decodePropertyMapData:Bytes(@[ @2, @0x80 ]) error:&error], @"count mismatch");
  XCTAssertEqual(error.code, CGEchoErrorMalformedResponse);
  XCTAssertNil([CGEchoPropertyMap decodePropertyMapData:Bytes(@[ @1, @0x7F ]) error:NULL], @"EPC below 0x80");
  XCTAssertNil([CGEchoPropertyMap decodePropertyMapData:Bytes(@[ @2, @0x80, @0x80 ]) error:NULL], @"duplicate");
  XCTAssertNil([CGEchoPropertyMap decodePropertyMapData:[NSData data] error:NULL], @"empty");
}

- (void)testFormat2SixteenEntries
{
  NSIndexSet* epcs = [NSIndexSet indexSetWithIndexesInRange:NSMakeRange(0x80, 16)];
  XCTAssertEqualObjects([CGEchoPropertyMap decodePropertyMapData:Format2(epcs) error:NULL], epcs);
}

- (void)testFormat2HighEPCs
{
  // 0xC0-0xFF are carried by the upper four bits; the C helper masks them off.
  NSMutableIndexSet* epcs = [NSMutableIndexSet indexSetWithIndexesInRange:NSMakeRange(0x80, 14)];
  [epcs addIndex:0xC0];
  [epcs addIndex:0xFF];
  NSIndexSet* decoded = [CGEchoPropertyMap decodePropertyMapData:Format2(epcs) error:NULL];
  XCTAssertEqualObjects(decoded, epcs);
  XCTAssertTrue([decoded containsIndex:0xC0]);
  XCTAssertTrue([decoded containsIndex:0xFF]);
}

- (void)testFormat2AllEntries
{
  NSIndexSet* epcs = [NSIndexSet indexSetWithIndexesInRange:NSMakeRange(0x80, 128)];
  XCTAssertEqual([CGEchoPropertyMap decodePropertyMapData:Format2(epcs) error:NULL].count, 128u);
}

- (void)testFormat2Rejected
{
  NSIndexSet* epcs = [NSIndexSet indexSetWithIndexesInRange:NSMakeRange(0x80, 16)];
  NSMutableData* shortMap = [Format2(epcs) mutableCopy];
  shortMap.length = 16;
  XCTAssertNil([CGEchoPropertyMap decodePropertyMapData:shortMap error:NULL], @"length");
  NSMutableData* wrongCount = [Format2(epcs) mutableCopy];
  ((uint8_t*)wrongCount.mutableBytes)[0] = 17;
  XCTAssertNil([CGEchoPropertyMap decodePropertyMapData:wrongCount error:NULL], @"count mismatch");
  NSMutableData* tooMany = [Format2(epcs) mutableCopy];
  ((uint8_t*)tooMany.mutableBytes)[0] = 200;
  XCTAssertNil([CGEchoPropertyMap decodePropertyMapData:tooMany error:NULL], @"count above 128");
}

#pragma mark Frames

- (void)testFrameRoundTrip
{
  uint8_t on = 0x30;
  CGEchoFrame* frame = [CGEchoFrame frameWithTID:0x1234 SEOJ:0x05FF01 DEOJ:0x013001 ESV:CGEchoESVSetC properties:@[ [CGEchoFrameProperty propertyWithEPC:0x80 data:[NSData dataWithBytes:&on length:1]] ]];
  const uint8_t expected[] = { 0x10, 0x81, 0x12, 0x34, 0x05, 0xFF, 0x01, 0x01, 0x30, 0x01, 0x61, 0x01, 0x80, 0x01, 0x30 };
  XCTAssertEqualObjects(frame.rawData, [NSData dataWithBytes:expected length:sizeof(expected)]);

  CGEchoFrame* parsed = [CGEchoFrame frameWithData:frame.rawData address:@"192.0.2.1"];
  XCTAssertEqual(parsed.TID, 0x1234);
  XCTAssertEqual(parsed.SEOJ, 0x05FF01u);
  XCTAssertEqual(parsed.DEOJ, 0x013001u);
  XCTAssertEqual(parsed.ESV, CGEchoESVSetC);
  XCTAssertEqual(parsed.properties.count, 1u);
  XCTAssertEqualObjects(parsed.address, @"192.0.2.1");
}

- (void)testFrameRejectsMalformed
{
  const uint8_t truncated[] = { 0x10, 0x81, 0x00, 0x01, 0x05, 0xFF, 0x01, 0x01, 0x30, 0x01, 0x72, 0x01, 0x80, 0x02, 0x30 };
  XCTAssertNil([CGEchoFrame frameWithData:[NSData dataWithBytes:truncated length:sizeof(truncated)] address:nil]);
  const uint8_t trailing[] = { 0x10, 0x81, 0x00, 0x01, 0x05, 0xFF, 0x01, 0x01, 0x30, 0x01, 0x72, 0x01, 0x80, 0x01, 0x30, 0x00 };
  XCTAssertNil([CGEchoFrame frameWithData:[NSData dataWithBytes:trailing length:sizeof(trailing)] address:nil]);
  const uint8_t format2[] = { 0x10, 0x82, 0x00, 0x01, 0x05, 0xFF, 0x01, 0x01, 0x30, 0x01, 0x72, 0x00 };
  XCTAssertNil([CGEchoFrame frameWithData:[NSData dataWithBytes:format2 length:sizeof(format2)] address:nil]);
}

@end
