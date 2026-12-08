# host/ — 复用 `port/` 的已验证宿主与后端

本目录是 `modern-platform` 分支的**平台/后端层**，来源是已经调通、画面与声音都验证过的
`E:\FD2\port`（下称 port）。原则：**能原样搬的就原样搬，不重写、不重新对拍**；只有
port 里与“运行原始机器码”强耦合的部分（LE 加载、repl 热替换、DOS 故障注入）才另写适配。

## 1. 原样搬入（verbatim，已在本仓库 WSL gcc 下 0 error）

| 文件 | 角色 | 依赖 |
|---|---|---|
| `render.h` | **视频抽象接口**：`render_init/present/resize/shutdown`，输入 320×200 BGRA | — |
| `render_sokol.c` | **现代跨平台视频实现**：sokol_gfx（Win=HLSL/D3D11 / mac=MSL/Metal / Linux=GLSL/GL） | sokol_gfx/app/glue/log |
| `render_gdi.c` | Win32 参考实现/回退（对拍基准） | windows.h |
| `audio.h` | **音频抽象接口**：单设备 + 单软件混音器（music + Σsfx） | — |
| `audio_sokol.c` | **现代跨平台音频实现**：sokol_audio（WASAPI/CoreAudio/ALSA） | sokol_audio |
| `synth.h/.c` | 软件 MIDI 合成器（Fat Man/AIL 音色库 + AIL 音量/偷声模型，序列渲染成 PCM；18 声部，可用 `--opl-channels` 覆盖） | audio/opl3/opl2_patches |
| `xmidi.h/.c` | XMIDI 解析（AIL 的曲目格式；≠标准 SMF） | synth/audio |
| `opl3/` | **FM 核心**：Nuked OPL3 v1.8（LGPL-2.1）+ `opl3_emu.c/.h` 适配器；一颗 YMF262 双寄存器 bank、newmode 开，对应 `MDI.INI` 选中的 `SBPRO2.MDI` | 无外部依赖 |
| `ail_timbres.c/.h` | **AIL 音色库**：从游戏数据 `SAMPLE.OPL`/`SAMPLE.AD` 读取 162 个 timbre（bank 0 旋律、bank 127 鼓，含 transposition），替代通用 Fat Man bank | `opl2_patches.h` |
| `opl2_patches.h` `opl2_drumkey.h` `ail_freq.h` | 前者的**回退**音色库、旧打击乐键映射、AIL 频率表；只在 `SAMPLE.OPL`/`SAMPLE.AD` 缺失时使用 | — |
| `keys.h`、`keys.c`、`keys_win32.c` | 便携键词汇 `fr_key` ↔ BIOS 扫描码 | 平台 |
| `platform_posix.c`、`platform_win32.c` | `src/platform.h` 的 OS 实现（内存/文件/线程/时钟） | 平台系统头 |
| `sokol_impl.c`（Win/Linux）/ `sokol_impl.m`（macOS）+ `vendor/sokol/` | sokol 单编译单元实现 + 头（47k 行，随仓库）；macOS 的 AppKit/Metal 实现必须是 Objective-C 翻译单元 | 系统 GL/ALSA 或 Cocoa/Metal/CoreAudio |

> `src/platform.h` 已经是 port 的同一份（port3 早期迁移过），因此这里**不重复放**
> `platform.h`，构建时用 `-I../src` 解析。

## 2. 不复用（port 的“跑机器码”机器）

| port 文件 | 为什么不需要 |
|---|---|
| `le.c` / `entry.c` | LE 加载器/地址预约——port3 已去 guest，不再是 guest 镜像 |
| `dos.c` / `dos_fault_*.c` | 软件中断陷阱 + 低内存仿真——port3 用原生调用替代 |
| `repl.c` | 机器码↔C 热替换缝——C1–C4 后已无机器码 |
| `host.c` / `main_*.c`（port 版） | 宿主内核是“起 guest 线程”的，需为原生引擎另写（见 §3） |

## 3. 待写的适配层（port3 专用，新增）

