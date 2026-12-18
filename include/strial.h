#ifndef STRIAL_H
#define STRIAL_H
#include <stdint.h>

#if defined(_WIN32)
#define ST_CALL __cdecl
#else
#define ST_CALL
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* 实验 ABI；缓冲区、状态和快照语义参 spec/M0.md。 */
typedef uint64_t StHandle;
typedef uint32_t StStatus;
enum {
    ST_OK = 0, ST_INVALID_ARGUMENT = 1, ST_INVALID_HANDLE = 2,
    ST_INVALID_STATE = 3, ST_BUFFER_TOO_SMALL = 4, ST_STALE_REVISION = 5,
    ST_INVALID_DATA = 6, ST_UNSUPPORTED_VERSION = 7, ST_LIMIT_EXCEEDED = 8,
    ST_INTERNAL = 9
};
typedef struct StSample {
    double x, y;
    uint64_t time_us;
    float pressure;
    uint32_t flags;            /* 位域：bit0 压力、bit1 擦除切点（M17） */
} StSample;
typedef struct StState {
    uint64_t revision;
    uint32_t stroke_count, active_points, has_active, can_undo, can_redo;
    uint32_t reserved;
} StState;
typedef struct StStrokeInfo {
    double width, min_x, min_y, max_x, max_y;
    uint32_t color, point_count, active, reserved;
} StStrokeInfo;

uint32_t ST_CALL st_abi_version(void);
uint64_t ST_CALL st_features(void);
StStatus ST_CALL st_create(StHandle *out_handle);
StStatus ST_CALL st_destroy(StHandle handle);
StStatus ST_CALL st_begin(StHandle handle, double width, uint32_t color);
StStatus ST_CALL st_append(StHandle handle, const StSample *samples, uint32_t count);
StStatus ST_CALL st_finish(StHandle handle);
StStatus ST_CALL st_cancel(StHandle handle);
StStatus ST_CALL st_undo(StHandle handle);
StStatus ST_CALL st_redo(StHandle handle);
StStatus ST_CALL st_get_state(StHandle handle, StState *out_state);
StStatus ST_CALL st_get_stroke(StHandle handle, uint64_t revision,
    uint32_t index, StStrokeInfo *out_info);
StStatus ST_CALL st_read_points(StHandle handle, uint64_t revision,
    uint32_t index, uint32_t start, StSample *out_points, uint32_t capacity,
    uint32_t *out_written);
StStatus ST_CALL st_save(StHandle handle, uint8_t *out_data,
    uint32_t capacity, uint32_t *out_required);
StStatus ST_CALL st_load(StHandle handle, const uint8_t *data, uint32_t length);

/* M2 派生几何；参数、采样滞后与宿主配置保存责任参 spec/M2.md。 */
typedef struct StBrushOptions {
    double alpha, min_width_ratio;
    uint32_t pressure_enabled, reserved;
} StBrushOptions;
typedef struct StBrushPoint {
    double x, y, width;
} StBrushPoint;
#define ST_FEATURE_BRUSH_GEOMETRY UINT64_C(1)
StStatus ST_CALL st_read_brush_points(StHandle handle, uint64_t revision,
    uint32_t index, uint32_t start, const StBrushOptions *options,
    StBrushPoint *out_points, uint32_t capacity, uint32_t *out_written);

/* M3 页面标识与视口；映射、页面域与快照格式参 spec/M3.md。
   视口是宿主保留的显示配置，不入快照；DPI 计入 scale。 */
#define ST_FEATURE_PAGE_VIEWPORT UINT64_C(2)
#define ST_FEATURE_HIT_ERASE UINT64_C(4)
typedef struct StViewport {
    double scale, offset_x, offset_y;
    uint32_t reserved;
} StViewport;
typedef struct StPoint {
    double x, y;
} StPoint;
typedef struct StBounds {
    double min_x, min_y, max_x, max_y;
} StBounds;
/* 页面标识为宿主选择的稳定键，0 表示未设置。 */
StStatus ST_CALL st_get_page_id(StHandle handle, uint64_t *out_page_id);
StStatus ST_CALL st_set_page_id(StHandle handle, uint64_t page_id);
/* 视口 <-> 页面纯函数：viewport = page * scale + offset；线宽按 scale 缩放。 */
StStatus ST_CALL st_page_to_viewport(const StViewport *viewport,
    const StPoint *in, StPoint *out);
StStatus ST_CALL st_viewport_to_page(const StViewport *viewport,
    const StPoint *in, StPoint *out);
StStatus ST_CALL st_width_page_to_viewport(const StViewport *viewport,
    double width, double *out_width);
StStatus ST_CALL st_width_viewport_to_page(const StViewport *viewport,
    double width, double *out_width);
StStatus ST_CALL st_bounds_page_to_viewport(const StViewport *viewport,
    const StBounds *in, StBounds *out);

/* M4 命中测试与整笔擦除；语义参 spec/M4.md。 */
StStatus ST_CALL st_hit_test(StHandle handle, uint64_t revision,
    double x, double y, double tolerance,
    uint32_t *out_index, uint32_t *out_found);
