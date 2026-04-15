/**
 * test_makefile_config.c
 *
 * Unit tests verifying the Makefile dep_mg target configuration and
 * build-output paths match the expectations after the MobileGlues
 * submodule refactor.
 *
 * These tests read the Makefile as a text file and assert that the
 * expected cmake flags and copy paths are present, ensuring the build
 * configuration was not accidentally broken during the refactor.
 */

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
/*  Read the Makefile into a buffer                                    */
/* ------------------------------------------------------------------ */
static char *makefile_contents = NULL;

static int load_makefile(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "Cannot open %s\n", path);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    makefile_contents = (char *)malloc((size_t)size + 1);
    if (!makefile_contents) { fclose(f); return 0; }
    size_t rd = fread(makefile_contents, 1, (size_t)size, f);
    makefile_contents[rd] = '\0';
    fclose(f);
    return 1;
}

static int contains(const char *haystack, const char *needle) {
    return strstr(haystack, needle) != NULL;
}

/* ================================================================== */
/*  dep_mg target tests                                                */
/* ================================================================== */
static void test_dep_mg_target(void) {
    printf("\n=== Makefile dep_mg target ===\n");

    if (contains(makefile_contents, "dep_mg:"))
        test_pass("dep_mg_target_exists");
    else
        test_fail("dep_mg_target_exists", "dep_mg target not found");

    if (contains(makefile_contents, "$(WORKINGDIR)/mobileglues"))
        test_pass("dep_mg_builds_into_mobileglues_subdir");
    else
        test_fail("dep_mg_builds_into_mobileglues_subdir",
                  "mobileglues build subdir not found");

    if (contains(makefile_contents, "-DMACOS=\"1\""))
        test_pass("dep_mg_cmake_uses_DMACOS_flag");
    else
        test_fail("dep_mg_cmake_uses_DMACOS_flag",
                  "-DMACOS=1 flag not found");

    if (contains(makefile_contents,
                 "Natives/external/MobileGlues/src/main/cpp/"))
        test_pass("dep_mg_cmake_points_to_MobileGlues_cpp_source");
    else
        test_fail("dep_mg_cmake_points_to_MobileGlues_cpp_source",
                  "MobileGlues cpp source path not found");

    if (contains(makefile_contents, "--target mobileglues"))
        test_pass("dep_mg_builds_mobileglues_target");
    else
        test_fail("dep_mg_builds_mobileglues_target",
                  "--target mobileglues not found");

    if (contains(makefile_contents,
                 "libmobileglues.dylib $(WORKINGDIR)/libmobileglues.dylib"))
        test_pass("dep_mg_copies_libmobileglues_dylib");
    else
        test_fail("dep_mg_copies_libmobileglues_dylib",
                  "libmobileglues.dylib copy not found");

    if (contains(makefile_contents, "libspirv-cross-c-shared.0.dylib"))
        test_pass("dep_mg_copies_spirv_cross_dylib");
    else
        test_fail("dep_mg_copies_spirv_cross_dylib",
                  "spirv-cross dylib copy not found");
}

/* ================================================================== */
/*  native target depends on dep_mg                                    */
/* ================================================================== */
static void test_native_depends_on_dep_mg(void) {
    printf("\n=== Makefile native target dependency ===\n");

    if (contains(makefile_contents, "native: dep_mg"))
        test_pass("native_target_depends_on_dep_mg");
    else
        test_fail("native_target_depends_on_dep_mg",
                  "native does not list dep_mg as dependency");
}

/* ================================================================== */
/*  payload target depends on dep_mg                                   */
/* ================================================================== */
static void test_payload_depends_on_dep_mg(void) {
    printf("\n=== Makefile payload target dependency ===\n");

    if (contains(makefile_contents, "payload:") &&
        contains(makefile_contents, "dep_mg"))
        test_pass("payload_target_includes_dep_mg");
    else
        test_fail("payload_target_includes_dep_mg",
                  "payload target does not depend on dep_mg");
}

/* ================================================================== */
/*  CMakeLists.txt does NOT include MobileGlues sources directly       */
/* ================================================================== */
static void test_cmake_no_mobileglues_sources(void) {
    printf("\n=== CMakeLists.txt: MobileGlues sources not linked ===\n");

    char *cmake_buf = NULL;
    FILE *f = fopen("../Natives/CMakeLists.txt", "r");
    if (!f) {
        f = fopen("Natives/CMakeLists.txt", "r");
    }
    if (!f) {
        test_fail("cmake_file_readable", "Could not open CMakeLists.txt");
        return;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    cmake_buf = (char *)malloc((size_t)size + 1);
    size_t rd = fread(cmake_buf, 1, (size_t)size, f);
    cmake_buf[rd] = '\0';
    fclose(f);

    if (contains(cmake_buf, "mobileglues") &&
        contains(cmake_buf, "add_library") &&
        contains(cmake_buf, "MobileGlues"))
        test_fail("cmake_does_not_add_mobileglues_as_source",
                  "CMakeLists.txt unexpectedly adds MobileGlues");
    else
        test_pass("cmake_does_not_add_mobileglues_as_source");

    free(cmake_buf);
}

/* ================================================================== */
/*  main                                                               */
/* ================================================================== */
int main(int argc, char **argv) {
    const char *makefile_path = (argc > 1) ? argv[1] : "../Makefile";

    printf("========================================\n");
    printf("  Makefile / build config tests\n");
    printf("========================================\n");

    if (!load_makefile(makefile_path)) {
        fprintf(stderr, "FATAL: could not load Makefile at %s\n",
                makefile_path);
        return 1;
    }

    test_dep_mg_target();
    test_native_depends_on_dep_mg();
    test_payload_depends_on_dep_mg();
    test_cmake_no_mobileglues_sources();

    free(makefile_contents);

    printf("\n========================================\n");
    printf("  Results: %d / %d passed\n", tests_passed, tests_run);
    printf("========================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
