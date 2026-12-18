/******************************************************************
 *
 * uEcho for ObjC
 *
 * Copyright (C) The uecho Authors 2015
 *
 * This is licensed under BSD-style license, see file COPYING.
 *
 ******************************************************************/

#import "CGEchoCapabilities.h"
#import "CGEchoError.h"
#import "Private/CGEchoInternal.h"

@implementation CGEchoPropertyMap

- (instancetype)initWithMapEPC:(CGEchoEPC)mapEPC state:(CGEchoCapabilityState)state properties:(NSIndexSet*)properties rawData:(NSData*)rawData error:(NSError*)error
{
  if ((self = [super init]) == nil)
    return nil;
  _mapEPC = mapEPC;
  _state = state;
  _properties = [properties copy];
  _rawData = [rawData copy];
  _error = error;
  return self;
}

+ (instancetype)unknownMapWithEPC:(CGEchoEPC)mapEPC
{
  return [[self alloc] initWithMapEPC:mapEPC state:CGEchoCapabilityStateUnknown properties:nil rawData:nil error:nil];
}

+ (instancetype)mapWithEPC:(CGEchoEPC)mapEPC rawData:(NSData*)rawData
{
  NSError* error = nil;
  NSIndexSet* props = [self decodePropertyMapData:rawData error:&error];
  if (!props)
    return [[self alloc] initWithMapEPC:mapEPC state:CGEchoCapabilityStateFailed properties:nil rawData:rawData error:error];
  return [[self alloc] initWithMapEPC:mapEPC state:CGEchoCapabilityStateAvailable properties:props rawData:rawData error:nil];
}

+ (instancetype)failedMapWithEPC:(CGEchoEPC)mapEPC error:(NSError*)error rawData:(NSData*)rawData
{
  return [[self alloc] initWithMapEPC:mapEPC state:CGEchoCapabilityStateFailed properties:nil rawData:rawData error:error];
}

- (id)copyWithZone:(NSZone*)zone
{
  return self;
}

- (BOOL)containsProperty:(CGEchoEPC)epc
{
  return self.state == CGEchoCapabilityStateAvailable && [self.properties containsIndex:epc];
}

static NSError* CGEchoMapError(NSString* reason)
{
  return CGEchoMakeError(CGEchoErrorMalformedResponse, [NSString stringWithFormat:@"Invalid property map: %@", reason], nil);
}

+ (NSIndexSet*)decodePropertyMapData:(NSData*)data error:(NSError**)error
{
  NSError* failure = nil;
  NSMutableIndexSet* props = [NSMutableIndexSet indexSet];
  const uint8_t* bytes = data.bytes;
  NSUInteger length = data.length;

  if (length < 1) {
    failure = CGEchoMapError(@"empty EDT");
  }
  else {
    NSUInteger count = bytes[0];
    if (128 < count) {
      failure = CGEchoMapError(@"declared count exceeds 128");
    }
    else if (count < 16) {
      if (length != 1 + count) {
        failure = CGEchoMapError(@"format 1 length does not match the declared count");
      }
      else {
        for (NSUInteger n = 1; n < length; n++) {
          uint8_t epc = bytes[n];
          if (epc < 0x80) {
            failure = CGEchoMapError(@"EPC below 0x80");
            break;
          }
          if ([props containsIndex:epc]) {
            failure = CGEchoMapError(@"duplicate EPC");
            break;
          }
          [props addIndex:epc];
        }
      }
    }
    else {
      if (length != 17) {
        failure = CGEchoMapError(@"format 2 must be 17 bytes");
      }
      else {
        // Byte n (1..16) bit b (0..7) represents EPC 0x80 + (n - 1) + 0x10 * b.
        for (NSUInteger n = 1; n <= 16; n++) {
          for (NSUInteger b = 0; b < 8; b++) {
            if (bytes[n] & (1u << b))
              [props addIndex:0x80 + (n - 1) + 0x10 * b];
          }
        }
        if (props.count != count)
          failure = CGEchoMapError(@"format 2 bitmap does not match the declared count");
      }
    }
  }

  if (failure) {
    if (error)
      *error = failure;
    return nil;
  }
  return props;
}

- (NSString*)description
{
  static NSString* const states[] = { @"unknown", @"available", @"failed" };
  return [NSString stringWithFormat:@"<CGEchoPropertyMap 0x%02X %@ %lu>", self.mapEPC, states[self.state], (unsigned long)self.properties.count];
}

@end

@implementation CGEchoCapabilities

- (instancetype)initWithReadable:(CGEchoPropertyMap*)readable writable:(CGEchoPropertyMap*)writable notifiable:(CGEchoPropertyMap*)notifiable
{
  if ((self = [super init]) == nil)
    return nil;
  _readable = readable;
  _writable = writable;
  _notifiable = notifiable;
  return self;
}

