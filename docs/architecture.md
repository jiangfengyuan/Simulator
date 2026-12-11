# 架构与技术选型

## 当前可运行的部分

游戏采用本地单进程、按周结算的架构。主语言为 C++14，CMake 管理构建，CTest 运行测试。经营模拟和存档不依赖窗口系统，游戏运行时也不需要后台服务。

| 层次 | 责任 | 当前实现 |
| --- | --- | --- |
| 界面与交互 | 展示经营状态，收集操作，预览后确认 | `src/main.cpp` 提供文字入口 |
| 经营内核 | 校验操作、定价、生成应收款，按周结算，判断通关与破产 | `src/sim.hpp`、`src/sim.cpp` |
| 本地持久化 | 编解码完整状态，检查版本和意外损坏，替换旧档，恢复实验分支 | `src/save.hpp`、`src/save.cpp` |

玩家预览接单时，前端在公司状态的副本上调用内核。确认后保存候选状态，成功才更新当前公司。只有「结算本周」推进模拟时间。金额用整数元，账期用周；相同起点和相同操作序列应得到相同结果。因此可以在两个存档分支分别改变市场，并比较第六周的现金差额。

现在的 22 个行业由同一张内置目录提供参数。增加行业专属玩法时，先将报价、交付与经营成本拆成可组合规则。涉及新机制时再增加模块，例如库存、设备和雇员。普通沙盒与开发沙盒共用同一个内核，只有开发操作的权限不同。

## 图形客户端的建议

Windows 图形端采用 DirectX 12 中的 **Direct3D 12**。推荐在它之上使用 **SDL3**（Simple DirectMedia Layer 3）来统一窗口、输入和二维绘制，加上 SDL_ttf 3 渲染中文。比如一张订单卡片，界面可以共用鼠标点击、文字布局和矩形绘制的代码。在 Windows 上指定 SDL 的 `direct3d12` 渲染器，在 Apple 芯片 Mac 上指定 `metal`。[SDL3 官方简介](https://wiki.libsdl.org/SDL3/FrontPage)和[渲染器列表](https://wiki.libsdl.org/SDL3/SDL_HINT_RENDER_DRIVER)说明了这两层的关系。

Kimi 负责经理办公桌的页面、控件和操作体验，Codex 负责操作接口、集成、存档和跨平台验证。正式 UI 接入时，将目前供终端使用的文案接口细化为结构化报价、账单、周报，让图形层直接取数。

先做一屏可操作的中文订单表，再决定锁定的依赖版本。验收点是长文本换行、大字号、小窗口、键盘焦点、字体许可、缩放和低配电脑上的渲染。SDL 提供基础绘制，表格、文本滚动与键盘交互仍需实现。用原型验证性能和可读性，再扩大到整套界面。[SDL 的桌面 Windows 支持说明](https://wiki.libsdl.org/SDL3/README-windows)与 [SDL_ttf 文档](https://wiki.libsdl.org/SDL3_ttf/FrontPage)可供选版时核对。当前文字版未链接这两个库。

## 平台与构建

同一份源码分别生成 Windows 10/11 桌面程序和 macOS arm64 程序。Windows 提供 x86、x64、ARM64 构建，MacBook 仅构建 Apple 芯片架构。Windows 开发环境采用 VS Code 编辑、Visual Studio 2026 Build Tools 提供 MSVC、Windows SDK 提供 Direct3D 头文件与导入库，CMake 组织构建。MacBook 使用 Apple Clang 和同一套 CMake 项目。[VS Code 的微软 C++ 配置说明](https://code.visualstudio.com/docs/cpp/config-msvc)列出了编辑器和编译器各自的安装要求。

独立的 `dx12_probe` 验证当前进程能否通过 Windows 系统的 D3D12 运行时执行绘制命令。文字游戏不加载图形库。正式图形客户端需按选定版本的 SDL 和字体依赖验证渲染器创建、文字绘制与窗口显示，还应记录每种 CPU 架构、Windows 10 的具体版本和测试显卡。

例如，[SDL 3.4.22 的 Direct3D 12 后端](https://github.com/libsdl-org/SDL/blob/release-3.4.22/src/render/direct3d12/SDL_render_d3d12.c#L919-L942)用到 `IDXGIFactory6`，该接口从 [Windows 10 1803](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_6/nn-dxgi1_6-idxgifactory6) 开始提供。原生设备检测用的是更早的接口，因此探测通过不能代替正式客户端的验收。具体命令见[构建与验收](build.md)。
