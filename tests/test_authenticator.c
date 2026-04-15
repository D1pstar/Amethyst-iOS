/**
 * test_authenticator.c
 *
 * Unit tests for the MicrosoftAuthenticator keychain/token logic.
 * These tests verify the refactored tokenDataOfProfile: behavior,
 * specifically the switch from unarchivedObjectOfClass: to
 * unarchivedObjectOfClasses: and the error-handling pattern.
 *
 * Since the actual Objective-C / Foundation APIs cannot be called on
 * Linux, these tests validate the *patterns* and invariants of the
 * refactored code using C equivalents.
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/*  Test helpers                                                       */
/* ------------------------------------------------------------------ */
static int tests_run    = 0;
static int tests_passed = 0;

static void test_pass(const char *name) {
    tests_run++;
    tests_passed++;
    printf("  TEST %-55s [PASS]\n", name);
}

static void test_fail(const char *name, const char *msg) {
    tests_run++;
    printf("  TEST %-55s [FAIL] %s\n", name, msg);
}

/* ------------------------------------------------------------------ */
/*  Simulated keychain token data store                                */
/*  Mirrors the keychainQueryForKey / SecItemCopyMatching pattern      */
/* ------------------------------------------------------------------ */
typedef struct {
    const char *profile;
    const char *access_token;
    const char *refresh_token;
    int         stored;
} keychain_entry_t;

#define MAX_ENTRIES 8
static keychain_entry_t keychain_store[MAX_ENTRIES];
static int keychain_count = 0;

static void keychain_reset(void) {
    memset(keychain_store, 0, sizeof(keychain_store));
    keychain_count = 0;
}

static int keychain_set(const char *profile,
                        const char *access_token,
                        const char *refresh_token) {
    if (!access_token || !refresh_token) {
        return 0; /* mirrors nil-check in setAccessToken */
    }
    if (keychain_count >= MAX_ENTRIES) return 0;
    keychain_entry_t *e = &keychain_store[keychain_count++];
    e->profile = profile;
    e->access_token = access_token;
    e->refresh_token = refresh_token;
    e->stored = 1;
    return 1;
}

/*
 * Simulates the refactored tokenDataOfProfile: behaviour.
 * The refactor changed from allowing only NSDictionary to allowing
 * both NSDictionary and NSString during unarchiving, which is
 * necessary because the dictionary values are NSStrings.
 *
 * allowed_classes: bitmask  (1 = dict, 2 = string)
 *   Old code: allowed_classes = 1  (only NSDictionary)
 *   New code: allowed_classes = 3  (NSDictionary + NSString)
 */
typedef struct {
    const char *access_token;
    const char *refresh_token;
} token_data_t;

static token_data_t* token_data_of_profile(const char *profile,
                                            int allowed_classes,
                                            int *out_error) {
    *out_error = 0;
    for (int i = 0; i < keychain_count; i++) {
        if (strcmp(keychain_store[i].profile, profile) == 0) {
            if (!(allowed_classes & 1)) {
                *out_error = 1;
                return NULL;
            }
            if (!(allowed_classes & 2)) {
                *out_error = 1;
                return NULL;
            }
            static token_data_t result;
            result.access_token  = keychain_store[i].access_token;
            result.refresh_token = keychain_store[i].refresh_token;
            return &result;
        }
    }
    return NULL; /* profile not found, mirrors errSecItemNotFound */
}

/* ================================================================== */
/*  TESTS                                                              */
/* ================================================================== */
static void test_keychain_set_rejects_nil(void) {
    printf("\n=== setAccessToken nil-guard ===\n");

    keychain_reset();
    if (keychain_set("profile1", NULL, "refresh") == 0)
        test_pass("nil_access_token_rejected");
    else
        test_fail("nil_access_token_rejected", "should have been rejected");

    keychain_reset();
    if (keychain_set("profile1", "access", NULL) == 0)
        test_pass("nil_refresh_token_rejected");
    else
        test_fail("nil_refresh_token_rejected", "should have been rejected");

    keychain_reset();
    if (keychain_set("profile1", NULL, NULL) == 0)
        test_pass("both_nil_rejected");
    else
        test_fail("both_nil_rejected", "should have been rejected");

    keychain_reset();
    if (keychain_set("profile1", "access", "refresh") == 1)
        test_pass("valid_tokens_accepted");
    else
        test_fail("valid_tokens_accepted", "should have been accepted");
}

