# macOS/Metal：无效 swapchain 帧必须照常 `sg_commit()`

## 现象

macOS 27.2 / Apple Silicon 上运行 `fd2engine`，切到别的窗口或最小化后恢复，
进程 `SIGABRT`。崩溃栈固定在主线程 `frame_cb -> render_present -> slog_func -> abort()`，
sokol 日志为 panic 级别（`VALIDATION_FAILED`）。

## 根因

sokol_app 的 Metal 后端在窗口被遮挡时会停掉 display link、启用低频 obscured timer，
并让 `sapp_acquire_swapchain()` 返回 `invalid=true`（见 `sokol_app.h` 中
`sapp_acquire_swapchain()` 与 `windowDidChangeOcclusionState:`）。

修复前的 `render_present()` 顺序是：

1. `sg_update_image(g_img, &data)`（设置 `img->cmn.upd_frame_index = sg.frame_index`）；
2. `sglue_swapchain()`，若 `invalid` 则直接 `return`。

第 2 步的 early-return 跳过了 `sg_commit()`，而 `sg.frame_index++` 只发生在
`sg_commit()` 里。于是这一帧“已更新纹理但没结束帧”，等窗口恢复可见后的下一帧
再次 `sg_update_image()` 时，`_sg_validate_update_image()` 的
`VALIDATE_UPDIMG_ONCE`（"only one update allowed per image and frame"）失败，
`_sg_validate_end()` 触发 `_SG_PANIC(VALIDATION_FAILED)`，`slog_func()` 调用 `abort()`。

Linux/OpenGL 与 Windows/D3D11 的 `sapp_acquire_swapchain()` 不会因遮挡返回 invalid，
所以此前只在 macOS 暴露。

## 约束与修复

- sokol 的帧回调必须**每帧恰好调用一次 `sg_commit()`**，即使这一帧没有任何绘制。
- `render_present()` 现在先取 swapchain：
  - `invalid`：不上传像素，调用 `sg_commit()` 结束帧后返回；
  - 有效：再 `sg_update_image()`、正常绘制并在末尾 `sg_commit()`。
- Metal 的 `_sg_mtl_commit()` 在没有 command buffer 时只做 rotate/garbage-collect，
  因此空提交是安全的；`_sg_mtl_update_image()` 的 `upd_frame_index` 也不会残留到下一帧。

## 验证

`FD2_EXE=/Users/lastonesky/Games/FD2/FD2.EXE make engine` 重建通过；隔离数据目录
`--autoquit-ms=8000` 冒烟启动/退出正常，用户 `FD2.SAV` 未被读写。
窗口遮挡/恢复的自动复现尚未加入回归脚本，改动以源码约束与实机日志为准。