StStatus ST_CALL st_erase_stroke(StHandle handle, uint64_t revision,
    uint32_t index);

/* M5 局部擦除；路径、半径与切分语义参 spec/M5.md。 */
#define ST_FEATURE_PARTIAL_ERASE UINT64_C(8)
StStatus ST_CALL st_erase_path(StHandle handle, uint64_t revision,
    const StPoint *path, uint32_t count, double radius);

/* M6 套索命中与批量删除；多边形判定与索引规则参 spec/M6.md。
   套索命中是只读查询；引擎不保存选区，高亮与选中态由宿主保留。 */
#define ST_FEATURE_SELECTION UINT64_C(16)
StStatus ST_CALL st_lasso_hits(StHandle handle, uint64_t revision,
    const StPoint *path, uint32_t count,
    uint32_t *out_indices, uint32_t capacity, uint32_t *out_written);
StStatus ST_CALL st_erase_indices(StHandle handle, uint64_t revision,
    const uint32_t *indices, uint32_t count);
StStatus ST_CALL st_clear(StHandle handle, uint64_t revision);

/* M7 选区变换与复制粘贴；矩阵语义与剪贴板格式参 spec/M7.md。
   复制产出格式 1 快照字节，粘贴只接受该格式。 */
#define ST_FEATURE_TRANSFORM UINT64_C(32)
typedef struct StTransform {
    double m00, m01, m10, m11, dx, dy;
} StTransform;
StStatus ST_CALL st_transform_strokes(StHandle handle, uint64_t revision,
    const uint32_t *indices, uint32_t count, const StTransform *transform);
StStatus ST_CALL st_copy_strokes(StHandle handle, uint64_t revision,
    const uint32_t *indices, uint32_t count,
    uint8_t *out_data, uint32_t capacity, uint32_t *out_required);
StStatus ST_CALL st_paste(StHandle handle, uint64_t revision,
    const uint8_t *data, uint32_t length, const StTransform *transform);

/* M8 形状规整；种类、残差与预览模式参 spec/M8.md。
   flags bit 0 = 只测量不替换（预览）；残差由宿主决定是否采纳。 */
#define ST_FEATURE_SHAPE UINT64_C(64)
enum {
    ST_SHAPE_LINE = 1, ST_SHAPE_RECTANGLE = 2, ST_SHAPE_CIRCLE = 3, ST_SHAPE_ARROW = 4
};
typedef struct StShapeInfo {
    uint32_t kind, stroke_count, point_count, reserved;
    double error;
} StShapeInfo;
StStatus ST_CALL st_regularize_stroke(StHandle handle, uint64_t revision,
    uint32_t index, uint32_t kind, uint32_t flags, StShapeInfo *out_info);

/* M9 带旋转的视口与视口辅助；语义参 spec/M9.md。
   旧 StViewport 与下面五个旧导出等价于 angle = 0，语义不变。 */
#define ST_FEATURE_VIEWPORT_ROTATION UINT64_C(128)
typedef struct StViewportEx {
    double scale, angle, offset_x, offset_y;
    uint32_t reserved;
} StViewportEx;
StStatus ST_CALL st_page_to_viewport_ex(const StViewportEx *viewport,
    const StPoint *in, StPoint *out);
StStatus ST_CALL st_viewport_to_page_ex(const StViewportEx *viewport,
    const StPoint *in, StPoint *out);
StStatus ST_CALL st_width_page_to_viewport_ex(const StViewportEx *viewport,
    double width, double *out_width);
StStatus ST_CALL st_width_viewport_to_page_ex(const StViewportEx *viewport,
    double width, double *out_width);
StStatus ST_CALL st_bounds_page_to_viewport_ex(const StViewportEx *viewport,
    const StBounds *in, StBounds *out);
/* 以视口点为锚缩放：锚点下的页面点保持不变。 */
StStatus ST_CALL st_viewport_ex_zoom_at(const StViewportEx *viewport,
    const StPoint *anchor, double factor, StViewportEx *out_viewport);
/* 让页面边界适配视口矩形：按旋转后的外接框等比缩放并居中。 */
StStatus ST_CALL st_viewport_ex_fit(const StBounds *page_bounds,
    double view_width, double view_height, double angle, double padding,
    StViewportEx *out_viewport);

/* M18 宿主内存分配：给不能自己 malloc 的宿主（如 WebAssembly）用，参 spec/M18.md。 */
#define ST_FEATURE_HOST_ALLOC UINT64_C(65536)
uint8_t *ST_CALL st_alloc(uint32_t size);
void ST_CALL st_free(uint8_t *pointer, uint32_t size);

/* M17 擦除切点标记：StSample.flags 为位域（bit0 压力、bit1 切点），参 spec/M17.md。 */
#define ST_FEATURE_CUT_MARK UINT64_C(32768)
#define ST_FLAG_PRESSURE UINT32_C(1)
#define ST_FLAG_CUT_END UINT32_C(2)

