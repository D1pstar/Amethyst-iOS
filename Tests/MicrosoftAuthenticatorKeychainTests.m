/**
 * Regression test for commit 4c088309:
 * "Fix #27: keychain load failed due to missing allowed classes"
 *
 * Bug: tokenDataOfProfile: used [NSKeyedUnarchiver unarchivedObjectOfClass:NSDictionary.class ...]
 *      which only whitelisted NSDictionary for secure unarchiving. The archived token data is an
 *      NSDictionary containing NSString values. With secure coding enabled, ALL classes in the
 *      object graph must be in the allowed set. Since NSString was not listed, unarchiving silently
 *      failed and returned nil — making it impossible to load saved account tokens from the keychain.
 *
 * Fix: Changed to [NSKeyedUnarchiver unarchivedObjectOfClasses:@[NSDictionary.class, NSString.class] ...]
 *      so that both the container (NSDictionary) and its values (NSString) are whitelisted.
 */

#import <XCTest/XCTest.h>
#import <Foundation/Foundation.h>

@interface MicrosoftAuthenticatorKeychainTests : XCTestCase
@end

@implementation MicrosoftAuthenticatorKeychainTests

/**
 * Helper that mirrors setAccessToken:refreshToken: — archives a token dictionary
 * with requiringSecureCoding:YES, exactly as the production code does.
 */
- (NSData *)archivedTokenDataWithAccessToken:(NSString *)accessToken
                                refreshToken:(NSString *)refreshToken {
    NSDictionary *tokenDict = @{
        @"accessToken": accessToken,
        @"refreshToken": refreshToken,
    };
    NSError *error = nil;
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:tokenDict
                                         requiringSecureCoding:YES
                                                         error:&error];
    XCTAssertNil(error, @"Archiving should succeed");
    XCTAssertNotNil(data, @"Archived data should not be nil");
    return data;
}

/**
 * Reproduces the bug: unarchivedObjectOfClass:NSDictionary.class fails to decode
 * an NSDictionary that contains NSString values when secure coding is required.
 */
- (void)testBuggyUnarchiveWithSingleClassFails {
    NSData *data = [self archivedTokenDataWithAccessToken:@"test-access-token"
                                            refreshToken:@"test-refresh-token"];

    NSError *error = nil;
    // This is the OLD (buggy) call — only NSDictionary is in the allowed set.
    // NSString values inside the dictionary are rejected by secure coding.
    NSDictionary *result = [NSKeyedUnarchiver unarchivedObjectOfClass:[NSDictionary class]
                                                             fromData:data
                                                                error:&error];

    // The old code silently returned nil because NSString was not whitelisted.
    XCTAssertNil(result,
                 @"unarchivedObjectOfClass:NSDictionary.class should fail for a dict with NSString values");
    XCTAssertNotNil(error,
                    @"An error should be reported when NSString is not in the allowed classes");
}

/**
 * Verifies the fix: unarchivedObjectOfClasses: with both NSDictionary and NSString
 * correctly decodes the token data.
 */
- (void)testFixedUnarchiveWithAllowedClassesSucceeds {
    NSString *expectedAccess = @"my-access-token";
    NSString *expectedRefresh = @"my-refresh-token";

    NSData *data = [self archivedTokenDataWithAccessToken:expectedAccess
                                            refreshToken:expectedRefresh];

    NSError *error = nil;
    // This is the FIXED call — both NSDictionary and NSString are allowed.
    NSDictionary *result = [NSKeyedUnarchiver unarchivedObjectOfClasses:
                                [NSSet setWithArray:@[[NSDictionary class], [NSString class]]]
                                                              fromData:data
                                                                 error:&error];

    XCTAssertNil(error, @"Unarchiving should succeed without error: %@", error);
    XCTAssertNotNil(result, @"Unarchived dictionary should not be nil");
    XCTAssertEqualObjects(result[@"accessToken"], expectedAccess,
                          @"accessToken should round-trip correctly");
    XCTAssertEqualObjects(result[@"refreshToken"], expectedRefresh,
                          @"refreshToken should round-trip correctly");
}

/**
 * End-to-end round-trip: archive with requiringSecureCoding → unarchive with the
 * fixed allowed-classes set.  Mirrors the full save-then-load flow.
 */
- (void)testTokenDataRoundTrip {
    NSString *access = @"bearer-abc123";
    NSString *refresh = @"refresh-xyz789";

    // Archive (mirrors setAccessToken:refreshToken:)
    NSDictionary *original = @{
        @"accessToken": access,
        @"refreshToken": refresh,
    };
    NSError *archiveError = nil;
    NSData *archived = [NSKeyedArchiver archivedDataWithRootObject:original
                                             requiringSecureCoding:YES
                                                             error:&archiveError];
    XCTAssertNil(archiveError);
    XCTAssertNotNil(archived);

    // Unarchive (mirrors the fixed tokenDataOfProfile:)
    NSError *unarchiveError = nil;
    NSDictionary *restored = [NSKeyedUnarchiver unarchivedObjectOfClasses:
                                  [NSSet setWithArray:@[[NSDictionary class], [NSString class]]]
                                                                fromData:archived
                                                                   error:&unarchiveError];
    XCTAssertNil(unarchiveError);
    XCTAssertNotNil(restored);
    XCTAssertEqualObjects(restored, original,
                          @"Round-tripped dictionary should equal the original");
}

@end
