# M20 - 宿主笔画身份任务卡

状态：Canon（本阶段边界）。日期：2026-12-18。行为真源为先行编写的 `spec/M20.md`。
触发来源：用户在本次会话明确要求把其编写的 Strial 接入 PezMax-Go，允许修改 Strial 或以 submodule 接入；选择两个方向并用。

## 本轮范围

1. 为每页 Strial 引擎补充宿主提供的 128 位不透明笔画身份。
2. C ABI до总量 55：原子开笔赋 ID、按 revision / index 读 ID、初始化未分配 ID。
3. 快照格式 4 保存身份，格式 1–3 保持兼容；记录新建派生笔画的身份归零规则。
4. 固定引擎构建为 WASM，由 PezMax-Go submodule 引用并接入真实 PDF 页面。

## 验收

- 旧 workspace 测试保持通过，新增身份回归覆盖 begin、取消、删除、撤销 / 重做、快照与损坏数据。
- WASM 的 Node 及 Electron 真运行压感链路通过，不能用 mock 算法代替 Rust 派生结果。
- PezMax-Go 原有 system、Go 与生产构建保持通过。

## 止损与边界

- 不在引擎生成 UUID、不让下标冒充持久 ID、不把 JS sidecar 作为身份真源。
- 不新增随机数依赖，不改 C ABI 版本和旧结构体，不引入页面或网络责任。
- 不连接生产服务器，不写生产账号，不操作真实设备，不修改 PezMax-One。
- 子仓库提交与外链 PR 完成后，才更新宿主 submodule 指针；各仓库没有用户明确推送指示前不推送。
