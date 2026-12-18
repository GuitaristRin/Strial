#include "strial.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#if !defined(ST_STATIC) && defined(_WIN32)
#include <windows.h>
#elif !defined(ST_STATIC)
#include <dlfcn.h>
#endif

_Static_assert(sizeof(StSample) == 32, "StSample ABI");
_Static_assert(sizeof(StState) == 32, "StState ABI");
_Static_assert(sizeof(StStrokeInfo) == 56, "StStrokeInfo ABI");
_Static_assert(sizeof(StBrushOptions) == 24, "StBrushOptions ABI");
_Static_assert(sizeof(StBrushPoint) == 24, "StBrushPoint ABI");
_Static_assert(sizeof(StViewport) == 32, "StViewport ABI");
_Static_assert(sizeof(StPoint) == 16, "StPoint ABI");
_Static_assert(sizeof(StBounds) == 32, "StBounds ABI");

/* 两种链接路径共用行为断言，避免静态宿主只验证能链接。 */
#define API_LIST(X) \
    X(uint32_t, st_abi_version, (void)) \
    X(uint64_t, st_features, (void)) \
    X(StStatus, st_create, (StHandle *)) \
    X(StStatus, st_destroy, (StHandle)) \
    X(StStatus, st_begin, (StHandle, double, uint32_t)) \
    X(StStatus, st_append, (StHandle, const StSample *, uint32_t)) \
    X(StStatus, st_finish, (StHandle)) \
    X(StStatus, st_cancel, (StHandle)) \
    X(StStatus, st_undo, (StHandle)) \
    X(StStatus, st_redo, (StHandle)) \
    X(StStatus, st_get_state, (StHandle, StState *)) \
    X(StStatus, st_get_stroke, (StHandle, uint64_t, uint32_t, StStrokeInfo *)) \
    X(StStatus, st_read_points, (StHandle, uint64_t, uint32_t, uint32_t, StSample *, uint32_t, uint32_t *)) \
    X(StStatus, st_save, (StHandle, uint8_t *, uint32_t, uint32_t *)) \
    X(StStatus, st_load, (StHandle, const uint8_t *, uint32_t)) \
    X(StStatus, st_read_brush_points, (StHandle, uint64_t, uint32_t, uint32_t, const StBrushOptions *, StBrushPoint *, uint32_t, uint32_t *)) \
    X(StStatus, st_get_page_id, (StHandle, uint64_t *)) \
    X(StStatus, st_set_page_id, (StHandle, uint64_t)) \
    X(StStatus, st_hit_test, (StHandle, uint64_t, double, double, double, uint32_t *, uint32_t *)) \
    X(StStatus, st_erase_stroke, (StHandle, uint64_t, uint32_t)) \
    X(StStatus, st_erase_path, (StHandle, uint64_t, const StPoint *, uint32_t, double)) \
    X(StStatus, st_lasso_hits, (StHandle, uint64_t, const StPoint *, uint32_t, uint32_t *, uint32_t, uint32_t *)) \
    X(StStatus, st_erase_indices, (StHandle, uint64_t, const uint32_t *, uint32_t)) \
    X(StStatus, st_clear, (StHandle, uint64_t)) \
    X(StStatus, st_transform_strokes, (StHandle, uint64_t, const uint32_t *, uint32_t, const StTransform *)) \
    X(StStatus, st_copy_strokes, (StHandle, uint64_t, const uint32_t *, uint32_t, uint8_t *, uint32_t, uint32_t *)) \
    X(StStatus, st_paste, (StHandle, uint64_t, const uint8_t *, uint32_t, const StTransform *)) \
    X(StStatus, st_regularize_stroke, (StHandle, uint64_t, uint32_t, uint32_t, uint32_t, StShapeInfo *)) \
    X(StStatus, st_page_to_viewport_ex, (const StViewportEx *, const StPoint *, StPoint *)) \
    X(StStatus, st_viewport_to_page_ex, (const StViewportEx *, const StPoint *, StPoint *)) \
    X(StStatus, st_width_page_to_viewport_ex, (const StViewportEx *, double, double *)) \
    X(StStatus, st_width_viewport_to_page_ex, (const StViewportEx *, double, double *)) \
    X(StStatus, st_bounds_page_to_viewport_ex, (const StViewportEx *, const StBounds *, StBounds *)) \
    X(StStatus, st_viewport_ex_zoom_at, (const StViewportEx *, const StPoint *, double, StViewportEx *)) \
    X(StStatus, st_viewport_ex_fit, (const StBounds *, double, double, double, double, StViewportEx *)) \
    X(StStatus, st_predict, (StHandle, uint64_t, const StPredictionOptions *, StBrushPoint *, uint32_t, uint32_t *)) \
    X(StStatus, st_append_axes, (StHandle, const StSample *, const StSampleAxes *, uint32_t)) \
    X(StStatus, st_read_axes, (StHandle, uint64_t, uint32_t, uint32_t, StSampleAxes *, uint32_t, uint32_t *)) \
    X(StStatus, st_document_bounds, (StHandle, uint64_t, StBounds *, uint32_t *, uint32_t *)) \
    X(StStatus, st_translate_all, (StHandle, uint64_t, double, double)) \
    X(StStatus, st_brush_preset, (uint32_t, uint32_t, double *)) \
    X(StStatus, st_brush_preset_width, (uint32_t, uint32_t, double, double *)) \
    X(StStatus, st_resample_stroke, (StHandle, uint64_t, uint32_t, const StResampleOptions *, StBrushPoint *, uint32_t, uint32_t *)) \
    X(StStatus, st_predict_ex, (StHandle, uint64_t, const StPredictionOptionsEx *, StBrushPoint *, uint32_t, uint32_t *)) \
    X(StStatus, st_cut_strokes, (StHandle, uint64_t, const uint32_t *, uint32_t, uint8_t *, uint32_t, uint32_t *)) \
    X(uint8_t *, st_alloc, (uint32_t)) \
    X(void, st_free, (uint8_t *, uint32_t)) \
    X(StStatus, st_page_to_viewport, (const StViewport *, const StPoint *, StPoint *)) \
    X(StStatus, st_viewport_to_page, (const StViewport *, const StPoint *, StPoint *)) \
    X(StStatus, st_width_page_to_viewport, (const StViewport *, double, double *)) \
    X(StStatus, st_width_viewport_to_page, (const StViewport *, double, double *)) \
    X(StStatus, st_bounds_page_to_viewport, (const StViewport *, const StBounds *, StBounds *))
#define FIELD(ret, name, args) ret (ST_CALL *name) args;
struct Api { API_LIST(FIELD) };
#undef FIELD
static struct Api api;
static unsigned checks;

#define REQUIRE(condition) do { \
    ++checks; \
    if (!(condition)) { fprintf(stderr, "check failed at line %d: %s\n", __LINE__, #condition); return 1; } \
} while (0)
#define STATUS(call, expected) do { \
    StStatus actual = (call); \
    ++checks; \
    if (actual != (expected)) { fprintf(stderr, "status at line %d: %u != %u\n", \
        __LINE__, (unsigned)actual, (unsigned)(expected)); return 1; } \
} while (0)

#ifdef ST_STATIC
static int load_api(void) {
#define BIND(ret, name, args) api.name = name;
    API_LIST(BIND)
#undef BIND
    return 0;
}
#else
static int load_api(const char *path) {
#ifdef _WIN32
    HMODULE library = LoadLibraryExA(path, NULL,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!library) { fprintf(stderr, "library load failed: %lu\n", GetLastError()); return 1; }
#define SYMBOL(name) FARPROC symbol = GetProcAddress(library, #name)
#else
    void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!library) { fprintf(stderr, "library load failed: %s\n", dlerror()); return 1; }