+ (instancetype)unknownCapabilities
{
  return [[self alloc] initWithReadable:[CGEchoPropertyMap unknownMapWithEPC:CGEchoEPCGetPropertyMap]
                               writable:[CGEchoPropertyMap unknownMapWithEPC:CGEchoEPCSetPropertyMap]
                             notifiable:[CGEchoPropertyMap unknownMapWithEPC:CGEchoEPCAnnouncePropertyMap]];
}

- (id)copyWithZone:(NSZone*)zone
{
  return self;
}

@end

#import <uecho/std/_standard.h>

static NSString* CGEchoMetadataLanguage(NSString* language)
{
  NSString* code = [[[language stringByReplacingOccurrencesOfString:@"_" withString:@"-"] componentsSeparatedByString:@"-"] firstObject].lowercaseString;
  return ([code isEqualToString:@"en"] || [code isEqualToString:@"ja"]) ? code : nil;
}

static NSDictionary* CGEchoStateDeclaration(NSDictionary* schema, NSDictionary* definitions, uint32_t code, NSUInteger budget)
{
  if (!budget || ![schema isKindOfClass:NSDictionary.class])
    return nil;
  NSString* ref = schema[@"$ref"];
  if ([ref isKindOfClass:NSString.class] && schema.count == 1 && [ref hasPrefix:@"#/definitions/"]) {
    NSString* key = [ref substringFromIndex:[@"#/definitions/" length]];
    key = [[key stringByReplacingOccurrencesOfString:@"~1" withString:@"/"] stringByReplacingOccurrencesOfString:@"~0" withString:@"~"];
    return CGEchoStateDeclaration(definitions[key], definitions, code, budget - 1);
  }
  if ([schema[@"type"] isEqual:@"state"]) {
    for (NSDictionary* member in schema[@"enum"]) {
      NSString* edt = member[@"edt"];
      unsigned int nativeCode = 0;
      if ([edt isKindOfClass:NSString.class]) {
        NSScanner* scan = [NSScanner scannerWithString:edt];
        if ([scan scanHexInt:&nativeCode] && scan.isAtEnd && nativeCode == code)
          return member;
      }
    }
  }
  for (NSDictionary* alternative in schema[@"oneOf"]) {
    NSDictionary* member = CGEchoStateDeclaration(alternative, definitions, code, budget - 1);
    if (member)
      return member;
  }
  return nil;
}

@interface CGEchoStandardProperty ()
@property (nonatomic, copy, nullable) NSString* japaneseName;
- (instancetype)initWithDefinition:(const uEchoStdProperty*)definition group:(uint8_t)group classCode:(uint8_t)classCode;
@end

#if defined(UECHO_DATABASE_VALUE_METADATA) && UECHO_DATABASE_VALUE_METADATA
#if defined(UECHO_DATABASE_CODEC_METADATA) && UECHO_DATABASE_CODEC_METADATA
// The generator already validated the executable codec. Follow the same narrow
// local-ref rules here only to recover which numeric bounds the MRA authored.
static NSDictionary* CGEchoDeclaredNumber(NSDictionary* schema, NSDictionary* definitions, NSUInteger budget)
{
  if (budget == 0 || ![schema isKindOfClass:NSDictionary.class])
    return nil;
  NSString* reference = schema[@"$ref"];
  if ([reference isKindOfClass:NSString.class] && schema.count == 1 && [reference hasPrefix:@"#/definitions/"]) {
    NSString* key = [reference substringFromIndex:[@"#/definitions/" length]];
    key = [[key stringByReplacingOccurrencesOfString:@"~1" withString:@"/"] stringByReplacingOccurrencesOfString:@"~0" withString:@"~"];
    return CGEchoDeclaredNumber(definitions[key], definitions, budget - 1);
  }
  if ([schema[@"type"] isEqual:@"number"])
    return schema;
  NSArray* alternatives = schema[@"oneOf"];
  if (![alternatives isKindOfClass:NSArray.class])
    return nil;
  NSDictionary* result = nil;
  for (NSDictionary* alternative in alternatives) {
    NSDictionary* candidate = CGEchoDeclaredNumber(alternative, definitions, budget - 1);
    if (candidate) {
      if (result)
        return nil;
      result = candidate;
    }
  }
  return result;
}
#endif