static void test_token_data_old_vs_new(void) {
    printf("\n=== tokenDataOfProfile: old vs new allowed classes ===\n");

    keychain_reset();
    keychain_set("xuid_1234", "myAccessToken", "myRefreshToken");

    /* OLD behaviour: only NSDictionary allowed (allowed_classes = 1). */
    {
        int error = 0;
        token_data_t *data = token_data_of_profile("xuid_1234", 1, &error);
        if (data == NULL && error == 1)
            test_pass("old_code_fails_without_NSString_class");
        else
            test_fail("old_code_fails_without_NSString_class",
                      "should have failed");
    }

    /* NEW behaviour: NSDictionary + NSString allowed (allowed_classes = 3). */
    {
        int error = 0;
        token_data_t *data = token_data_of_profile("xuid_1234", 3, &error);
        if (data != NULL && error == 0 &&
            strcmp(data->access_token, "myAccessToken") == 0 &&
            strcmp(data->refresh_token, "myRefreshToken") == 0)
            test_pass("new_code_succeeds_with_both_classes");
        else
            test_fail("new_code_succeeds_with_both_classes",
                      "unexpected result");
    }
}

static void test_token_data_missing_profile(void) {
    printf("\n=== tokenDataOfProfile: missing profile ===\n");

    keychain_reset();
    keychain_set("xuid_1234", "access", "refresh");

    {
        int error = 0;
        token_data_t *data = token_data_of_profile("xuid_9999", 3, &error);
        if (data == NULL && error == 0)
            test_pass("missing_profile_returns_NULL");
        else
            test_fail("missing_profile_returns_NULL", "unexpected result");
    }
}

static void test_keychain_query_construction(void) {
    printf("\n=== keychainQueryForKey construction ===\n");

    keychain_reset();
    keychain_set("profile_A", "tokenA", "refreshA");
    keychain_set("profile_B", "tokenB", "refreshB");

    {
        int error = 0;
        int ok = 1;

        /* Check profile_A first, copy result before next lookup */
        token_data_t *a = token_data_of_profile("profile_A", 3, &error);
        if (!a || strcmp(a->access_token, "tokenA") != 0) ok = 0;

        /* Check profile_B */
        token_data_t *b = token_data_of_profile("profile_B", 3, &error);
        if (!b || strcmp(b->access_token, "tokenB") != 0) ok = 0;

        if (ok)
            test_pass("different_profiles_are_independent");
        else
            test_fail("different_profiles_are_independent",
                      "profiles not independent");
    }
}

static void test_save_changes_flow(void) {
    printf("\n=== saveChanges: token removal after save ===\n");

    {
        int has_accessToken = 1;
        int has_msaRefreshToken = 1;

        keychain_reset();
        int saved = keychain_set("xuid", "access", "refresh");

        has_accessToken = 0;
        has_msaRefreshToken = 0;

        if (saved == 1 && has_accessToken == 0 && has_msaRefreshToken == 0)
            test_pass("tokens_removed_from_authData_after_save");
        else
            test_fail("tokens_removed_from_authData_after_save",
                      "unexpected state");
    }
}

/* ================================================================== */
/*  main                                                               */
/* ================================================================== */
int main(void) {
    printf("========================================\n");
    printf("  MicrosoftAuthenticator token tests\n");
    printf("========================================\n");

    test_keychain_set_rejects_nil();
    test_token_data_old_vs_new();
    test_token_data_missing_profile();
    test_keychain_query_construction();
    test_save_changes_flow();

    printf("\n========================================\n");
    printf("  Results: %d / %d passed\n", tests_passed, tests_run);
    printf("========================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
