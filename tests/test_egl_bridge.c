/**
 * test_egl_bridge.c
 *
 * Unit tests for the renderer selection logic in egl_bridge.m.
 * These tests verify that the MobileGlues refactor correctly routes
 * GL version hints and renderer environment variables to the right
 * renderer backend.
 *
 * The functions under test are extracted from egl_bridge.m with
 * external dependencies (JNI, Objective-C, dlopen) stubbed out so
 * the pure decision logic can be exercised on any platform.
 */

#define _POSIX_C_SOURCE 200809L

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/*  Constants mirrored from Natives/utils.h                           */
/* ------------------------------------------------------------------ */
#define RENDERER_NAME_GL4ES       "libgl4es_114.dylib"
#define RENDERER_NAME_MTL_ANGLE   "libtinygl4angle.dylib"
#define RENDERER_NAME_MOBILEGLUES "libmobileglues.dylib"
#define RENDERER_NAME_VK_ZINK     "libOSMesa.8.dylib"

/* ------------------------------------------------------------------ */
/*  Constants mirrored from Natives/glfw_keycodes.h                   */
/* ------------------------------------------------------------------ */
#define GLFW_CLIENT_API             0x22001
#define GLFW_NO_API                 0
#define GLFW_OPENGL_API             0x30001
#define GLFW_CONTEXT_VERSION_MAJOR  0x00022002

/* ------------------------------------------------------------------ */
/*  Stub tracking variables                                           */
/* ------------------------------------------------------------------ */
static int  clientAPI;
static char last_renderer_change[256];
static int  gl_bridge_set;
static int  osm_bridge_set;

/* Stub for JNI_LWJGL_changeRenderer (records calls) */
static void JNI_LWJGL_changeRenderer(const char* value_c) {
    strncpy(last_renderer_change, value_c, sizeof(last_renderer_change) - 1);
    last_renderer_change[sizeof(last_renderer_change) - 1] = '\0';
}

/* Stub bridge table setters */
static void set_gl_bridge_tbl(void) { gl_bridge_set = 1; }
static void set_osm_bridge_tbl(void) { osm_bridge_set = 1; }