| 适配件 | 职责 | 复用来源 |
|---|---|---|
| `host/fd2_kernel.c` | 原生宿主内核：加载资源 → 跑 port3 的 `main` → 每帧 `host_frame` | port `host.c` 的帧/截图/时钟逻辑 |
| `host/fd2_video.c` | `fd2_vga`(C3 缝) + 调色板副本 → BGRA → `render_present` | port `host.c` 的 palette→BGRA |
| `host/fd2_audio.c` | 实现 `src/lib/ail.h` 的 16 个 AIL 入口 | port `ail.c` 内部逻辑 |
| `host/fd2_platform.c` | `int386`/`outp`/`delay`/`fd2_mem_lock` + BDA tick/键环写入 `fd2_lowmem` | port `dos.c` 的相关分支 + `keys.c` |

### 关键对接点（port3 ↔ host）

- **视频**：port3 画面在 `fd2_vga[0..0xFA00]`（`src/game/vga.h`），调色板在数据镜像
  `0x53A65`（`pal_fade_range` 写的副本）。适配层把两者转成 BGRA，交给 `render_present`。
- **音频/音乐**：port3 游戏侧只调 `src/lib/ail.h` 的入口（`boot.c`/`bgm.c`/`svc.c`/…）。
  `fd2_audio.c` 用 port 的 `xmidi.c`+`synth.c`+`audio.h` 实现它们：`AIL_init_sequence` 交给
  `xmidi`，`AIL_set_sample_address`/`_start_sample` 交给 `audio_sfx_play`。
- **输入/计时**：port3 游戏读低内存镜像 `fd2_lowmem`（BDA tick `0x46C`、键缓冲 `0x41A/41C`）。
  适配层把宿主键盘/定时器写进这个数组，等价于 port `dos.c` 对 guest 做的事。
- **失焦必须清"按住"状态**：窗口失去焦点时，按住键的 KeyRelease / WM_KEYUP 会送到新窗口，
  游戏收不到 break，typematic 线程（`fd2_kernel.c` 每 33 ms 推一次同一个键）就会永久重复；
  而游戏所有对话等待都只要求"环里有任意键"。因此 entry 层在 `UNFOCUSED`/`ICONIFIED` 时调
  `input_release_all()` → `fd2_engine_release_all()`（清 typematic 槽 + flush 键环）。

## 4. 构建

适配层（§3）已落地。跨平台构建（Linux / macOS）：

```
make                 # tools/prepare_image.py + host/Makefile engine
make check           # 语法自检（host + 游戏源码）
make clean
```

`host/Makefile` 按 `uname -s` 选后端：macOS 用 Metal (`-framework Cocoa/Metal/…`) +
`SOKOL_IMPL_SRC=sokol_impl.m`（Objective-C 翻译单元）与 `render_sokol.c` 的 MSL shader；
Linux 用 OpenGL core + X11/ALSA + `sokol_impl.c` + GLSL。`platform_posix.c` 对非 Linux
有可移植回退。Windows 用仓库根的 `build.ps1`（MSVC）。`make dist` 在 macOS 下用
`-Wl,-dead_strip -Wl,-x`（ELF 仍用 `--gc-sections -Wl,-s`）。
macOS 路径已在 Apple Silicon（arm64，Apple clang 17）实机验证：`make` 可产出
`host/build/fd2engine`，Metal 后端着色器编译通过，窗口首帧可呈现。过程中补了三处
平台差异：`platform_posix.c` 引入 `<limits.h>` 取得 `PTHREAD_STACK_MIN`、macOS 用
`sysctlbyname("hw.memsize")` 代替 `_SC_AVPHYS_PAGES`、`plat_exec_child()` 改用
`_NSGetExecutablePath`；MSL 着色器入口由保留名 `main` 改为 `vs_main`/`fs_main`
（GLSL/HLSL 仍为 `main`）。
音乐核心固定为 Nuked OPL3（SB Pro 2 / SB16 的 YMF262），源码随仓库携带；不再有
OPL2 或 libADLMIDI 后端。

构建前 `tools/prepare_image.py` 会从本地的 `FD2.EXE`（仓库根目录，gitignored）生成
数据段镜像 `src/fd2_image.c`；没有 `FD2.EXE` 会报错停止。

## 5. 经验直接继承（不用重踩）

- `docs/AUDIO.md`（在 `port/`）：XMIDI delta 累加、无 running status、Note-On 带音长；
  单设备混音器与 start gate；8-bit unsigned mono 11025 的判定依据。
- `docs/BACKEND.md`、`rounds/16-entry-layer.md`：sokol 三平台、XWayland、同 tick 抓帧比较。
- `docs/PITFALLS.md`：音频/宿主踩坑清单（§8-52 起播抢跑、§8-54 声音取证等）。