static NSDictionary* CGEchoNormalizedValueSchema(NSDictionary* schema, const uEchoStdProperty* definition, uint8_t group, uint8_t classCode)
{
  NSMutableDictionary* result = [@{
    @"status" : @"unsupported",
    @"kind" : @"unknown",
    @"declaringClass" : @(((uint16_t)group << 8) | classCode),
    @"provenance" : [CGEchoStandardClass sourceDescription]
  } mutableCopy];
#if defined(UECHO_DATABASE_CODEC_METADATA) && UECHO_DATABASE_CODEC_METADATA
  const uEchoValueConstraint* codec = definition->valueConstraint;
  if (codec) {
    result[@"status"] = @"supported";
    result[@"kind"] = codec->hasNumber ? (codec->stateCount ? @"numberWithStates" : @"number") : @"state";
    result[@"size"] = @(codec->size);
    NSMutableArray* states = [NSMutableArray arrayWithCapacity:codec->stateCount];
    for (size_t i = 0; i < codec->stateCount; i++) {
      const uEchoValueStateEntry* state = &codec->states[i];
      [states addObject:@{@"code" : @(state->code),
        @"name" : @(state->name),
        @"readOnly" : @(state->readOnly)}];
    }
    result[@"states"] = [states copy];
    if (codec->hasNumber) {
      result[@"signed"] = @(codec->isSigned);
      result[@"scale"] = @(codec->multiple);
      result[@"wireMinimum"] = @(codec->minimum);
      result[@"wireMaximum"] = @(codec->maximum);
      if (codec->unit)
        result[@"unit"] = @(codec->unit);
      NSDictionary* declared = CGEchoDeclaredNumber(schema, [CGEchoStandardClass valueDefinitions], 32);
      for (NSString* key in @[ @"minimum", @"maximum", @"format" ]) {
        if (declared[key])
          result[key] = declared[key];
      }
    }
    return [result copy];
  }
#endif
  NSString* type = schema[@"type"];
  if ([type isKindOfClass:NSString.class])
    result[@"kind"] = type;
  else if (schema[@"oneOf"])
    result[@"kind"] = @"oneOf";
  else if (schema[@"$ref"])
    result[@"kind"] = @"reference";
#if defined(UECHO_DATABASE_CODEC_METADATA) && UECHO_DATABASE_CODEC_METADATA
  result[@"reason"] = ([type isEqual:@"object"] || [type isEqual:@"array"]) ? @"structuredValue" : @"unsupportedByScalarCodec";
#else
  result[@"reason"] = @"codecMetadataDisabled";
#endif
  return [result copy];
}
#endif

_Static_assert((int)CGEchoStandardAccessRead == (int)uEchoPropertyAttrRead, "access flag drift");
_Static_assert((int)CGEchoStandardAccessWrite == (int)uEchoPropertyAttrWrite, "access flag drift");
_Static_assert((int)CGEchoStandardAccessNotify == (int)uEchoPropertyAttrAnno, "access flag drift");
_Static_assert((int)CGEchoStandardAccessReadRequired == (int)uEchoPropertyAttrReadRequired, "access flag drift");
_Static_assert((int)CGEchoStandardAccessWriteRequired == (int)uEchoPropertyAttrWriteRequired, "access flag drift");
_Static_assert((int)CGEchoStandardAccessNotifyRequired == (int)uEchoPropertyAttrAnnoRequired, "access flag drift");

@implementation CGEchoStandardProperty

- (CGEchoStandardAccess)standardAccess
{
  return (CGEchoStandardAccess)self.standardAttributes;
}

- (BOOL)declaresReadAccess
{
  return (self.standardAccess & (CGEchoStandardAccessRead | CGEchoStandardAccessReadRequired)) != 0;
}

- (BOOL)declaresWriteAccess
{
  return (self.standardAccess & (CGEchoStandardAccessWrite | CGEchoStandardAccessWriteRequired)) != 0;
}

- (BOOL)declaresNotifyAccess
{
  return (self.standardAccess & (CGEchoStandardAccessNotify | CGEchoStandardAccessNotifyRequired)) != 0;
}
- (NSString*)localizedNameForLanguage:(NSString*)language
{
  NSString* code = CGEchoMetadataLanguage(language);
  if ([code isEqualToString:@"en"])
    return self.name;
  return [code isEqualToString:@"ja"] ? self.japaneseName : nil;
}
- (instancetype)initWithDefinition:(const uEchoStdProperty*)definition group:(uint8_t)group classCode:(uint8_t)classCode
{
  if ((self = [super init]) == nil)
    return nil;
  _epc = definition->code;
  _name = [[NSString alloc] initWithUTF8String:definition->name];
#if defined(UECHO_DATABASE_VALUE_METADATA) && UECHO_DATABASE_VALUE_METADATA
  _japaneseName = definition->nameJa ? @(definition->nameJa) : nil;
  _shortName = definition->shortName ? @(definition->shortName) : nil;
#endif
  _standardAttributes = definition->attr;
#if defined(UECHO_DATABASE_VALUE_METADATA) && UECHO_DATABASE_VALUE_METADATA
  if (definition->valueSchema) {
    NSData* data = [[NSString stringWithUTF8String:definition->valueSchema] dataUsingEncoding:NSUTF8StringEncoding];
    id schema = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    if ([schema isKindOfClass:NSDictionary.class]) {
      _valueSchema = schema;
      _normalizedValueSchema = CGEchoNormalizedValueSchema(schema, definition, group, classCode);
    }
  }
#endif
  return self;
}
- (NSString*)localizedStateDescriptionForCode:(uint32_t)code language:(NSString*)language
{
  NSString* key = CGEchoMetadataLanguage(language);
  if (!key)
    return nil;
  for (NSDictionary* state in self.normalizedValueSchema[@"states"]) {
    if ([state[@"code"] unsignedIntValue] != code)
      continue;
    NSDictionary* declaration = CGEchoStateDeclaration(self.valueSchema, [CGEchoStandardClass valueDefinitions], code, 32);
    NSString* text = declaration[@"descriptions"][key];
    if ([declaration[@"name"] isEqual:state[@"name"]] && [text isKindOfClass:NSString.class])
      return text;
  }
  return nil;
}
- (BOOL)hasValueMetadata
{
  return self.valueSchema != nil;
}
- (id)copyWithZone:(NSZone*)zone
{
  return self;
}
@end