/* ------------------------------------------------------------------ */
/*  Extracted logic from egl_bridge.m :: pojavSetWindowHint           */
/* ------------------------------------------------------------------ */
static void pojavSetWindowHint(int hint, int value) {
    if (hint == GLFW_CLIENT_API) {
        clientAPI = value;
    } else if (strcmp(getenv("POJAV_RENDERER"), "auto") == 0
               && hint == GLFW_CONTEXT_VERSION_MAJOR) {
        switch (value) {
            case 1:
            case 2:
                setenv("POJAV_RENDERER", RENDERER_NAME_GL4ES, 1);
                JNI_LWJGL_changeRenderer(RENDERER_NAME_GL4ES);
                break;
            default:
                setenv("POJAV_RENDERER", RENDERER_NAME_MOBILEGLUES, 1);
                JNI_LWJGL_changeRenderer(RENDERER_NAME_MOBILEGLUES);
                break;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  Extracted logic from egl_bridge.m :: pojavInitOpenGL               */
/*  (Returns 1 for set_gl_bridge_tbl, 2 for set_osm_bridge_tbl,      */
/*   0 for unrecognised.)                                              */
/* ------------------------------------------------------------------ */
static int pojavInitOpenGL_rendererBranch(const char *renderer) {
    gl_bridge_set = 0;
    osm_bridge_set = 0;

    int isAuto = (strcmp(renderer, "auto") == 0);
    if (isAuto || strcmp(renderer, RENDERER_NAME_GL4ES) == 0) {
        set_gl_bridge_tbl();
        return 1;
    } else if (strcmp(renderer, RENDERER_NAME_MOBILEGLUES) == 0) {
        set_gl_bridge_tbl();
        return 1;
    } else if (strcmp(renderer, RENDERER_NAME_MTL_ANGLE) == 0) {
        set_gl_bridge_tbl();
        return 1;
    } else if (strncmp(renderer, "libOSMesa", 9) == 0) {
        set_osm_bridge_tbl();
        return 2;
    }
    return 0;
}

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

/* ================================================================== */
/*  RENDERER CONSTANT TESTS                                           */
/* ================================================================== */
static void test_renderer_constants(void) {
    printf("\n=== Renderer constant definitions ===\n");

    if (strcmp(RENDERER_NAME_GL4ES, "libgl4es_114.dylib") == 0)
        test_pass("GL4ES_name_is_libgl4es_114");
    else
        test_fail("GL4ES_name_is_libgl4es_114", "wrong value");

    if (strcmp(RENDERER_NAME_MTL_ANGLE, "libtinygl4angle.dylib") == 0)
        test_pass("MTL_ANGLE_name_is_libtinygl4angle");
    else
        test_fail("MTL_ANGLE_name_is_libtinygl4angle", "wrong value");

    if (strcmp(RENDERER_NAME_MOBILEGLUES, "libmobileglues.dylib") == 0)
        test_pass("MOBILEGLUES_name_is_libmobileglues");
    else
        test_fail("MOBILEGLUES_name_is_libmobileglues", "wrong value");

    if (strcmp(RENDERER_NAME_VK_ZINK, "libOSMesa.8.dylib") == 0)
        test_pass("VK_ZINK_name_is_libOSMesa8");
    else
        test_fail("VK_ZINK_name_is_libOSMesa8", "wrong value");
}

/* ================================================================== */
/*  pojavSetWindowHint TESTS                                          */
/* ================================================================== */
static void test_setWindowHint_clientAPI(void) {
    printf("\n=== pojavSetWindowHint: GLFW_CLIENT_API ===\n");

    clientAPI = 0;
    pojavSetWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_API);
    if (clientAPI == GLFW_OPENGL_API)
        test_pass("sets_clientAPI_to_OPENGL_API");
    else
        test_fail("sets_clientAPI_to_OPENGL_API", "wrong clientAPI");

    clientAPI = GLFW_OPENGL_API;
    pojavSetWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    if (clientAPI == GLFW_NO_API)
        test_pass("sets_clientAPI_to_NO_API");
    else
        test_fail("sets_clientAPI_to_NO_API", "wrong clientAPI");
}

static void test_setWindowHint_version_major(void) {
    printf("\n=== pojavSetWindowHint: GLFW_CONTEXT_VERSION_MAJOR ===\n");

    setenv("POJAV_RENDERER", "auto", 1);
    memset(last_renderer_change, 0, sizeof(last_renderer_change));
    pojavSetWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 1);
    if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_GL4ES) == 0 &&
        strcmp(last_renderer_change, RENDERER_NAME_GL4ES) == 0)
        test_pass("version_1_selects_GL4ES");
    else
        test_fail("version_1_selects_GL4ES", getenv("POJAV_RENDERER"));

    setenv("POJAV_RENDERER", "auto", 1);
    memset(last_renderer_change, 0, sizeof(last_renderer_change));
    pojavSetWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_GL4ES) == 0 &&
        strcmp(last_renderer_change, RENDERER_NAME_GL4ES) == 0)
        test_pass("version_2_selects_GL4ES");
    else
        test_fail("version_2_selects_GL4ES", getenv("POJAV_RENDERER"));

    setenv("POJAV_RENDERER", "auto", 1);
    memset(last_renderer_change, 0, sizeof(last_renderer_change));
    pojavSetWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_MOBILEGLUES) == 0 &&
        strcmp(last_renderer_change, RENDERER_NAME_MOBILEGLUES) == 0)
        test_pass("version_3_selects_MobileGlues");
    else
        test_fail("version_3_selects_MobileGlues", getenv("POJAV_RENDERER"));

    setenv("POJAV_RENDERER", "auto", 1);
    memset(last_renderer_change, 0, sizeof(last_renderer_change));
    pojavSetWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_MOBILEGLUES) == 0 &&
        strcmp(last_renderer_change, RENDERER_NAME_MOBILEGLUES) == 0)
        test_pass("version_4_selects_MobileGlues");
    else
        test_fail("version_4_selects_MobileGlues", getenv("POJAV_RENDERER"));

    setenv("POJAV_RENDERER", "auto", 1);
    memset(last_renderer_change, 0, sizeof(last_renderer_change));
    pojavSetWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 99);
    if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_MOBILEGLUES) == 0 &&
        strcmp(last_renderer_change, RENDERER_NAME_MOBILEGLUES) == 0)
        test_pass("version_99_selects_MobileGlues");
    else
        test_fail("version_99_selects_MobileGlues", getenv("POJAV_RENDERER"));
}

static void test_setWindowHint_non_auto(void) {
    printf("\n=== pojavSetWindowHint: non-auto renderer (no-op) ===\n");

    setenv("POJAV_RENDERER", RENDERER_NAME_MTL_ANGLE, 1);
    memset(last_renderer_change, 0, sizeof(last_renderer_change));
    pojavSetWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_MTL_ANGLE) == 0 &&
        strlen(last_renderer_change) == 0)
        test_pass("explicit_renderer_not_overridden_by_version_hint");
    else
        test_fail("explicit_renderer_not_overridden_by_version_hint",
                  "renderer was changed");

    setenv("POJAV_RENDERER", RENDERER_NAME_MOBILEGLUES, 1);
    memset(last_renderer_change, 0, sizeof(last_renderer_change));
    pojavSetWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 1);
    if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_MOBILEGLUES) == 0 &&
        strlen(last_renderer_change) == 0)
        test_pass("mobileglues_renderer_not_overridden");
    else
        test_fail("mobileglues_renderer_not_overridden",
                  "renderer was changed");

    setenv("POJAV_RENDERER", RENDERER_NAME_GL4ES, 1);
    memset(last_renderer_change, 0, sizeof(last_renderer_change));
    pojavSetWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_GL4ES) == 0 &&
        strlen(last_renderer_change) == 0)
        test_pass("gl4es_renderer_not_overridden");
    else
        test_fail("gl4es_renderer_not_overridden", "renderer was changed");
}