/* M20 宿主身份：0 为未提供；下标不是持久身份。 */
#define ST_FEATURE_STROKE_IDENTITY UINT64_C(131072)
typedef struct StStrokeId { uint64_t high, low; } StStrokeId;
StStatus ST_CALL st_begin_with_id(StHandle handle, double width, uint32_t color,
    const StStrokeId *id);
StStatus ST_CALL st_read_stroke_id(StHandle handle, uint64_t revision, uint32_t index,
    StStrokeId *out_id);
StStatus ST_CALL st_set_stroke_id(StHandle handle, uint64_t revision, uint32_t index,
    const StStrokeId *id);

/* M16 原子剪切：编码剪贴板 + 同一个撤销条目内删除选区，参 spec/M16.md。 */
#define ST_FEATURE_ATOMIC_CUT UINT64_C(16384)
StStatus ST_CALL st_cut_strokes(StHandle handle, uint64_t revision,
    const uint32_t *indices, uint32_t count,
    uint8_t *out_bytes, uint32_t capacity, uint32_t *out_written);

/* M15 预测的刷新率输入；M10 的结构与签名不变，参 spec/M15.md。 */
#define ST_FEATURE_PREDICT_REFRESH UINT64_C(8192)
typedef struct StPredictionOptionsEx {
    double horizon_us, max_distance;
    uint32_t count, reserved;
    StBrushOptions brush;
    double refresh_rate_hz; /* 0 = 未提供；> 0 时有效窗 = min(horizon_us, 1e6/刷新率) */
} StPredictionOptionsEx;
StStatus ST_CALL st_predict_ex(StHandle handle, uint64_t revision,
    const StPredictionOptionsEx *options,
    StBrushPoint *out_points, uint32_t capacity, uint32_t *out_written);

/* M14 按笔宽的点间距重采样；只读派生，参 spec/M14.md。 */
#define ST_FEATURE_RESAMPLE UINT64_C(4096)
typedef struct StResampleOptions {
    double spacing_ratio; /* 间距 = 笔宽 × 该比例，必须有限且 > 0 */
    StBrushOptions brush; /* 决定输出点的逐点笔宽 */
    uint32_t reserved;    /* 必须为 0 */
} StResampleOptions;
StStatus ST_CALL st_resample_stroke(StHandle handle, uint64_t revision, uint32_t index,
    const StResampleOptions *options,
    StBrushPoint *out_points, uint32_t capacity, uint32_t *out_written);

/* M13 笔型尺寸预置；数值是引擎自有的默认分档，参 spec/M13.md。 */
#define ST_FEATURE_BRUSH_PRESET UINT64_C(2048)
#define ST_BRUSH_LEVELS 5
enum {
    ST_BRUSH_PENCIL = 1, ST_BRUSH_MARKER = 2, ST_BRUSH_BALLPEN = 3,
    ST_BRUSH_PEN = 4, ST_BRUSH_ERASER = 5
};
StStatus ST_CALL st_brush_preset(uint32_t kind, uint32_t level, double *out_ratio);
StStatus ST_CALL st_brush_preset_width(uint32_t kind, uint32_t level,
    double max_width, double *out_width);

/* M12 文档边界与整份平移；页面尺寸归属参 spec/M12.md。 */
#define ST_FEATURE_PAGE_EXTENT UINT64_C(1024)
StStatus ST_CALL st_document_bounds(StHandle handle, uint64_t revision,
    StBounds *out_bounds, uint32_t *out_strokes, uint32_t *out_found);
StStatus ST_CALL st_translate_all(StHandle handle, uint64_t revision,
    double dx, double dy);

/* M11 逐点轴向（倾斜 / 朝向）；值域、传播与格式 3 参 spec/M11.md。 */
#define ST_FEATURE_STYLUS_AXES UINT64_C(512)
typedef struct StSampleAxes {
    float tilt;        /* 弧度，[0, π/2]，0 表示垂直或未提供 */
    float orientation; /* 弧度，[-π, π] */
} StSampleAxes;
StStatus ST_CALL st_append_axes(StHandle handle, const StSample *samples,
    const StSampleAxes *axes, uint32_t count);
StStatus ST_CALL st_read_axes(StHandle handle, uint64_t revision, uint32_t index,
    uint32_t start, StSampleAxes *out_axes, uint32_t capacity, uint32_t *out_written);

/* M10 预测笔迹；模型、上限与宿主责任参 spec/M10.md。预测不是文档内容。 */
#define ST_FEATURE_PREDICTION UINT64_C(256)
typedef struct StPredictionOptions {
    double horizon_us, max_distance;
    uint32_t count, reserved;
    StBrushOptions brush;
} StPredictionOptions;
StStatus ST_CALL st_predict(StHandle handle, uint64_t revision,
    const StPredictionOptions *options,
    StBrushPoint *out_points, uint32_t capacity, uint32_t *out_written);
#ifdef __cplusplus
}
#endif
#endif