@interface CGEchoStandardClass ()
@property (nonatomic, copy, nullable) NSString* japaneseName;
- (instancetype)initWithDefinition:(const uEchoStdObject*)definition;
@end

@implementation CGEchoStandardClass
- (NSString*)localizedNameForLanguage:(NSString*)language
{
  NSString* code = CGEchoMetadataLanguage(language);
  if ([code isEqualToString:@"en"])
    return self.name;
  return [code isEqualToString:@"ja"] ? self.japaneseName : nil;
}
+ (instancetype)classWithGroupCode:(uint8_t)groupCode classCode:(uint8_t)classCode
{
  const uEchoStdObject* definition = uecho_std_getobject(groupCode, classCode);
  return definition ? [[self alloc] initWithDefinition:definition] : nil;
}
- (instancetype)initWithDefinition:(const uEchoStdObject*)definition
{
  if ((self = [super init]) == nil)
    return nil;
  _groupCode = definition->grpCode;
  _classCode = definition->clsCode;
  _name = [[NSString alloc] initWithUTF8String:definition->name];
#if defined(UECHO_DATABASE_VALUE_METADATA) && UECHO_DATABASE_VALUE_METADATA
  _japaneseName = definition->nameJa ? @(definition->nameJa) : nil;
  _shortName = definition->shortName ? @(definition->shortName) : nil;
#endif
  NSMutableDictionary* properties = [NSMutableDictionary dictionary];
  // MRA guidebook section 3.3: device definitions override superclass metadata.
  // Node profiles have their own definitions. This does not alter C device defaults.
  const uEchoStdObject* superclass = definition->grpCode == 0x0E ? NULL : uecho_std_getobject(0, 0);
  const uEchoStdObject* sources[] = { definition, superclass };
  for (NSUInteger source = 0; source < 2; source++) {
    const uEchoStdObject* object = sources[source];
    if (!object)
      continue;
    for (size_t index = 0; index < object->propCnt; index++) {
      NSNumber* key = @(object->props[index].code);
      if (!properties[key])
        properties[key] = [[CGEchoStandardProperty alloc] initWithDefinition:&object->props[index] group:object->grpCode classCode:object->clsCode];
    }
  }
  _properties = [properties copy];
  return self;
}
- (NSDictionary*)readableDefinitionsForMap:(CGEchoPropertyMap*)map
{
  NSMutableDictionary* result = [NSMutableDictionary dictionary];
  if (map.mapEPC != CGEchoEPCGetPropertyMap || map.state != CGEchoCapabilityStateAvailable)
    return [result copy];
  for (NSNumber* key in self.properties) {
    CGEchoStandardProperty* property = self.properties[key];
    if (property.declaresReadAccess && [map containsProperty:property.epc])
      result[key] = property;
  }
  return [result copy];
}
+ (NSString*)sourceDescription
{
  return [NSString stringWithFormat:@"Compiled uEcho C tables generated from %s; MRA is reference data, not certification. See source reconciliation and schema limitations in doc/objc.md.", uecho_std_source_version];
}
+ (NSDictionary*)valueDefinitions
{
  static NSDictionary* definitions;
  static dispatch_once_t once;
  dispatch_once(&once, ^{
      if (uecho_std_value_definitions) {
        NSData* data = [[NSString stringWithUTF8String:uecho_std_value_definitions] dataUsingEncoding:NSUTF8StringEncoding];
        id value = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
        if ([value isKindOfClass:NSDictionary.class])
          definitions = value;
      }
  });
  return definitions;
}
+ (BOOL)hasFullDatabase
{
  return uecho_std_objectcount > 2;
}
- (id)copyWithZone:(NSZone*)zone
{
  return self;
}
@end