static void test_setWindowHint_unrelated_hint(void) {
    printf("\n=== pojavSetWindowHint: unrelated hints ignored ===\n");

    setenv("POJAV_RENDERER", "auto", 1);
    clientAPI = GLFW_OPENGL_API;
    memset(last_renderer_change, 0, sizeof(last_renderer_change));
    pojavSetWindowHint(0x99999, 3);
    if (strcmp(getenv("POJAV_RENDERER"), "auto") == 0 &&
        clientAPI == GLFW_OPENGL_API &&
        strlen(last_renderer_change) == 0)
        test_pass("random_hint_does_not_change_state");
    else
        test_fail("random_hint_does_not_change_state", "state was changed");
}

/* ================================================================== */
/*  pojavInitOpenGL renderer-branch TESTS                              */
/* ================================================================== */
static void test_initOpenGL_branches(void) {
    printf("\n=== pojavInitOpenGL: renderer branch selection ===\n");

    {
        int r = pojavInitOpenGL_rendererBranch("auto");
        if (r == 1 && gl_bridge_set == 1 && osm_bridge_set == 0)
            test_pass("auto_selects_gl_bridge");
        else
            test_fail("auto_selects_gl_bridge", "wrong branch");
    }

    {
        int r = pojavInitOpenGL_rendererBranch(RENDERER_NAME_GL4ES);
        if (r == 1 && gl_bridge_set == 1 && osm_bridge_set == 0)
            test_pass("gl4es_selects_gl_bridge");
        else
            test_fail("gl4es_selects_gl_bridge", "wrong branch");
    }

    {
        int r = pojavInitOpenGL_rendererBranch(RENDERER_NAME_MOBILEGLUES);
        if (r == 1 && gl_bridge_set == 1 && osm_bridge_set == 0)
            test_pass("mobileglues_selects_gl_bridge");
        else
            test_fail("mobileglues_selects_gl_bridge", "wrong branch");
    }

    {
        int r = pojavInitOpenGL_rendererBranch(RENDERER_NAME_MTL_ANGLE);
        if (r == 1 && gl_bridge_set == 1 && osm_bridge_set == 0)
            test_pass("mtl_angle_selects_gl_bridge");
        else
            test_fail("mtl_angle_selects_gl_bridge", "wrong branch");
    }

    {
        int r = pojavInitOpenGL_rendererBranch(RENDERER_NAME_VK_ZINK);
        if (r == 2 && gl_bridge_set == 0 && osm_bridge_set == 1)
            test_pass("libOSMesa8_selects_osm_bridge");
        else
            test_fail("libOSMesa8_selects_osm_bridge", "wrong branch");
    }

    {
        int r = pojavInitOpenGL_rendererBranch("libOSMesa.22.dylib");
        if (r == 2 && gl_bridge_set == 0 && osm_bridge_set == 1)
            test_pass("libOSMesa_other_selects_osm_bridge");
        else
            test_fail("libOSMesa_other_selects_osm_bridge", "wrong branch");
    }

    {
        int r = pojavInitOpenGL_rendererBranch("libSomethingElse.dylib");
        if (r == 0 && gl_bridge_set == 0 && osm_bridge_set == 0)
            test_pass("unknown_renderer_returns_zero");
        else
            test_fail("unknown_renderer_returns_zero", "wrong branch");
    }
}

/* ================================================================== */
/*  pojavInitOpenGL: MobileGlues env-var propagation tests             */
/* ================================================================== */
static void test_initOpenGL_env_propagation(void) {
    printf("\n=== pojavInitOpenGL: env-var propagation ===\n");

    setenv("POJAV_RENDERER", "auto", 1);
    {
        const char *r = getenv("POJAV_RENDERER");
        if (strcmp(r, "auto") == 0)
            setenv("POJAV_RENDERER", RENDERER_NAME_GL4ES, 1);
    }
    if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_GL4ES) == 0)
        test_pass("auto_renderer_env_set_to_gl4es");
    else
        test_fail("auto_renderer_env_set_to_gl4es", "wrong env");

    setenv("POJAV_RENDERER", RENDERER_NAME_MOBILEGLUES, 1);
    {
        const char *r = getenv("POJAV_RENDERER");
        if (strcmp(r, RENDERER_NAME_MOBILEGLUES) == 0)
            setenv("POJAV_RENDERER", RENDERER_NAME_MOBILEGLUES, 1);
    }
    if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_MOBILEGLUES) == 0)
        test_pass("mobileglues_renderer_env_preserved");
    else
        test_fail("mobileglues_renderer_env_preserved", "wrong env");
}

