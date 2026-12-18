#!/usr/bin/env bash
# 独立宿主验收：把 SDK tar 解到无源码目录，校验 SHA-256，用 cc 编译冒烟示例并动态加载运行。
# 用法：tools/verify-sdk.sh <sdk.tar> [工作目录]（默认 artifacts/sdk-verify-<随机后缀>）。
set -euo pipefail

project_root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
if [[ $# -lt 1 ]]; then
    echo "用法：tools/verify-sdk.sh <sdk.tar> [工作目录]" >&2
    exit 2
fi
archive=$(cd -- "$(dirname -- "$1")" && pwd)/$(basename -- "$1")
if [[ ! -f $archive ]]; then
    echo "verify-sdk: 找不到包 $archive。" >&2
    exit 1
fi

suffix=$(od -An -N4 -tx4 /dev/urandom | tr -d ' \n')
default_work=$project_root/artifacts/sdk-verify-$suffix
work=${2:-$default_work}
if [[ -e $work ]]; then
    echo "verify-sdk: 工作目录已存在，要求全新目录：$work。" >&2
    exit 1
fi
mkdir -p -- "$work"

manifest=$(tar -tf "$archive")
if grep -qE '(^|/)\.\.(/|$)|^/' <<< "$manifest"; then
    echo "verify-sdk: tar 清单包含绝对路径或 .. 成员，拒绝解包。" >&2
    exit 1
fi
tar -xf "$archive" -C "$work"

tops=$(find "$work" -mindepth 1 -maxdepth 1 | wc -l)
if [[ $tops -ne 1 ]]; then
    echo "verify-sdk: 包内应为单一顶层目录，实际 $tops 项。" >&2
    exit 1
fi
sdk=$(find "$work" -mindepth 1 -maxdepth 1 -type d)

if find "$sdk" \( -name 'Cargo.toml' -o -name '*.rs' \) | grep -q .; then
    echo "verify-sdk: 包内发现引擎源码，验收要求无源码目录。" >&2
    exit 1
fi

target=$(jq -r '.target' "$sdk/build-info.json")
if [[ $target != "x86_64-unknown-linux-gnu" ]]; then
    echo "verify-sdk: 本脚本只验收 x86_64-unknown-linux-gnu，包目标为 $target。" >&2
    exit 1
fi

echo "== checksum =="
(
    cd -- "$sdk"
    sha256sum --check --strict SHA256SUMS
)

echo "== host build =="
cc -std=c11 -Wall -Wextra -Werror -I "$sdk/include" "$sdk/examples/smoke.c" -o "$work/smoke"
ldd "$work/smoke" | tee "$work/ldd-dynamic.txt"
if grep -q libstrial "$work/ldd-dynamic.txt"; then
    echo "verify-sdk: 动态宿主不应直接依赖 libstrial，示例使用运行时加载。" >&2
    exit 1
fi

echo "== exports =="
# 与 examples/c/smoke.c 的 API_LIST 保持一致；新增导出时同步此清单。
expected_exports=(
    st_abi_version st_alloc st_append st_append_axes
    st_begin st_bounds_page_to_viewport st_bounds_page_to_viewport_ex st_brush_preset
    st_brush_preset_width st_cancel st_clear st_copy_strokes
    st_create st_cut_strokes st_destroy st_document_bounds
    st_erase_indices st_erase_path st_erase_stroke st_features
    st_finish st_free st_get_page_id st_get_state
    st_get_stroke st_hit_test st_lasso_hits st_load
    st_page_to_viewport st_page_to_viewport_ex st_paste st_predict
    st_predict_ex st_read_axes st_read_brush_points st_read_points
    st_redo st_regularize_stroke st_resample_stroke st_save
    st_set_page_id st_transform_strokes st_translate_all st_undo
    st_viewport_ex_fit st_viewport_ex_zoom_at st_viewport_to_page st_viewport_to_page_ex
    st_width_page_to_viewport st_width_page_to_viewport_ex st_width_viewport_to_page st_width_viewport_to_page_ex)
nm -D "$sdk/bin/libstrial.so" | tee "$work/exports.txt"
for symbol in "${expected_exports[@]}"; do
    if ! grep -qE " T ${symbol}$" "$work/exports.txt"; then
        echo "verify-sdk: 缺少动态导出 ${symbol}。" >&2
        exit 1
    fi
done
export_count=$(grep -cE ' T st_' "$work/exports.txt" || true)
if [[ $export_count -ne ${#expected_exports[@]} ]]; then
    echo "verify-sdk: st_* 导出数量 ${export_count} 与预期 ${#expected_exports[@]} 不符。" >&2
    exit 1
fi

echo "== static host build =="
mkdir -p -- "$work/static"
# 系统库顺序来自 cargo rustc -- --print native-static-libs（Rust 标准库所需）。
cc -std=c11 -Wall -Wextra -Werror -DST_STATIC -I "$sdk/include" "$sdk/examples/smoke.c" \
    "$sdk/lib/libstrial.a" -lgcc_s -lutil -lrt -lpthread -lm -ldl -lc \
    -o "$work/static/smoke-static"
ldd "$work/static/smoke-static" | tee "$work/static/imports.txt"
if grep -q libstrial "$work/static/imports.txt"; then
    echo "verify-sdk: 静态宿主不应依赖 libstrial 动态库。" >&2
    exit 1
fi

echo "== native smoke =="
"$work/smoke" "$sdk/bin/libstrial.so" "$work/roundtrip.strial"
"$work/static/smoke-static" "$work/static/roundtrip.strial"
if ! cmp -s "$work/roundtrip.strial" "$work/static/roundtrip.strial"; then
    echo "verify-sdk: 动态与静态宿主快照不一致。" >&2
    exit 1
fi
echo "standalone SDK verification passed; checksum, dynamic and static native checks complete"
echo "work dir: $work"