#define SYMBOL(name) void *symbol = dlsym(library, #name)
#endif
#define LOAD(ret, name, args) do { \
    SYMBOL(name); \
    if (!symbol) { fprintf(stderr, "missing export: %s\n", #name); return 1; } \
    _Static_assert(sizeof(api.name) == sizeof(symbol), "function pointer size"); \
    memcpy(&api.name, &symbol, sizeof(symbol)); \
} while (0);
    API_LIST(LOAD)
#undef LOAD
#undef SYMBOL
    /* 示例让库保持到进程结束，防止卸载时仍有函数指针被使用。 */
    return 0;
}
#endif

static int brush_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_BRUSH_GEOMETRY) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    STATUS(api.st_begin(handle, 10.0, 0), ST_OK);
    StSample points[3] = {{0, 0, 0, 0, 1}, {8, 4, 1, 0.5f, 1}, {8, 4, 2, 0, 0}};
    STATUS(api.st_append(handle, points, 2), ST_OK);
    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);
    StBrushOptions options = {0.5, 0.25, 1, 0};
    StBrushPoint output[3];
    uint32_t written = 0;
    STATUS(api.st_read_brush_points(handle, state.revision, 0, 0, &options, output, 3, &written), ST_OK);
    REQUIRE(written == 2 && output[0].x == 0 && output[0].width == 2.5);
    REQUIRE(output[1].x == 4 && output[1].y == 2 && output[1].width == 6.25);
    STATUS(api.st_append(handle, points + 2, 1), ST_OK);
    written = 99; output[0].x = 99;
    STATUS(api.st_read_brush_points(handle, state.revision, 0, 0, &options, output, 3, &written), ST_STALE_REVISION);
    REQUIRE(written == 99 && output[0].x == 99);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_read_brush_points(handle, state.revision, 0, 2, &options, output, 1, &written), ST_OK);
    REQUIRE(written == 1 && output[0].x == 6 && output[0].y == 3 && output[0].width == 10);
    options.alpha = 0;
    STATUS(api.st_read_brush_points(handle, state.revision, 0, 0, &options, output, 3, &written), ST_INVALID_ARGUMENT);
    options.alpha = 1; options.pressure_enabled = 0;
    STATUS(api.st_read_brush_points(handle, state.revision, 0, 1, &options, output, 1, &written), ST_OK);
    REQUIRE(output[0].x == 8 && output[0].y == 4 && output[0].width == 10);
    STATUS(api.st_cancel(handle), ST_OK);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

