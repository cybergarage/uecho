#import <CGEcho/CGEcho.h>
#import <XCTest/XCTest.h>

@interface CGEchoValueTests : XCTestCase
@end
@implementation CGEchoValueTests

- (void)testDeviceAppendixReleaseName
{
  const uint8_t releaseP2[] = { 0x00, 0x00, 0x50, 0x02 };
  const uint8_t releaseF[] = { 0x00, 0x00, 0x46, 0x00 };
  const uint8_t invalid[] = { 0x00, 0x01, 0x50, 0x02 };
  NSData* data = [NSData dataWithBytes:releaseP2 length:sizeof(releaseP2)];
  XCTAssertEqualObjects([CGEchoValue appendixReleaseNameForData:data groupCode:0x01], @"Release P rev.2");
  XCTAssertEqualObjects([CGEchoValue appendixReleaseNameForData:[NSData dataWithBytes:releaseF length:sizeof(releaseF)] groupCode:0x02], @"Release F");
  XCTAssertNil([CGEchoValue appendixReleaseNameForData:data groupCode:0x0E]);
  XCTAssertNil([CGEchoValue appendixReleaseNameForData:[NSData data] groupCode:0x01]);
  XCTAssertNil([CGEchoValue appendixReleaseNameForData:[NSData dataWithBytes:invalid length:sizeof(invalid)] groupCode:0x01]);
}
- (void)testScalarConversion
{
  for (uint8_t code = 0x40; code <= 0x45; code++) {
    NSData* data = [NSData dataWithBytes:&code length:1];
    CGEchoValue* value = [CGEchoValue decodeData:data groupCode:1 classCode:0x30 epc:0xB0 error:nil];
    XCTAssertEqual(value.status, CGEchoValueState);
    XCTAssertEqualObjects(value.rawData, data);
    if (code == 0x40)
      XCTAssertEqualObjects(value.name, @"other");
    XCTAssertEqualObjects([CGEchoValue encodeInteger:value.code kind:value.status groupCode:1 classCode:0x30 epc:0xB0 error:nil], data);
  }
  uint8_t sentinel = 0xFD;
  CGEchoValue* value = [CGEchoValue decodeData:[NSData dataWithBytes:&sentinel length:1] groupCode:1 classCode:0x30 epc:0xB3 error:nil];
  XCTAssertEqual(value.status, CGEchoValueSpecial);
  XCTAssertEqualObjects(value.name, @"undefined");
  XCTAssertEqualObjects(value.unit, @"Celsius");
  XCTAssertTrue(value.readOnly);
  value = [CGEchoValue decodeData:[NSData data] groupCode:1 classCode:0x30 epc:0xB3 error:nil];
  XCTAssertEqual(value.status, CGEchoValueInvalid);
  value = [CGEchoValue decodeData:[NSData data] groupCode:0xFF classCode:0xFF epc:0xFF error:nil];
  XCTAssertEqual(value.status, CGEchoValueUnsupported);
  NSError* error;
  XCTAssertNil([CGEchoValue encodeInteger:51 kind:CGEchoValueNumber groupCode:1 classCode:0x30 epc:0xB3 error:&error]);
  XCTAssertEqual(error.code, CGEchoErrorInvalidArgument);
}
@end
