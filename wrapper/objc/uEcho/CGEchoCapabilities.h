/******************************************************************
 *
 * uEcho for ObjC
 *
 * Copyright (C) The uecho Authors 2015
 *
 * This is licensed under BSD-style license, see file COPYING.
 *
 ******************************************************************/

#import <Foundation/Foundation.h>

#import <CGEcho/CGEchoTypes.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, CGEchoCapabilityState) {
  /// The map has not been fetched in this session.
  CGEchoCapabilityStateUnknown = 0,
  /// The map was fetched and validated. `properties` may be empty (valid-empty).
  CGEchoCapabilityStateAvailable = 1,
  /// Fetching failed (SNA, timeout or malformed). See `error` and `rawData`.
  CGEchoCapabilityStateFailed = 2,
};

/// One property map (0x9D, 0x9E or 0x9F) of a remote object.
@interface CGEchoPropertyMap : NSObject <NSCopying>

- (instancetype)init NS_UNAVAILABLE;

@property (nonatomic, readonly) CGEchoEPC mapEPC;
@property (nonatomic, readonly) CGEchoCapabilityState state;
/// EPCs (0x80–0xFF) declared by the device. nil unless state is Available.
@property (nonatomic, readonly, copy, nullable) NSIndexSet* properties;
/// Raw EDT as received, kept for diagnosis even when decoding failed.
@property (nonatomic, readonly, copy, nullable) NSData* rawData;
@property (nonatomic, readonly, nullable) NSError* error;

/// YES only when state is Available and the EPC is listed.
- (BOOL)containsProperty:(CGEchoEPC)epc NS_SWIFT_NAME(contains(_:));

/// Decodes an ECHONET property map EDT (format 1: count < 16, format 2: 17-byte bitmap).
/// Validates length, declared count, range and duplicates. Returns nil and
/// a CGEchoErrorMalformedResponse error when the map is invalid.
+ (nullable NSIndexSet*)decodePropertyMapData:(NSData*)data error:(NSError* _Nullable* _Nullable)error;

@end

/// The three capability maps of a remote object.
@interface CGEchoCapabilities : NSObject <NSCopying>

- (instancetype)init NS_UNAVAILABLE;

/// Get property map (0x9F).
@property (nonatomic, readonly) CGEchoPropertyMap* readable;
/// Set property map (0x9E).
@property (nonatomic, readonly) CGEchoPropertyMap* writable;
/// Status change announcement property map (0x9D).
@property (nonatomic, readonly) CGEchoPropertyMap* notifiable;

@end

/// Separate optional/mandatory flags from the compiled standard. A flag is
/// not evidence that a remote device advertised or permits the operation.
typedef NS_OPTIONS(uint8_t, CGEchoStandardAccess) {
  CGEchoStandardAccessRead = 0x01,
  CGEchoStandardAccessWrite = 0x02,
  CGEchoStandardAccessNotify = 0x04,
  CGEchoStandardAccessReadRequired = 0x10,
  CGEchoStandardAccessWriteRequired = 0x20,
  CGEchoStandardAccessNotifyRequired = 0x40,
};

/// Immutable metadata copied from the compiled C standard tables, independent of a controller.
/// Attributes describe standard definitions; only remote property maps establish device support.
@interface CGEchoStandardProperty : NSObject <NSCopying>
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) CGEchoEPC epc;
@property (nonatomic, readonly, copy) NSString* name;
/// Exact MRA stable short name, where present; not a localized UI label.
@property (nonatomic, readonly, copy, nullable) NSString* shortName;
/// Supports English/Japanese language tags; nil when unavailable.
- (nullable NSString*)localizedNameForLanguage:(NSString*)language NS_SWIFT_NAME(localizedName(forLanguage:));
/// Raw uEchoPropertyAttr flags, including separate mandatory bits.
@property (nonatomic, readonly) uint8_t standardAttributes;
@property (nonatomic, readonly) CGEchoStandardAccess standardAccess;
/// True if either the optional or required standard bit is present.
@property (nonatomic, readonly) BOOL declaresReadAccess;
@property (nonatomic, readonly) BOOL declaresWriteAccess;
@property (nonatomic, readonly) BOOL declaresNotifyAccess;
/// YES when this build retains the original MRA data schema.
@property (nonatomic, readonly) BOOL hasValueMetadata;
/// Immutable original MRA schema; refs resolve via CGEchoStandardClass.valueDefinitions.
/// Type/size/enum/range/unit are present only where defined.
/// nil when disabled or absent. This is metadata, not a generic EDT decoder.
@property (nonatomic, readonly, copy, nullable) NSDictionary<NSString*, id>* valueSchema;
/// Immutable scalar profile from the compiled codec, with separately declared bounds.
/// Keys: status, kind, reason (unsupported only), declaringClass, provenance,
/// and for supported codecs: size, signed, format, scale, unit when supplied,
/// minimum/maximum when declared, wireMinimum/wireMaximum, and states.
/// No step is inferred. A profile never authorizes device writes.
@property (nonatomic, readonly, copy, nullable) NSDictionary<NSString*, id>* normalizedValueSchema;
/// Official prose for an exact, unambiguous native state, including read-only
/// special values. Not an operation token or an indication of writability.
- (nullable NSString*)localizedStateDescriptionForCode:(uint32_t)code language:(NSString*)language NS_SWIFT_NAME(localizedStateDescription(forCode:language:));
@end

@interface CGEchoStandardClass : NSObject <NSCopying>
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) uint8_t groupCode;
@property (nonatomic, readonly) uint8_t classCode;
@property (nonatomic, readonly, copy) NSString* name;
/// Exact MRA stable short name, where present; not a localized UI label.
@property (nonatomic, readonly, copy, nullable) NSString* shortName;
/// Supports English/Japanese language tags; nil when unavailable.
- (nullable NSString*)localizedNameForLanguage:(NSString*)language NS_SWIFT_NAME(localizedName(forLanguage:));
@property (nonatomic, readonly, copy) NSDictionary<NSNumber*, CGEchoStandardProperty*>* properties;
/// nil for an unknown or excluded class; never fabricates superclass-only device metadata.
+ (nullable instancetype)classWithGroupCode:(uint8_t)groupCode classCode:(uint8_t)classCode;
/// Standard-known, readable definitions intersected with a successfully fetched device Get map.
/// Unknown/vendor EPCs remain in the original map and are not discarded from device capabilities.
- (NSDictionary<NSNumber*, CGEchoStandardProperty*>*)readableDefinitionsForMap:(CGEchoPropertyMap*)map;
/// Provenance of the checked-in generated tables, not a conformance certification.
+ (NSString*)sourceDescription;
+ (BOOL)hasFullDatabase;
/// Shared immutable definitions for local #/definitions/name refs, or nil when disabled.
/// Schema siblings are preserved verbatim; this API does not guess merge/decoding rules.
+ (nullable NSDictionary<NSString*, id>*)valueDefinitions;
@end

NS_ASSUME_NONNULL_END