static int viewport_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_PAGE_VIEWPORT) != 0);
    StViewport vp = {2.0, 10.0, 20.0, 0};
    StPoint page = {3.0, 4.0};
    StPoint out = {0, 0};
    STATUS(api.st_page_to_viewport(&vp, &page, &out), ST_OK);
    REQUIRE(out.x == 16.0 && out.y == 28.0);
    STATUS(api.st_viewport_to_page(&vp, &out, &out), ST_OK);
    REQUIRE(out.x == 3.0 && out.y == 4.0);
    double width = 0;
    STATUS(api.st_width_page_to_viewport(&vp, 5.0, &width), ST_OK);
    REQUIRE(width == 10.0);
    STATUS(api.st_width_viewport_to_page(&vp, 10.0, &width), ST_OK);
    REQUIRE(width == 5.0);
    StBounds bounds = {-1.0, -2.0, 3.0, 4.0};
    StBounds out_bounds = {0, 0, 0, 0};
    STATUS(api.st_bounds_page_to_viewport(&vp, &bounds, &out_bounds), ST_OK);
    REQUIRE(out_bounds.min_x == 8.0 && out_bounds.min_y == 16.0);
    REQUIRE(out_bounds.max_x == 16.0 && out_bounds.max_y == 28.0);
    /* 非法视口、越界页面域与溢出不写输出。 */
    StViewport invalid = vp;
    invalid.scale = 0.0;
    StPoint sentinel = {99.0, 98.0};
    StPoint nan_point = {NAN, 0.0};
    StPoint far_page = {2e9, 0.0};
    STATUS(api.st_page_to_viewport(&invalid, &page, &sentinel), ST_INVALID_ARGUMENT);
    invalid = vp;
    invalid.reserved = 1;
    STATUS(api.st_viewport_to_page(&invalid, &page, &sentinel), ST_INVALID_ARGUMENT);
    STATUS(api.st_page_to_viewport(&vp, &nan_point, &sentinel), ST_INVALID_ARGUMENT);
    STATUS(api.st_page_to_viewport(&vp, &far_page, &sentinel), ST_INVALID_ARGUMENT);
    REQUIRE(sentinel.x == 99.0 && sentinel.y == 98.0);
    /* 页面标识：空闲设置、同值不递增、活动笔划拒绝。 */
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    uint64_t page_id = 123;
    STATUS(api.st_get_page_id(handle, &page_id), ST_OK);
    REQUIRE(page_id == 0);
    StState state;
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    STATUS(api.st_set_page_id(handle, 42), ST_INVALID_STATE);
    STATUS(api.st_cancel(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    uint64_t before = state.revision;
    STATUS(api.st_set_page_id(handle, 42), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.revision == before + 1);
    STATUS(api.st_set_page_id(handle, 42), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.revision == before + 1);
    /* 设置页面标识后快照为格式 2；跨页标识冲突拒绝；无标识引擎可整份恢复。 */
    StSample stroke[1] = {{1.0, 1.0, 0, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    STATUS(api.st_append(handle, stroke, 1), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    uint32_t required = 0;
    STATUS(api.st_save(handle, NULL, 0, &required), ST_BUFFER_TOO_SMALL);
    uint8_t *bytes = malloc(required);
    REQUIRE(bytes != NULL);
    STATUS(api.st_save(handle, bytes, required, &required), ST_OK);
    REQUIRE(memcmp(bytes, "STRIAL02", 8) == 0);
    StHandle other = 0;
    STATUS(api.st_create(&other), ST_OK);
    STATUS(api.st_set_page_id(other, 43), ST_OK);
    STATUS(api.st_load(other, bytes, required), ST_INVALID_DATA);
    StHandle fresh = 0;
    STATUS(api.st_create(&fresh), ST_OK);
    STATUS(api.st_load(fresh, bytes, required), ST_OK);
    page_id = 0;
    STATUS(api.st_get_page_id(fresh, &page_id), ST_OK);
    REQUIRE(page_id == 42);
    free(bytes);
    STATUS(api.st_destroy(handle), ST_OK);
    STATUS(api.st_destroy(other), ST_OK);
    STATUS(api.st_destroy(fresh), ST_OK);
    return 0;
}

static int hit_erase_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_HIT_ERASE) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StSample stroke[2] = {{0.0, 0.0, 0, 0.0f, 0}, {10.0, 0.0, 1, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    STATUS(api.st_append(handle, stroke, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    StSample second[2] = {{100.0, 0.0, 0, 0.0f, 0}, {110.0, 0.0, 1, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    STATUS(api.st_append(handle, second, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);
    uint32_t index = 99, found = 99;
    STATUS(api.st_hit_test(handle, state.revision, 5.0, 0.0, 0.0, &index, &found), ST_OK);
    REQUIRE(index == 0 && found == 1);
    index = 99; found = 99;
    STATUS(api.st_hit_test(handle, state.revision, 1000.0, 0.0, 0.0, &index, &found), ST_OK);
    REQUIRE(index == 0 && found == 0);
    index = 99; found = 99;
    STATUS(api.st_hit_test(handle, state.revision - 1, 5.0, 0.0, 0.0, &index, &found), ST_STALE_REVISION);
    REQUIRE(index == 99 && found == 99);
    STATUS(api.st_hit_test(handle, state.revision, 5.0, 0.0, -1.0, &index, &found), ST_INVALID_ARGUMENT);
    REQUIRE(index == 99 && found == 99);
    STATUS(api.st_hit_test(handle, state.revision, 5.0, 0.0, 0.0, NULL, &found), ST_INVALID_ARGUMENT);
    REQUIRE(found == 99);
    STATUS(api.st_erase_stroke(handle, state.revision - 1, 0), ST_STALE_REVISION);
    STATUS(api.st_erase_stroke(handle, state.revision, 2), ST_INVALID_ARGUMENT);
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    StSample active = {0.0, 10.0, 0, 0.0f, 0};
    STATUS(api.st_append(handle, &active, 1), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_erase_stroke(handle, state.revision, 0), ST_INVALID_STATE);
    index = 99; found = 99;
    STATUS(api.st_hit_test(handle, state.revision, 0.0, 10.0, 0.0, &index, &found), ST_OK);
    REQUIRE(found == 0);
    STATUS(api.st_cancel(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_erase_stroke(handle, state.revision, 0), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 1);
    STATUS(api.st_hit_test(handle, state.revision, 5.0, 0.0, 0.0, &index, &found), ST_OK);
    REQUIRE(found == 0);
    STATUS(api.st_undo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 2);
    STATUS(api.st_hit_test(handle, state.revision, 5.0, 0.0, 0.0, &index, &found), ST_OK);
    REQUIRE(index == 0 && found == 1);
    STATUS(api.st_redo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 1);
    STATUS(api.st_hit_test(handle, state.revision, 5.0, 0.0, 0.0, &index, &found), ST_OK);
    REQUIRE(found == 0);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

/* 局部擦除：路径切分、相切不切分、无效果不递增 revision、整笔覆盖与撤销。 */
static int partial_erase_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_PARTIAL_ERASE) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StSample stroke[2] = {{0.0, 0.0, 0, 0.0f, 1}, {10.0, 0.0, 1000, 1.0f, 1}};
    STATUS(api.st_begin(handle, 2.0, 0x11223344), ST_OK);
    STATUS(api.st_append(handle, stroke, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);
    StPoint path[1] = {{5.0, 0.0}};
    STATUS(api.st_erase_path(handle, state.revision - 1, path, 1, 2.0), ST_STALE_REVISION);
    STATUS(api.st_erase_path(handle, state.revision, NULL, 1, 2.0), ST_INVALID_ARGUMENT);
    STATUS(api.st_erase_path(handle, state.revision, path, 0, 2.0), ST_INVALID_ARGUMENT);
    STATUS(api.st_erase_path(handle, state.revision, path, 1, 0.0), ST_INVALID_ARGUMENT);
    STATUS(api.st_erase_path(handle, state.revision, path, 1, 1e9 + 1.0), ST_INVALID_ARGUMENT);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 1);
    STATUS(api.st_erase_path(handle, state.revision, path, 1, 2.0), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 2 && state.can_undo == 1 && state.can_redo == 0);
    StStrokeInfo info;
    STATUS(api.st_get_stroke(handle, state.revision, 0, &info), ST_OK);
    REQUIRE(info.point_count == 2 && info.width == 2.0 && info.color == 0x11223344);
    REQUIRE(info.min_x == -1.0 && fabs(info.max_x - 4.0) < 1e-9);
    StSample cut[2];
    uint32_t written = 0;
    STATUS(api.st_read_points(handle, state.revision, 1, 0, cut, 2, &written), ST_OK);
    REQUIRE(written == 2 && fabs(cut[0].x - 7.0) < 1e-9 && cut[0].time_us == 700);
    /* M17 起切点同时置 bit1：压力位 + 切点位。 */
    REQUIRE((cut[0].flags & ST_FLAG_PRESSURE) != 0 && (cut[0].flags & ST_FLAG_CUT_END) != 0 && fabsf(cut[0].pressure - 0.7f) < 1e-6f);
    uint32_t index = 99, found = 99;
    STATUS(api.st_hit_test(handle, state.revision, 5.0, 0.0, 0.0, &index, &found), ST_OK);
    REQUIRE(found == 0);
    /* 一次手势只占一个撤销条目：撤销恢复原笔划，重做再次切分。 */
    STATUS(api.st_undo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 1);
    uint64_t before = state.revision;
    StPoint tangent[1] = {{5.0, 2.0}};
    STATUS(api.st_erase_path(handle, state.revision, tangent, 1, 2.0), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.revision == before && state.stroke_count == 1);
    STATUS(api.st_redo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 2);
    /* 整笔落在删除集合内则整笔消失。 */
    STATUS(api.st_erase_path(handle, state.revision, path, 1, 100.0), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 0);
    STATUS(api.st_undo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 2);
    /* 活动笔划期间拒绝。 */
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    StSample dot = {0.0, 50.0, 0, 0.0f, 0};
    STATUS(api.st_append(handle, &dot, 1), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_erase_path(handle, state.revision, path, 1, 2.0), ST_INVALID_STATE);
    STATUS(api.st_cancel(handle), ST_OK);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

/* 套索命中与批量删除：查询模式、容量不足、一次撤销、清空。 */
static int selection_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_SELECTION) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StSample lines[3][2] = {
        {{0.0, 0.0, 0, 0.0f, 0}, {10.0, 0.0, 1, 0.0f, 0}},
        {{100.0, 0.0, 0, 0.0f, 0}, {110.0, 0.0, 1, 0.0f, 0}},
        {{500.0, 0.0, 0, 0.0f, 0}, {510.0, 0.0, 1, 0.0f, 0}}
    };
    for (int i = 0; i < 3; i++) {
        STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
        STATUS(api.st_append(handle, lines[i], 2), ST_OK);
        STATUS(api.st_finish(handle), ST_OK);
    }
    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);
    StPoint lasso[4] = {{-20.0, -20.0}, {200.0, -20.0}, {200.0, 20.0}, {-20.0, 20.0}};

    /* 查询模式：不写数组，只回报所需数量。 */
    uint32_t written = 99, indices[8];
    for (int i = 0; i < 8; i++) indices[i] = 77;
    STATUS(api.st_lasso_hits(handle, state.revision, lasso, 4, NULL, 0, &written), ST_BUFFER_TOO_SMALL);
    REQUIRE(written == 2);
    STATUS(api.st_lasso_hits(handle, state.revision, lasso, 4, indices, 8, &written), ST_OK);
    REQUIRE(written == 2 && indices[0] == 0 && indices[1] == 1 && indices[2] == 77);
    STATUS(api.st_lasso_hits(handle, state.revision, lasso, 4, indices, 1, &written), ST_BUFFER_TOO_SMALL);
    REQUIRE(written == 2 && indices[0] == 0);
    STATUS(api.st_lasso_hits(handle, state.revision, lasso, 2, indices, 8, &written), ST_INVALID_ARGUMENT);
    STATUS(api.st_lasso_hits(handle, state.revision - 1, lasso, 4, indices, 8, &written), ST_STALE_REVISION);

    /* 批量删除：一次调用一个撤销条目。 */
    uint32_t duplicate[2] = {0, 0};
    STATUS(api.st_erase_indices(handle, state.revision, duplicate, 2), ST_INVALID_ARGUMENT);
    uint32_t selected[2] = {0, 1};
    STATUS(api.st_erase_indices(handle, state.revision, selected, 2), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 1 && state.can_redo == 0);
    STATUS(api.st_undo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 3);

    /* 活动笔划期间拒绝。 */
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    StSample active = {0.0, 30.0, 0, 0.0f, 0};
    STATUS(api.st_append(handle, &active, 1), ST_OK);
    STATUS(api.st_erase_indices(handle, state.revision, selected, 1), ST_INVALID_STATE);
    STATUS(api.st_clear(handle, state.revision), ST_INVALID_STATE);
    STATUS(api.st_cancel(handle), ST_OK);

    /* 清空一个条目，一次撤销全部恢复；空文档清空不递增 revision。 */
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_clear(handle, state.revision), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 0);
    STATUS(api.st_undo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 3);
    STATUS(api.st_clear(handle, state.revision), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    uint64_t before = state.revision;
    STATUS(api.st_clear(handle, state.revision), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.revision == before);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

/* 选区变换与复制粘贴：平移、缩放、剪贴板字节与格式 2 拒绝。 */
static int transform_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_TRANSFORM) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StSample first[2] = {{0.0, 0.0, 0, 0.0f, 0}, {10.0, 0.0, 1, 0.0f, 0}};
    StSample second[2] = {{100.0, 0.0, 0, 0.0f, 0}, {110.0, 0.0, 1, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0x11223344), ST_OK);
    STATUS(api.st_append(handle, first, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    STATUS(api.st_append(handle, second, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);

    /* 平移：被选中的笔划移动，未选中的不动，一次撤销可回退。 */
    StTransform shift = {1.0, 0.0, 0.0, 1.0, 10.0, 5.0};
    uint32_t index0 = 0;
    STATUS(api.st_transform_strokes(handle, state.revision, &index0, 1, &shift), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    StStrokeInfo info;
    STATUS(api.st_get_stroke(handle, state.revision, 0, &info), ST_OK);
    REQUIRE(info.min_x == 9.0 && info.min_y == 4.0 && info.width == 2.0);
    STATUS(api.st_get_stroke(handle, state.revision, 1, &info), ST_OK);
    REQUIRE(info.min_x == 99.0);
    STATUS(api.st_undo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_get_stroke(handle, state.revision, 0, &info), ST_OK);
    REQUIRE(info.min_x == -1.0);

    /* 等比缩放 2×：det = 4，线宽 ×2。 */
    StTransform twice = {2.0, 0.0, 0.0, 2.0, 0.0, 0.0};
    STATUS(api.st_transform_strokes(handle, state.revision, &index0, 1, &twice), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_get_stroke(handle, state.revision, 0, &info), ST_OK);
    REQUIRE(info.min_x == -2.0 && info.width == 4.0);
    STATUS(api.st_undo(handle), ST_OK);

    /* 退化矩阵与 NULL 都拒绝。 */
    StTransform flat = {1.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_transform_strokes(handle, state.revision, &index0, 1, &flat), ST_INVALID_ARGUMENT);
    STATUS(api.st_transform_strokes(handle, state.revision, &index0, 1, NULL), ST_INVALID_ARGUMENT);

    /* 复制：查询大小、取字节、粘贴回同一文档并置顶。 */
    uint32_t both[2] = {0, 1};
    uint32_t required = 0;
    STATUS(api.st_copy_strokes(handle, state.revision, both, 2, NULL, 0, &required), ST_BUFFER_TOO_SMALL);
    REQUIRE(required > 8);
    uint8_t *clipboard = malloc(required);
    REQUIRE(clipboard != NULL);
    STATUS(api.st_copy_strokes(handle, state.revision, both, 2, clipboard, required, &required), ST_OK);
    REQUIRE(memcmp(clipboard, "STRIAL01", 8) == 0);
    StTransform drop = {1.0, 0.0, 0.0, 1.0, 0.0, 200.0};
    STATUS(api.st_paste(handle, state.revision, clipboard, required, &drop), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 4);
    STATUS(api.st_get_stroke(handle, state.revision, 2, &info), ST_OK);
    REQUIRE(info.min_y == 199.0);
    STATUS(api.st_undo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 2);
    STATUS(api.st_redo(handle), ST_OK);

    /* 格式 2（整份文档）不能当剪贴板内容；跨文档粘贴可以。 */
    STATUS(api.st_set_page_id(handle, 7), ST_OK);
    uint32_t document_size = 0;
    STATUS(api.st_save(handle, NULL, 0, &document_size), ST_BUFFER_TOO_SMALL);
    uint8_t *document_bytes = malloc(document_size);
    REQUIRE(document_bytes != NULL);
    STATUS(api.st_save(handle, document_bytes, document_size, &document_size), ST_OK);
    REQUIRE(memcmp(document_bytes, "STRIAL02", 8) == 0);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_paste(handle, state.revision, document_bytes, document_size, NULL), ST_INVALID_DATA);
    free(document_bytes);
    StHandle other = 0;
    STATUS(api.st_create(&other), ST_OK);
    STATUS(api.st_get_state(other, &state), ST_OK);
    STATUS(api.st_paste(other, state.revision, clipboard, required, NULL), ST_OK);
    STATUS(api.st_get_state(other, &state), ST_OK);
    REQUIRE(state.stroke_count == 2);
    free(clipboard);
    STATUS(api.st_destroy(other), ST_OK);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

/* 形状规整：预览零副作用、直线 / 矩形 / 圆 / 箭头生成与退化拒绝。 */
static int shape_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_SHAPE) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StSample straight[3] = {{0.0, 0.0, 0, 0.0f, 0}, {5.0, 0.0, 500, 0.0f, 0}, {10.0, 0.0, 1000, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0x11223344), ST_OK);
    STATUS(api.st_append(handle, straight, 3), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);

    /* 预览：只测量，不改文档。 */
    StShapeInfo info;
    memset(&info, 0, sizeof(info));
    STATUS(api.st_regularize_stroke(handle, state.revision, 0, ST_SHAPE_LINE, 1, &info), ST_OK);
    REQUIRE(info.kind == ST_SHAPE_LINE && info.stroke_count == 1 && info.point_count == 2);
    REQUIRE(info.error < 1e-9);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 1);

    /* 实际替换：一个撤销条目。 */
    STATUS(api.st_regularize_stroke(handle, state.revision, 0, ST_SHAPE_LINE, 0, &info), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    StStrokeInfo stroke;
    STATUS(api.st_get_stroke(handle, state.revision, 0, &stroke), ST_OK);
    REQUIRE(stroke.point_count == 2 && stroke.width == 2.0 && stroke.color == 0x11223344);
    STATUS(api.st_undo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_get_stroke(handle, state.revision, 0, &stroke), ST_OK);
    REQUIRE(stroke.point_count == 3);

    /* 箭头：3 笔 6 点。 */
    StSample shaft[2] = {{0.0, 300.0, 0, 0.0f, 0}, {100.0, 300.0, 1000, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    STATUS(api.st_append(handle, shaft, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_regularize_stroke(handle, state.revision, 1, ST_SHAPE_ARROW, 0, &info), ST_OK);
    REQUIRE(info.stroke_count == 3 && info.point_count == 6);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    /* 原直笔划仍在 index 0，箭头展开成 3 笔：共 4 笔。 */
    REQUIRE(state.stroke_count == 4);

    /* 矩形 5 点闭合，圆 65 点闭合。 */
    StSample box[4] = {{0.0, 0.0, 0, 0.0f, 0}, {10.0, 0.0, 1, 0.0f, 0}, {10.0, 10.0, 2, 0.0f, 0}, {0.0, 10.0, 3, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    STATUS(api.st_append(handle, box, 4), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    uint32_t box_index = state.stroke_count - 1;
    STATUS(api.st_regularize_stroke(handle, state.revision, box_index, ST_SHAPE_RECTANGLE, 0, &info), ST_OK);
    REQUIRE(info.point_count == 5);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_regularize_stroke(handle, state.revision, box_index, ST_SHAPE_CIRCLE, 0, &info), ST_OK);
    REQUIRE(info.point_count == 65);

    /* 非法种类 / 非法 flags / 单点笔划。 */
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_regularize_stroke(handle, state.revision, 0, 99, 0, &info), ST_INVALID_ARGUMENT);
    STATUS(api.st_regularize_stroke(handle, state.revision, 0, ST_SHAPE_LINE, 2, &info), ST_INVALID_ARGUMENT);
    StSample dot = {5.0, 5.0, 0, 0.0f, 0};
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    STATUS(api.st_append(handle, &dot, 1), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_regularize_stroke(handle, state.revision, state.stroke_count - 1, ST_SHAPE_LINE, 0, &info), ST_INVALID_ARGUMENT);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

/* 视口旋转：90° 映射、往返、外接框、锚点缩放、适应窗口与非法输入。 */
static int viewport_ex_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_VIEWPORT_ROTATION) != 0);
    StViewportEx vp = {1.0, 1.5707963267948966, 0.0, 0.0, 0};
    StPoint page = {10.0, 0.0};
    StPoint view = {0.0, 0.0};
    STATUS(api.st_page_to_viewport_ex(&vp, &page, &view), ST_OK);
    REQUIRE(fabs(view.x) < 1e-9 && fabs(view.y - 10.0) < 1e-9);
    StPoint back = {0.0, 0.0};
    STATUS(api.st_viewport_to_page_ex(&vp, &view, &back), ST_OK);
    REQUIRE(fabs(back.x - 10.0) < 1e-9 && fabs(back.y) < 1e-9);

    /* 外接框：90° 时宽高互换。 */
    StBounds box = {0.0, 0.0, 100.0, 20.0};
    StBounds rotated;
    STATUS(api.st_bounds_page_to_viewport_ex(&vp, &box, &rotated), ST_OK);
    REQUIRE(fabs((rotated.max_x - rotated.min_x) - 20.0) < 1e-9);
    REQUIRE(fabs((rotated.max_y - rotated.min_y) - 100.0) < 1e-9);

    /* 线宽只随 scale。 */
    double width = 0.0;
    STATUS(api.st_width_page_to_viewport_ex(&vp, 6.0, &width), ST_OK);
    REQUIRE(fabs(width - 6.0) < 1e-9);
    STATUS(api.st_width_viewport_to_page_ex(&vp, 6.0, &width), ST_OK);
    REQUIRE(fabs(width - 6.0) < 1e-9);

    /* 以视口点为锚缩放：锚点下的页面点不动。 */
    StViewportEx tilted = {1.3, 0.6, 12.0, -8.0, 0};
    StPoint anchor = {240.0, 180.0};
    StPoint before;
    STATUS(api.st_viewport_to_page_ex(&tilted, &anchor, &before), ST_OK);
    StViewportEx zoomed;
    STATUS(api.st_viewport_ex_zoom_at(&tilted, &anchor, 1.8, &zoomed), ST_OK);
    StPoint after;
    STATUS(api.st_viewport_to_page_ex(&zoomed, &anchor, &after), ST_OK);
    REQUIRE(fabs(after.x - before.x) < 1e-9 && fabs(after.y - before.y) < 1e-9);
    REQUIRE(fabs(zoomed.scale - 2.34) < 1e-9);

    /* 适应窗口：90° 下页面中心落在视口中心。 */
    StBounds page_box = {0.0, 0.0, 800.0, 600.0};
    StViewportEx fitted;
    STATUS(api.st_viewport_ex_fit(&page_box, 1000.0, 800.0, 1.5707963267948966, 20.0, &fitted), ST_OK);
    REQUIRE(fabs(fitted.scale - 760.0 / 800.0) < 1e-9);
    StPoint center = {400.0, 300.0};
    StPoint center_view;
    STATUS(api.st_page_to_viewport_ex(&fitted, &center, &center_view), ST_OK);
    REQUIRE(fabs(center_view.x - 500.0) < 1e-9 && fabs(center_view.y - 400.0) < 1e-9);

    /* 非法输入不写输出。 */
    StViewportEx bad = {0.0, 0.0, 0.0, 0.0, 0};
    StPoint sentinel = {77.0, 88.0};
    STATUS(api.st_page_to_viewport_ex(&bad, &page, &sentinel), ST_INVALID_ARGUMENT);
    REQUIRE(sentinel.x == 77.0 && sentinel.y == 88.0);
    StViewportEx untouched = {9.0, 0.0, 0.0, 0.0, 0};
    STATUS(api.st_viewport_ex_zoom_at(&tilted, &anchor, 0.0, &untouched), ST_INVALID_ARGUMENT);
    REQUIRE(untouched.scale == 9.0);
    STATUS(api.st_viewport_ex_fit(&page_box, 100.0, 100.0, 0.0, 60.0, &untouched), ST_INVALID_ARGUMENT);
    return 0;
}

/* 预测笔迹：匀速外推、长度上限、空预测、非法选项与只读性。 */
static int predict_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_PREDICTION) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StPredictionOptions opts = {1000.0, 1000.0, 4, 0, {1.0, 1.0, 0, 0}};
    StBrushPoint points[8];
    uint32_t written = 99;
    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);

    /* 没有活动笔划：成功但零预测点。 */
    STATUS(api.st_predict(handle, state.revision, &opts, points, 8, &written), ST_OK);
    REQUIRE(written == 0);

    /* 匀速活动笔划：0.1 单位/微秒。 */
    StSample moving[3] = {{0.0, 0.0, 0, 0.0f, 0}, {50.0, 0.0, 500, 0.0f, 0}, {100.0, 0.0, 1000, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0x11223344), ST_OK);
    STATUS(api.st_append(handle, moving, 3), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    written = 99;
    STATUS(api.st_predict(handle, state.revision, &opts, points, 8, &written), ST_OK);
    REQUIRE(written == 4);
    REQUIRE(fabs(points[0].x - 125.0) < 1e-9 && fabs(points[3].x - 200.0) < 1e-9);
    REQUIRE(fabs(points[0].width - 2.0) < 1e-9);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.active_points == 3);

    /* 长度上限：总位移收缩到 10。 */
    StPredictionOptions capped = {1000.0, 10.0, 5, 0, {1.0, 1.0, 0, 0}};
    STATUS(api.st_predict(handle, state.revision, &capped, points, 8, &written), ST_OK);
    REQUIRE(written == 5 && fabs(points[4].x - 110.0) < 1e-9);

    /* 容量不足：回报所需数量，数组不动。 */
    points[0].x = 77.0;
    written = 99;
    STATUS(api.st_predict(handle, state.revision, &opts, points, 1, &written), ST_BUFFER_TOO_SMALL);
    REQUIRE(written == 4 && points[0].x == 77.0);

    /* 非法选项与过期 revision。 */
    StPredictionOptions zero_span = {0.0, 1000.0, 4, 0, {1.0, 1.0, 0, 0}};
    STATUS(api.st_predict(handle, state.revision, &zero_span, points, 8, &written), ST_INVALID_ARGUMENT);
    StPredictionOptions too_many = {1000.0, 1000.0, 65, 0, {1.0, 1.0, 0, 0}};
    STATUS(api.st_predict(handle, state.revision, &too_many, points, 8, &written), ST_INVALID_ARGUMENT);
    STATUS(api.st_predict(handle, state.revision - 1, &opts, points, 8, &written), ST_STALE_REVISION);

    /* 提交后预测为空，历史不受影响。 */
    STATUS(api.st_finish(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_predict(handle, state.revision, &opts, points, 8, &written), ST_OK);
    REQUIRE(written == 0);
    REQUIRE(state.can_undo == 1);
    STATUS(api.st_undo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 0);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

/* 逐点轴向：往返、默认值、非法值拒绝、格式 3 快照。 */
static int axes_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_STYLUS_AXES) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StSample samples[2] = {{0.0, 0.0, 0, 0.0f, 0}, {10.0, 0.0, 1000, 0.0f, 0}};
    StSampleAxes axes[2] = {{0.0f, 0.0f}, {0.75f, -2.0f}};
    STATUS(api.st_begin(handle, 2.0, 0x11223344), ST_OK);
    STATUS(api.st_append_axes(handle, samples, axes, 2), ST_OK);

    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);
    StSampleAxes read[2];
    uint32_t written = 0;
    STATUS(api.st_read_axes(handle, state.revision, 0, 0, read, 2, &written), ST_OK);
    REQUIRE(written == 2 && read[1].tilt == 0.75f && read[1].orientation == -2.0f);
    REQUIRE(fabsf(read[0].tilt) < 1e-6f);

    /* 非法轴向整批拒绝。 */
    StSampleAxes bad[1] = {{2.0f, 0.0f}};
    STATUS(api.st_append_axes(handle, samples, bad, 1), ST_INVALID_ARGUMENT);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.active_points == 2);

    /* 默认轴向：普通 append 写入 (0, 0)；时间必须非递减，接在 1000 之后。 */
    StSample plain[1] = {{0.0, 20.0, 2000, 0.0f, 0}};
    STATUS(api.st_append(handle, plain, 1), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    StSampleAxes zero[1];
    STATUS(api.st_read_axes(handle, state.revision, 0, 2, zero, 1, &written), ST_OK);
    REQUIRE(written == 1 && zero[0].tilt == 0.0f && zero[0].orientation == 0.0f);
    STATUS(api.st_finish(handle), ST_OK);

    /* 带轴向的文档存成格式 3。 */
    uint32_t required = 0;
    STATUS(api.st_save(handle, NULL, 0, &required), ST_BUFFER_TOO_SMALL);
    uint8_t *bytes = malloc(required);
    REQUIRE(bytes != NULL);
    STATUS(api.st_save(handle, bytes, required, &required), ST_OK);
    REQUIRE(memcmp(bytes, "STRIAL03", 8) == 0);
    StHandle other = 0;
    STATUS(api.st_create(&other), ST_OK);
    STATUS(api.st_load(other, bytes, required), ST_OK);
    STATUS(api.st_get_state(other, &state), ST_OK);
    STATUS(api.st_read_axes(other, state.revision, 0, 0, read, 2, &written), ST_OK);
    REQUIRE(written == 2 && read[1].tilt == 0.75f && read[1].orientation == -2.0f);
    free(bytes);
    STATUS(api.st_destroy(other), ST_OK);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

/* 文档边界与整份平移：空文档、并集、一次撤销、越界与活动笔划。 */
static int extent_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_PAGE_EXTENT) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);

    /* 空文档：found=0 且边界全零。 */
    StBounds bounds;
    uint32_t strokes = 99, found = 99;
    STATUS(api.st_document_bounds(handle, state.revision, &bounds, &strokes, &found), ST_OK);
    REQUIRE(found == 0 && strokes == 0);
    REQUIRE(bounds.min_x == 0.0 && bounds.max_y == 0.0);

    StSample first[2] = {{0.0, 0.0, 0, 0.0f, 0}, {10.0, 0.0, 10, 0.0f, 0}};
    StSample second[2] = {{100.0, 50.0, 0, 0.0f, 0}, {120.0, 60.0, 10, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    STATUS(api.st_append(handle, first, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    STATUS(api.st_begin(handle, 4.0, 0), ST_OK);
    STATUS(api.st_append(handle, second, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);

    /* 并集含笔宽：第二笔宽 4，右侧多 2。 */
    STATUS(api.st_document_bounds(handle, state.revision, &bounds, &strokes, &found), ST_OK);
    REQUIRE(found == 1 && strokes == 2);
    REQUIRE(bounds.min_x == -1.0 && bounds.min_y == -1.0);
    REQUIRE(bounds.max_x == 122.0 && bounds.max_y == 62.0);
    STATUS(api.st_document_bounds(handle, state.revision - 1, &bounds, &strokes, &found), ST_STALE_REVISION);

    /* 整份平移：一次撤销整体回退。 */
    double before_min_y = bounds.min_y;
    STATUS(api.st_translate_all(handle, state.revision, 0.0, 50.0), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_document_bounds(handle, state.revision, &bounds, &strokes, &found), ST_OK);
    REQUIRE(fabs(bounds.min_y - (before_min_y + 50.0)) < 1e-9);
    STATUS(api.st_undo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_document_bounds(handle, state.revision, &bounds, &strokes, &found), ST_OK);
    REQUIRE(fabs(bounds.min_y - before_min_y) < 1e-9);
    STATUS(api.st_redo(handle), ST_OK);

    /* 越界与活动笔划拒绝。 */
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_translate_all(handle, state.revision, 1e9, 0.0), ST_INVALID_ARGUMENT);
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    StSample active = {0.0, 0.0, 0, 0.0f, 0};
    STATUS(api.st_append(handle, &active, 1), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_translate_all(handle, state.revision, 1.0, 1.0), ST_INVALID_STATE);
    STATUS(api.st_cancel(handle), ST_OK);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

/* 笔型尺寸预置：25 个组合、递增、宽度换算与非法输入。 */
static int preset_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_BRUSH_PRESET) != 0);
    for (uint32_t kind = ST_BRUSH_PENCIL; kind <= ST_BRUSH_ERASER; kind++) {
        double previous = 0.0;
        for (uint32_t level = 1; level <= ST_BRUSH_LEVELS; level++) {
            double ratio = 0.0;
            STATUS(api.st_brush_preset(kind, level, &ratio), ST_OK);
            REQUIRE(ratio > 0.0 && ratio <= 1.0);
            REQUIRE(ratio > previous);
            previous = ratio;
        }
    }
    double ratio = 0.0, width = 0.0;
    STATUS(api.st_brush_preset(ST_BRUSH_PENCIL, 3, &ratio), ST_OK);
    REQUIRE(fabs(ratio - 0.26) < 1e-12);
    STATUS(api.st_brush_preset_width(ST_BRUSH_PENCIL, 3, 10.0, &width), ST_OK);
    REQUIRE(fabs(width - 2.6) < 1e-12);
    STATUS(api.st_brush_preset_width(ST_BRUSH_MARKER, 5, 1e6, &width), ST_OK);
    REQUIRE(fabs(width - 750000.0) < 1e-9);

    /* 非法输入不写输出。 */
    ratio = 99.0; width = 99.0;
    STATUS(api.st_brush_preset(0, 1, &ratio), ST_INVALID_ARGUMENT);
    STATUS(api.st_brush_preset(ST_BRUSH_PENCIL, 6, &ratio), ST_INVALID_ARGUMENT);
    STATUS(api.st_brush_preset_width(ST_BRUSH_PENCIL, 1, 0.0, &width), ST_INVALID_ARGUMENT);
    STATUS(api.st_brush_preset_width(ST_BRUSH_PENCIL, 1, 1e6 + 1.0, &width), ST_INVALID_ARGUMENT);
    STATUS(api.st_brush_preset(ST_BRUSH_PENCIL, 1, NULL), ST_INVALID_ARGUMENT);
    REQUIRE(ratio == 99.0 && width == 99.0);
    return 0;
}

/* 点间距重采样：数量、位置、末尾点、容量不足与非法参数。 */
static int resample_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_RESAMPLE) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StSample line[2] = {{0.0, 0.0, 0, 0.0f, 0}, {10.0, 0.0, 100, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0x11223344), ST_OK);
    STATUS(api.st_append(handle, line, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);

    StResampleOptions opts = {0.5, {1.0, 1.0, 0, 0}, 0};
    uint32_t written = 99;
    STATUS(api.st_resample_stroke(handle, state.revision, 0, &opts, NULL, 0, &written), ST_BUFFER_TOO_SMALL);
    REQUIRE(written == 11);

    StBrushPoint points[11];
    STATUS(api.st_resample_stroke(handle, state.revision, 0, &opts, points, 11, &written), ST_OK);
    REQUIRE(written == 11);
    REQUIRE(fabs(points[0].x) < 1e-9 && fabs(points[5].x - 5.0) < 1e-9 && fabs(points[10].x - 10.0) < 1e-9);
    REQUIRE(fabs(points[10].width - 2.0) < 1e-9);

    /* 容量不足不写数组。 */
    points[0].x = 77.0;
    STATUS(api.st_resample_stroke(handle, state.revision, 0, &opts, points, 3, &written), ST_BUFFER_TOO_SMALL);
    REQUIRE(written == 11 && points[0].x == 77.0);

    /* 非法参数。 */
    StResampleOptions bad = {0.0, {1.0, 1.0, 0, 0}, 0};
    STATUS(api.st_resample_stroke(handle, state.revision, 0, &bad, points, 11, &written), ST_INVALID_ARGUMENT);
    STATUS(api.st_resample_stroke(handle, state.revision - 1, 0, &opts, points, 11, &written), ST_STALE_REVISION);
    STATUS(api.st_resample_stroke(handle, state.revision, 9, &opts, points, 11, &written), ST_INVALID_ARGUMENT);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

/* 预测刷新率：刷新率 0 与 M10 同参一致、240 Hz 压缩时间窗、非法值拒绝。 */
static int predict_ex_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_PREDICT_REFRESH) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StSample moving[3] = {{0.0, 0.0, 0, 0.0f, 0}, {50.0, 0.0, 500, 0.0f, 0}, {100.0, 0.0, 1000, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0x11223344), ST_OK);
    STATUS(api.st_append(handle, moving, 3), ST_OK);
    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);

    StPredictionOptions base = {1000.0, 10000.0, 4, 0, {1.0, 1.0, 0, 0}};
    StPredictionOptionsEx ex_zero = {1000.0, 10000.0, 4, 0, {1.0, 1.0, 0, 0}, 0.0};
    StBrushPoint legacy[4], extended[4];
    uint32_t written_a = 0, written_b = 0;
    STATUS(api.st_predict(handle, state.revision, &base, legacy, 4, &written_a), ST_OK);
    STATUS(api.st_predict_ex(handle, state.revision, &ex_zero, extended, 4, &written_b), ST_OK);
    REQUIRE(written_a == written_b && written_a == 4);
    for (uint32_t i = 0; i < 4; i++) {
        REQUIRE(fabs(legacy[i].x - extended[i].x) < 1e-9);
        REQUIRE(fabs(legacy[i].width - extended[i].width) < 1e-9);
    }

    /* 16 ms 窗与 240 Hz 一帧对比。 */
    StPredictionOptionsEx ex_long = {16000.0, 10000.0, 4, 0, {1.0, 1.0, 0, 0}, 0.0};
    StPredictionOptionsEx ex_frame = {16000.0, 10000.0, 4, 0, {1.0, 1.0, 0, 0}, 240.0};
    STATUS(api.st_predict_ex(handle, state.revision, &ex_long, legacy, 4, &written_a), ST_OK);
    STATUS(api.st_predict_ex(handle, state.revision, &ex_frame, extended, 4, &written_b), ST_OK);
    REQUIRE(fabs(legacy[3].x - 1700.0) < 1e-6);
    REQUIRE(fabs(extended[3].x - 516.6666667) < 1e-6);
    REQUIRE(extended[3].x < legacy[3].x);

    /* 非法刷新率。 */
    StPredictionOptionsEx bad = {16000.0, 10000.0, 4, 0, {1.0, 1.0, 0, 0}, -1.0};
    STATUS(api.st_predict_ex(handle, state.revision, &bad, extended, 4, &written_b), ST_INVALID_ARGUMENT);
    StPredictionOptionsEx too_fast = {16000.0, 10000.0, 4, 0, {1.0, 1.0, 0, 0}, 10001.0};
    STATUS(api.st_predict_ex(handle, state.revision, &too_fast, extended, 4, &written_b), ST_INVALID_ARGUMENT);
    STATUS(api.st_predict_ex(handle, state.revision - 1, &ex_frame, extended, 4, &written_b), ST_STALE_REVISION);
    STATUS(api.st_cancel(handle), ST_OK);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

/* 原子剪切：查询不剪切、剪贴板可粘贴、一次撤销整体恢复。 */
static int cut_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_ATOMIC_CUT) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StSample first[2] = {{0.0, 0.0, 0, 0.0f, 0}, {10.0, 0.0, 10, 0.0f, 0}};
    StSample second[2] = {{0.0, 100.0, 0, 0.0f, 0}, {10.0, 100.0, 10, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    STATUS(api.st_append(handle, first, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    STATUS(api.st_append(handle, second, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);

    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);
    uint32_t target = 0;
    uint32_t required = 0;
    STATUS(api.st_cut_strokes(handle, state.revision, &target, 1, NULL, 0, &required), ST_BUFFER_TOO_SMALL);
    REQUIRE(required > 8);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 2); /* 查询模式没有剪切 */

    uint8_t *bytes = malloc(required);
    REQUIRE(bytes != NULL);
    uint32_t written = 0;
    STATUS(api.st_cut_strokes(handle, state.revision, &target, 1, bytes, required, &written), ST_OK);
    REQUIRE(written == required);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 1);

    /* 一次撤销整体恢复。 */
    STATUS(api.st_undo(handle), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 2);

    /* 剪贴板内容能粘贴回原几何。 */
    STATUS(api.st_paste(handle, state.revision, bytes, written, NULL), ST_OK);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 3);
    StStrokeInfo info;
    STATUS(api.st_get_stroke(handle, state.revision, 2, &info), ST_OK);
    REQUIRE(fabs(info.min_y - (-1.0)) < 1e-9);

    /* 非法输入不改文档。 */
    STATUS(api.st_get_state(handle, &state), ST_OK);
    STATUS(api.st_cut_strokes(handle, state.revision, &target, 0, bytes, required, &written), ST_INVALID_ARGUMENT);
    uint32_t out_of_range = 99;
    STATUS(api.st_cut_strokes(handle, state.revision, &out_of_range, 1, bytes, required, &written), ST_INVALID_ARGUMENT);
    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 3);
    free(bytes);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

/* 擦除切点标记：切出来的端点带 bit1，原始端点不带，快照往返保留。 */
static int cut_mark_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_CUT_MARK) != 0);
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StSample line[2] = {{0.0, 0.0, 0, 0.0f, 0}, {10.0, 0.0, 100, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0x11223344), ST_OK);
    STATUS(api.st_append(handle, line, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);
    StState state;
    STATUS(api.st_get_state(handle, &state), ST_OK);
    StPoint path = {5.0, 0.0};
    STATUS(api.st_erase_path(handle, state.revision, &path, 1, 2.0), ST_OK);

    STATUS(api.st_get_state(handle, &state), ST_OK);
    REQUIRE(state.stroke_count == 2);
    StSample read[4];
    uint32_t written = 0;
    StStrokeInfo info;
    STATUS(api.st_get_stroke(handle, state.revision, 0, &info), ST_OK);
    STATUS(api.st_read_points(handle, state.revision, 0, 0, read, info.point_count, &written), ST_OK);
    REQUIRE((read[0].flags & ST_FLAG_CUT_END) == 0);
    REQUIRE((read[written - 1].flags & ST_FLAG_CUT_END) != 0);
    STATUS(api.st_get_stroke(handle, state.revision, 1, &info), ST_OK);
    STATUS(api.st_read_points(handle, state.revision, 1, 0, read, info.point_count, &written), ST_OK);
    REQUIRE((read[0].flags & ST_FLAG_CUT_END) != 0);
    REQUIRE((read[written - 1].flags & ST_FLAG_CUT_END) == 0);

    /* 标记不需要新快照格式。 */
    uint32_t required = 0;
    STATUS(api.st_save(handle, NULL, 0, &required), ST_BUFFER_TOO_SMALL);
    uint8_t *bytes = malloc(required);
    REQUIRE(bytes != NULL);
    STATUS(api.st_save(handle, bytes, required, &required), ST_OK);
    REQUIRE(memcmp(bytes, "STRIAL01", 8) == 0);
    free(bytes);

    /* 写入通道拒绝伪造的切点位。 */
    STATUS(api.st_begin(handle, 2.0, 0), ST_OK);
    StSample forged = {0.0, 0.0, 0, 0.0f, ST_FLAG_CUT_END};
    STATUS(api.st_append(handle, &forged, 1), ST_INVALID_ARGUMENT);
    STATUS(api.st_cancel(handle), ST_OK);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

/* 宿主内存分配：对齐、越界、释放容错，并用它跑一次 st_save。 */
static int alloc_smoke(void) {
    REQUIRE((api.st_features() & ST_FEATURE_HOST_ALLOC) != 0);

    uint8_t *block = api.st_alloc(64);
    REQUIRE(block != NULL);
    REQUIRE(((uintptr_t)block % 8) == 0);
    memset(block, 0xAB, 64);
    REQUIRE(block[0] == 0xAB && block[63] == 0xAB);
    api.st_free(block, 64);

    /* 非法尺寸返回 NULL；释放 NULL / 尺寸 0 不崩。 */
    REQUIRE(api.st_alloc(0) == NULL);
    REQUIRE(api.st_alloc(64u * 1024u * 1024u + 1u) == NULL);
    api.st_free(NULL, 16);

    /* 真用途：把快照写进宿主申请的缓冲区。 */
    StHandle handle = 0;
    STATUS(api.st_create(&handle), ST_OK);
    StSample points[2] = {{0.0, 0.0, 0, 0.0f, 0}, {10.0, 0.0, 10, 0.0f, 0}};
    STATUS(api.st_begin(handle, 2.0, 0x11223344), ST_OK);
    STATUS(api.st_append(handle, points, 2), ST_OK);
    STATUS(api.st_finish(handle), ST_OK);

    uint32_t required = 0;
    STATUS(api.st_save(handle, NULL, 0, &required), ST_BUFFER_TOO_SMALL);
    uint8_t *snapshot = api.st_alloc(required);
    REQUIRE(snapshot != NULL);
    STATUS(api.st_save(handle, snapshot, required, &required), ST_OK);
    REQUIRE(memcmp(snapshot, "STRIAL", 6) == 0);
    api.st_free(snapshot, required);
    STATUS(api.st_destroy(handle), ST_OK);
    return 0;
}

int main(int argc, char **argv) {
#ifdef ST_STATIC
    if (argc != 2) { fprintf(stderr, "usage: smoke SNAPSHOT_PATH\n"); return 2; }
    const char *snapshot_path = argv[1];
    if (load_api()) { return 1; }
#else
    if (argc != 3) { fprintf(stderr, "usage: smoke ABS_LIBRARY SNAPSHOT_PATH\n"); return 2; }
    const char *snapshot_path = argv[2];
    if (load_api(argv[1])) { return 1; }
#endif
    REQUIRE(api.st_abi_version() == 1);
    STATUS(api.st_create(NULL), ST_INVALID_ARGUMENT);
    StHandle first = 0;
    STATUS(api.st_create(&first), ST_OK);
    REQUIRE(first != 0);
    STATUS(api.st_begin(first, 2.0, 0x11223344), ST_OK);
    StSample samples[2] = {{0.0, 1.0, 10, 0.0f, 0}, {2.0, -1.0, 20, 0.5f, 1}};
    STATUS(api.st_append(first, samples, 2), ST_OK);
    StState state;
    STATUS(api.st_get_state(first, &state), ST_OK);
    REQUIRE(state.has_active == 1 && state.active_points == 2 && state.stroke_count == 0);
    StStrokeInfo info;
    STATUS(api.st_get_stroke(first, state.revision, 0, &info), ST_OK);
    REQUIRE(info.min_x == -1.0 && info.min_y == -2.0 && info.max_x == 3.0 && info.max_y == 2.0);
    StSample invalid = {NAN, 0.0, 30, 0.0f, 0};
    STATUS(api.st_append(first, &invalid, 1), ST_INVALID_ARGUMENT);
    STATUS(api.st_get_stroke(first, state.revision, 0, &info), ST_OK);
    REQUIRE(info.point_count == 2);
    uint32_t required = 0;
    STATUS(api.st_save(first, NULL, 0, &required), ST_INVALID_STATE);
    STATUS(api.st_finish(first), ST_OK);
    STATUS(api.st_get_stroke(first, state.revision, 0, &info), ST_STALE_REVISION);
    STATUS(api.st_save(first, NULL, 0, &required), ST_BUFFER_TOO_SMALL);
    REQUIRE(required == 96);
    uint8_t *bytes = malloc(required);
    REQUIRE(bytes != NULL);
    memset(bytes, 0xaa, required);
    STATUS(api.st_save(first, bytes, required - 1, &required), ST_BUFFER_TOO_SMALL);
    REQUIRE(bytes[0] == 0xaa && bytes[95] == 0xaa);
    STATUS(api.st_save(first, bytes, required, &required), ST_OK);
    FILE *file = fopen(snapshot_path, "wb");
    REQUIRE(file != NULL);
    REQUIRE(fwrite(bytes, 1, required, file) == required);
    REQUIRE(fclose(file) == 0);
    STATUS(api.st_destroy(first), ST_OK);
    STATUS(api.st_get_state(first, &state), ST_INVALID_HANDLE);
    memset(bytes, 0, required);
    file = fopen(snapshot_path, "rb");
    REQUIRE(file != NULL);
    REQUIRE(fread(bytes, 1, required, file) == required);
    REQUIRE(fgetc(file) == EOF);
    REQUIRE(fclose(file) == 0);
    StHandle second = 0;
    STATUS(api.st_create(&second), ST_OK);
    REQUIRE(second != first);
    STATUS(api.st_load(second, bytes, required), ST_OK);
    STATUS(api.st_get_state(second, &state), ST_OK);
    REQUIRE(state.stroke_count == 1 && state.has_active == 0 && state.can_redo == 0);
    STATUS(api.st_get_stroke(second, state.revision, 0, &info), ST_OK);
    REQUIRE(info.width == 2.0 && info.color == 0x11223344 && info.point_count == 2);
    StSample output[2];
    uint32_t written = 99;
    STATUS(api.st_read_points(second, state.revision, 0, 0, output, 2, &written), ST_OK);
    REQUIRE(written == 2 && memcmp(output, samples, sizeof(samples)) == 0);
    bytes[0] ^= 1;
    STATUS(api.st_load(second, bytes, required), ST_INVALID_DATA);
    STATUS(api.st_get_stroke(second, state.revision, 0, &info), ST_OK);
    free(bytes);
    STATUS(api.st_undo(second), ST_OK);
    STATUS(api.st_begin(second, 1.0, 0xff0000ff), ST_OK);
    STATUS(api.st_append(second, samples, 1), ST_OK);
    STATUS(api.st_cancel(second), ST_OK);
    STATUS(api.st_redo(second), ST_OK);
    STATUS(api.st_begin(second, 3.0, 0x00ff00ff), ST_OK);
    STATUS(api.st_append(second, samples, 2), ST_OK);
    STATUS(api.st_finish(second), ST_OK);
    STATUS(api.st_get_state(second, &state), ST_OK);
    REQUIRE(state.stroke_count == 2);
    STATUS(api.st_destroy(second), ST_OK);
    STATUS(api.st_destroy(second), ST_INVALID_HANDLE);
    if (brush_smoke()) { return 1; }
    if (viewport_smoke()) { return 1; }
    if (hit_erase_smoke()) { return 1; }
    if (alloc_smoke()) { return 1; }
    if (cut_mark_smoke()) { return 1; }
    if (cut_smoke()) { return 1; }
    if (predict_ex_smoke()) { return 1; }
    if (resample_smoke()) { return 1; }
    if (preset_smoke()) { return 1; }
    if (extent_smoke()) { return 1; }
    if (axes_smoke()) { return 1; }
    if (predict_smoke()) { return 1; }
    if (viewport_ex_smoke()) { return 1; }
    if (shape_smoke()) { return 1; }
    if (transform_smoke()) { return 1; }
    if (selection_smoke()) { return 1; }
    if (partial_erase_smoke()) { return 1; }
    printf("native smoke: %u checks passed\n", checks);
    return 0;
}