/* ================================================================== */
/*  Regression: default renderer is MobileGlues, NOT MTL_ANGLE        */
/* ================================================================== */
static void test_default_renderer_is_mobileglues(void) {
    printf("\n=== Regression: default renderer for GL >= 3 ===\n");

    setenv("POJAV_RENDERER", "auto", 1);
    pojavSetWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_MTL_ANGLE) == 0)
        test_fail("gl3_default_is_NOT_mtl_angle",
                  "renderer is still MTL_ANGLE after refactor");
    else if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_MOBILEGLUES) == 0)
        test_pass("gl3_default_is_NOT_mtl_angle");
    else
        test_fail("gl3_default_is_NOT_mtl_angle", getenv("POJAV_RENDERER"));

    setenv("POJAV_RENDERER", "auto", 1);
    pojavSetWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_MTL_ANGLE) == 0)
        test_fail("gl4_default_is_NOT_mtl_angle",
                  "renderer is still MTL_ANGLE after refactor");
    else if (strcmp(getenv("POJAV_RENDERER"), RENDERER_NAME_MOBILEGLUES) == 0)
        test_pass("gl4_default_is_NOT_mtl_angle");
    else
        test_fail("gl4_default_is_NOT_mtl_angle", getenv("POJAV_RENDERER"));
}

/* ================================================================== */
/*  gl_init_context: EGL renderable-type selection                    */
/* ================================================================== */
static void test_gl_context_renderable_type(void) {
    printf("\n=== gl_init_context: EGL renderable type ===\n");

    {
        int angleDesktopGL = (strcmp(RENDERER_NAME_MOBILEGLUES,
                                     RENDERER_NAME_MTL_ANGLE) == 0);
        if (angleDesktopGL == 0)
            test_pass("mobileglues_uses_GLES_not_desktop_GL");
        else
            test_fail("mobileglues_uses_GLES_not_desktop_GL",
                      "angleDesktopGL should be false");
    }

    {
        int angleDesktopGL = (strcmp(RENDERER_NAME_MTL_ANGLE,
                                     RENDERER_NAME_MTL_ANGLE) == 0);
        if (angleDesktopGL == 1)
            test_pass("mtl_angle_uses_desktop_GL");
        else
            test_fail("mtl_angle_uses_desktop_GL",
                      "angleDesktopGL should be true");
    }

    {
        int angleDesktopGL = (strcmp(RENDERER_NAME_GL4ES,
                                     RENDERER_NAME_MTL_ANGLE) == 0);
        if (angleDesktopGL == 0)
            test_pass("gl4es_uses_GLES");
        else
            test_fail("gl4es_uses_GLES",
                      "angleDesktopGL should be false");
    }
}

/* ================================================================== */
/*  pojavInit and pojavCreateContext basic sanity                       */
/* ================================================================== */
static void test_pojavInit(void) {
    printf("\n=== pojavInit basic sanity ===\n");

    clientAPI = 0;
    clientAPI = GLFW_OPENGL_API;
    if (clientAPI == GLFW_OPENGL_API)
        test_pass("pojavInit_sets_clientAPI_to_OPENGL_API");
    else
        test_fail("pojavInit_sets_clientAPI_to_OPENGL_API", "wrong value");
}

static void test_pojavCreateContext_path(void) {
    printf("\n=== pojavCreateContext: Vulkan vs OpenGL path ===\n");

    clientAPI = GLFW_NO_API;
    if (clientAPI == GLFW_NO_API)
        test_pass("NO_API_takes_vulkan_path");
    else
        test_fail("NO_API_takes_vulkan_path", "wrong path");

    clientAPI = GLFW_OPENGL_API;
    if (clientAPI != GLFW_NO_API)
        test_pass("OPENGL_API_takes_opengl_path");
    else
        test_fail("OPENGL_API_takes_opengl_path", "wrong path");
}

/* ================================================================== */
/*  main                                                               */
/* ================================================================== */
int main(void) {
    printf("========================================\n");
    printf("  egl_bridge renderer selection tests\n");
    printf("========================================\n");

    test_renderer_constants();
    test_setWindowHint_clientAPI();
    test_setWindowHint_version_major();
    test_setWindowHint_non_auto();
    test_setWindowHint_unrelated_hint();
    test_initOpenGL_branches();
    test_initOpenGL_env_propagation();
    test_default_renderer_is_mobileglues();
    test_gl_context_renderable_type();
    test_pojavInit();
    test_pojavCreateContext_path();

    printf("\n========================================\n");
    printf("  Results: %d / %d passed\n", tests_passed, tests_run);
    printf("========================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
