# Luban CMake 开发 SDK 发布与 CrossEngineEditor 接入方案

2026-12-23 · 接口与发布设计 · 首发验证平台为 Windows x64 / MSVC

**Luban 负责封装引擎和第三方实现。CrossEngineEditor（CEE）编译 Luban 适配层时，只需要 Luban 自己的公开头和标准库。** 建议 Luban 发布一个可搬迁的 CMake 包，公开目标为 `Luban::Engine`。Windows 下，该目标提供 Luban 的头文件、导入库和运行时 DLL。CEE 不查找、不编译、不链接 Luban 使用的第三方开发库。

**固定各后端的版本和定位规则，SDK 在仓库外按版本安装一次。** 例如 Luban 可以直接发布到 `I:/EngineSDKs/luban/<发行号>/<平台>/<变体>/`。CEE 和其他工程可以共用该目录。若已在 Luban 的 `dist/sdk` 下发布相同内容，CEE 也可以直接引用该前缀，免去第二份拷贝。具体规则见第 5 节。

> CEE 已按下述约定切换为严格 SDK 接入。Luban 尚未发布相应包。第 2 节的头文件是 CEE 当前期望的接口草案，需由 Luban 实现并随 SDK 交付。引擎内部的构建选项和发布脚本名为建议值。CEE 不回退到旧的源码和预编译库组合。

## 1. 需要 Luban 先解决什么

检查基线为 Luban `7a0562f38eaaab658f8a765866ca2c47bbbefb6c`、项目版本 `0.1.0`。当前源码模块头适合引擎内部协作。其中几处把第三方实现变成了调用方必须理解的接口。

| 位置 | 现状和影响 | 公开 SDK 应提供的能力 |
| --- | --- | --- |
| `engine/scene/include/luban/scene/Components.h:9–15` 和 `Scene.h:8,136,201` | `Entity` 是 `entt::entity` 的别名，`Scene` 内嵌 `entt::registry` 并返回其引用。即使调用方只创建节点，编译器也要解析 EnTT | Luban 自有场景句柄、节点 ID、批量枚举、层级操作、属性读写。注册表和组件存储留在引擎内部 |
| `engine/exec/include/luban/exec/Task.h:6–10` | 公共模板别名直接引用 `stdexec::task` | 如需异步操作，公开请求句柄、状态查询、取消及结果获取，调度器类型留在实现里 |
| `engine/asset/include/luban/asset/Loader.h:65–72` | 已经前置声明 Diligent 类型，但字段仍含其设备、上下文和状态转换类型 | 资源句柄、加载状态、错误和提交接口，GPU 对象由引擎管理 |
| `engine/CMakeLists.txt` 和各模块的 `target_link_libraries` | 现有静态模块面向引擎内部，公开依赖会传递给外部使用者 | 新建对外共享库目标，私有链接内部模块。只安装经过审核的 SDK 文件集 |

**本机最小复现。** 仅加入 Luban 各模块自身的 `include` 目录，编译只包含 `<luban/scene/Scene.h>` 并创建父子节点的程序，MSVC 在 `Components.h:9` 报 `C1083`，缺少 `entt/entity/entity.hpp`。补上 EnTT 头后，同一个程序链接 M2 的七个 Luban 静态库即可运行。这一对照定位了当前场景接口的编译依赖，也说明这个用例没有要求链接全部图形库。交付标准是第一种环境中的新 SDK 示例直接通过。

单纯移动 `#include`、前置声明、改为 `PRIVATE` 或隐藏头文件目录，都无法消除公开类型、模板实例化和对象布局对第三方的依赖。Luban 可以保留内部 C++ API。对外提供独立头集合，或把现有公开类改为自有值类型与不透明实现，并让调用方通过场景、资源和视口操作表达需求。

**CEE 侧已改动。** [LubanRuntime.cpp](Code/Editor/Source/Backends/LubanRuntime.cpp) 只包含 Luban 的 `luban/Api.h`，通过函数表操作场景和视口。[DiligentSceneRenderer.cpp](Code/Editor/Source/Viewport/DiligentSceneRenderer.cpp) 只由独立 Diligent 后端编译。

## 2. 对外接口与完整交付范围

### 2.1 编译、链接、运行分开约定

| 阶段 | CEE 需要的 Luban 交付物 | 由 Luban 内部处理 |
| --- | --- | --- |
| 编译 | `include/luban/...` 自有头。直接和间接包含只允许 Luban 头与语言标准库 | 具体 ECS、任务调度、图形、窗口和资源实现。不得在公开签名、别名、模板、基类、成员、回调或宏中泄漏其类型 |
| 链接 | 建议由 `Luban::Engine` 选择对应配置的 `Luban.lib`，这是 `Luban.dll` 自己的导入库 | 引擎内部模块和所需静态库均在生产 DLL 时完成链接。CEE 链接行不出现这些库 |
| 运行 | `Luban.dll` 和 Luban 声明的必要运行文件 | 优先在引擎内部静态集成可用依赖。必须动态交付的 DLL 或数据由 Luban 统一打包和部署，不能要求使用者安装相应开发包 |

头文件描述如何调用。函数实现仍要由二进制提供。若要求链接阶段也只使用头文件，可由 CEE 显式加载 `Luban.dll` 并解析版本化入口，此时无需导入库，但仍需要运行时文件。首版建议适配 DLL 正常链接 Luban 自己的导入库，复用 CEE 现有的按需加载时机。

### 2.2 CEE 接入前必须具备的操作

| 能力 | 接口最低要求 |
| --- | --- |
| 会话和场景 | 创建、销毁、重置、更新，创建和打开场景，返回可诊断错误。定义线程归属、句柄有效期和场景切换语义 |
| 编辑和镜像 | 稳定持久键与短期句柄分离。按父子顺序批量读取节点、名称、禁用状态和局部变换。支持创建、删除、换父、排序、改名和写回属性，避免逐节点跨 DLL 查询 |
| 场景往返 | 从内存加载、独立检查待覆盖文件、序列化到内存、重新打开并按持久键读回。明确未知组件和外部依赖的处理结果，不能静默丢数据。文件替换、恢复副本和撤销仍由 CEE 管理 |
| 视口 | 以原生窗口句柄、尺寸和相机参数创建、调整、释放表面。支持绘帧、调试线、三角形、深度状态、提交和错误反馈。Luban 持有设备、交换链及图形资源，调用方无需传递 Diligent 对象 |
| 能力查询和验证 | 报告 SDK 版本、ABI 主版本和可用能力。提供仅经公开 API 的场景写入、读回样例，以及供 CEE 测试拒绝覆盖的样本 |

完整开发 SDK 还应覆盖发布版本承诺的运行时模块，包括资源、材质、网格、动画、物理、导航、输入、网络、脚本、UI、音频及插件扩展等。每项声明对应公开操作、运行资源和独立测试。导入器、`lbimport`、`lbasset` 等主机工具可作为 `Tools` 组件按需安装。只通过上表的编辑器验收，不能据此宣称所有引擎功能已对外开放。

### 2.3 建议的二进制接口

优先用版本化 C 函数表和不透明句柄，外面可加只依赖自有头和标准库的 C++ 包装。也可使用满足同等隔离要求的 C++ 接口。下面示意 C 方案，沿用 Luban 已有 `engine/plugin/include/luban/plugin/Abi.h` 中的版本号和结构大小思路。现有插件入口没有提供本方案所需的场景与视口操作。

```c
/* sdk/include/luban/Api.h */
#pragma once
#include <stdint.h>
#ifdef _WIN32
#  ifdef LUBAN_SDK_BUILD
#    define LUBAN_API __declspec(dllexport)
#  else
#    define LUBAN_API __declspec(dllimport)
#  endif
#  define LUBAN_CALL __cdecl
#else
#  define LUBAN_API
#  define LUBAN_CALL
#endif
#ifdef __cplusplus
extern "C" {
#endif
typedef struct LubanScene LubanScene;
typedef uint64_t LubanNodeId;
typedef struct LubanEditPose {
    float position[3], rotation[4], scale;
} LubanEditPose;
typedef struct LubanEditNode {
    LubanNodeId id, parent;
    const char* name;
    uint32_t disabled;
    LubanEditPose pose;
} LubanEditNode;
typedef struct LubanOverlayVertex {
    float position[3], color[4];
} LubanOverlayVertex;
typedef struct LubanApi {
    uint32_t abi_major;
    uint32_t struct_size;
    LubanScene* (LUBAN_CALL *create_scene)(void);
    void (LUBAN_CALL *destroy_scene)(LubanScene*);
    LubanNodeId (LUBAN_CALL *create_node)(LubanScene*, LubanNodeId parent);
    LubanNodeId (LUBAN_CALL *parent_of)(LubanScene*, LubanNodeId node);
    LubanScene* (LUBAN_CALL *open_editor)(const char* project_utf8, uint64_t guid);
    void (LUBAN_CALL *tick)(LubanScene*, float);
    void (LUBAN_CALL *reset)(LubanScene*, uint64_t guid);
    uint32_t (LUBAN_CALL *read_scene)(LubanScene*, const char*, uint64_t size, uint32_t publish);
    const char* (LUBAN_CALL *bake)(LubanScene*, uint64_t* size);
    const LubanEditNode* (LUBAN_CALL *nodes)(LubanScene*, uint64_t* count);
    LubanNodeId (LUBAN_CALL *insert)(LubanScene*, LubanNodeId parent, const LubanEditPose*);
    void (LUBAN_CALL *remove_node)(LubanScene*, LubanNodeId);
    void (LUBAN_CALL *set_pose)(LubanScene*, LubanNodeId, LubanNodeId parent, const LubanEditPose*);
    void (LUBAN_CALL *set_properties)(LubanScene*, LubanNodeId, const char* name, uint32_t disabled);
    uint32_t (LUBAN_CALL *order_children)(LubanScene*, LubanNodeId, const LubanNodeId*, uint64_t count);
    uint32_t (LUBAN_CALL *attach)(LubanScene*, void* window, uint32_t width, uint32_t height);
    void (LUBAN_CALL *resize)(LubanScene*, uint32_t width, uint32_t height);
    void (LUBAN_CALL *detach)(LubanScene*);
    uint32_t (LUBAN_CALL *ready)(LubanScene*);
    void (LUBAN_CALL *begin_overlay)(LubanScene*, const float* view, const float* projection);
    void (LUBAN_CALL *draw)(LubanScene*, const LubanOverlayVertex*, uint64_t count, uint32_t triangles);
    void (LUBAN_CALL *depth_test)(LubanScene*, uint32_t enabled);
    uint32_t (LUBAN_CALL *present)(LubanScene*);
} LubanApi;
LUBAN_API const LubanApi* LUBAN_CALL LubanGetApi(uint32_t requested_major);
#ifdef __cplusplus
}
#endif
```

约定 `0` 表示空节点，入口不支持请求的主版本时返回空指针。函数表在 DLL 有效期内只读，增量扩展只在尾部追加，调用前核对所需字段范围。对象由创建方销毁。字符串和二进制数据采用指针加长度，约定 UTF-8、借用期限与释放操作。异常在库内转为错误码，避免跨边界传递 STL 容器、分配器、C++ 虚表、Qt 或 AZ 对象。

编辑会话由 `open_editor` 创建，传入 UTF-8 项目路径与非零 GUID，初始场景含唯一根节点。会话经 `destroy_scene` 释放。编辑接口使用 64 位持久键，根节点的父键为 0，插入时父键 0 表示挂到根下。提交操作同步可读回，删除子树和换父须在返回前生效。节点列表按父在前、兄弟有序返回，名称是有效的 UTF-8 零结尾字符串，列表、名称与序列化数据在下一次修改前保持有效。姿态使用 XYZ 位置、XYZW 单位四元数、正统一缩放。

`read_scene` 的 `publish=0` 只校验，1 表示通过校验后原子替换。失败必须保留现有场景。M2 的可写范围、旧键升级和拒绝策略见[验收记录](Docs/SandboxReview/M2/acceptance.md)。视图与投影矩阵按行主序传 16 个浮点数，顶点为 XYZ 和线性 RGBA，三角形开关 0 表示线段列表，1 表示三角形列表。输入数组只在调用期间有效。结果标志 1 表示成功，`present` 只有在完成实际提交后才能返回成功。表面释放须同步完成。

## 3. Luban 如何生成 CMake 包

### 3.1 安装前缀与目标

```text
<prefix>/
  include/luban/Api.h                  # 自有公开头及可选的 C++ 包装
  lib/<配置>/Luban.lib                # Windows 导入库
  bin/<配置>/Luban.dll                # 同一构建产出的运行库
  bin/<配置>/...                      # 按清单需要的运行依赖
  tools/win-x64/...                   # 可选主机工具及所需文件
  lib/cmake/Luban/
    LubanConfig.cmake
    LubanConfigVersion.cmake
    LubanTargets.cmake
    LubanTargets-<配置>.cmake
    LubanDeploy.cmake
  share/luban/
    sdk.json
    runtime.json
    licenses/
    examples/consumer/
  files.sha256
```

禁止安装 `engine/*/include` 的整棵目录、`third_party` 开发文件、内部静态库、源码镜像、构建缓存、对象、PCH 和绝对路径链接。调试符号可单独发包。SDK 的公开头只有一份，运行库和导入库分别提供 `Debug`、`RelWithDebInfo`、`Release`。

### 3.2 清单格式与测试样本

下例为 `share/luban/sdk.json` 的必要字段。正式包填入实测值，平台字符串由目标、架构、MSVC 编译器版本号与动态 CRT 构成。例如 MSVC 19.52 对应 `msvc1952`。可另附内部依赖的版本、补丁、工具版本与权限说明。

```json
{
  "package": "Luban",
  "version": "0.1.0",
  "revision": "7a0562f38eaaab658f8a765866ca2c47bbbefb6c",
  "packaging": 1,
  "platform": "win-x64-msvc1952-md",
  "variant": "desktop-d3d12",
  "abiMajor": 1,
  "capabilities": { "scene-edit": true, "scene-io": true, "viewport": true }
}
```

`files.sha256` 为 UTF-8 文本，逐行写小写 SHA256、两个空格及使用正斜杠的相对路径，覆盖除自身外的每个文件。不要写绝对路径、前缀 `./` 或反斜杠。压缩包散列在下载阶段检查。CEE 配置时核验安装文件和版本锁中的索引散列。

开启 CEE 文档测试时，要求 SDK 在 `share/luban/fixtures/` 发布以下独立生成的场景样本，均使用 `.lbp` 扩展名。详见 [LubanFormatTests.cpp](Code/Editor/Tests/LubanFormatTests.cpp)。

- `legacy` 为无键单根，写回升级后保留新键。`utf8` 为单根，名称为“节点”。`keyed` 为父键 42、子键 43 的两节点场景。
- `nonuniform`、`zero-scale`、`negative-scale`、`bad-rotation` 覆盖不可编辑变换。
- `unknown-component`、`external-reference`、`embedded-nul`、`invalid-utf8`、`zero-key`、`partial-keys`、`duplicate-keys` 各自只引入对应的不兼容项。Luban 在生产端确认样本语义和校验值，CEE 验证拒绝加载后当前场景和键保持不变。

### 3.3 生产端 CMake 骨架

Luban 根项目已有 CMake 3.28、C++23、`luban::engine` 和 `luban_options`。建议根工程在创建引擎内部目标后，按新增选项 `LUBAN_INSTALL_SDK` 执行 `add_subdirectory(sdk)`。示例文件是 `sdk/CMakeLists.txt`。`src/Api.cpp` 由 Luban 实现第 2 节的公开操作，实际构建按需加入私有源文件和私有库。

```cmake
include(CMakePackageConfigHelpers)
set(pkg_dir lib/cmake/Luban)
add_library(luban_sdk SHARED src/Api.cpp)
add_library(Luban::Engine ALIAS luban_sdk)
set_target_properties(luban_sdk PROPERTIES OUTPUT_NAME Luban EXPORT_NAME Engine)
target_compile_features(luban_sdk PRIVATE cxx_std_23)
target_compile_definitions(luban_sdk PRIVATE LUBAN_SDK_BUILD)
target_link_libraries(luban_sdk PRIVATE luban::engine luban_options)
target_sources(luban_sdk PUBLIC FILE_SET HEADERS
    BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    FILES include/luban/Api.h)

install(TARGETS luban_sdk EXPORT LubanTargets
    RUNTIME DESTINATION "bin/$<CONFIG>" COMPONENT LubanSDK
    LIBRARY DESTINATION "lib/$<CONFIG>" COMPONENT LubanSDK
    ARCHIVE DESTINATION "lib/$<CONFIG>" COMPONENT LubanSDK
    FILE_SET HEADERS DESTINATION include COMPONENT LubanSDK)
install(EXPORT LubanTargets NAMESPACE Luban:: FILE LubanTargets.cmake
    DESTINATION "${pkg_dir}" COMPONENT LubanSDK)

configure_package_config_file(cmake/LubanConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/LubanConfig.cmake"
    INSTALL_DESTINATION "${pkg_dir}")
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/LubanConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}" COMPATIBILITY ExactVersion)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/LubanConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/LubanConfigVersion.cmake"
    cmake/LubanDeploy.cmake
    DESTINATION "${pkg_dir}" COMPONENT LubanSDK)
```

`sdk/cmake/LubanConfig.cmake.in` 的最小入口如下。正式版补充平台、ABI 和组件校验，缺少必需能力时设置 `Luban_FOUND` 为假并返回明确原因。新增 `Tools` 组件时，按实际安装的可执行目标设置 `Luban_Tools_FOUND`。

```cmake
@PACKAGE_INIT@
include("${CMAKE_CURRENT_LIST_DIR}/LubanTargets.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/LubanDeploy.cmake")
set(Luban_Engine_FOUND TRUE)
check_required_components(Luban)
```

引擎依赖全部留在 `luban_sdk` 的 `PRIVATE` 实现中。安装后的包不查找 EnTT、Diligent、SDL、NVAPI 等开发包，不设置调用方全局选项，不要求 CEE 使用引擎内部的宏或编译开关。只导出声明过的符号。CMake 安装组件 `LubanSDK` 和消费端请求的 `Engine` 各自独立。

使用相对安装路径、[install(EXPORT)](https://cmake.org/cmake/help/v3.28/command/install.html) 和 [CMakePackageConfigHelpers](https://cmake.org/cmake/help/v3.28/module/CMakePackageConfigHelpers.html) 生成[可搬迁包](https://cmake.org/cmake/help/v3.28/manual/cmake-packages.7.html#creating-relocatable-packages)。运行时部署脚本同样从包自身定位文件。

### 3.4 运行时部署

`sdk/cmake/LubanDeploy.cmake` 在 Windows 单 DLL 情况下可从下列函数起步。完整发布脚本需额外处理 `runtime.json` 所列的延迟加载库、着色器、脚本和数据，并提供对应的安装规则。运行库有变动时应重新执行部署，不能仅依赖宿主重新链接。

```cmake
function(luban_deploy_runtime target)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:Luban::Engine>" "$<TARGET_FILE_DIR:${target}>"
        VERBATIM)
endfunction()
```

只打包实际需要且允许分发的运行文件。需要 DXC 时保证 `dxcompiler.dll`、`dxil.dll` 配套。对受分发条件限制的组件，在发布端确认可交付范围并声明运行前提，无法交付时关闭对应功能。禁止借此让 CEE 安装私有开发库。文件缺失或多后端同名文件内容冲突时，部署脚本报告路径并终止。

## 4. 从源码到可发布制品

建议新增 `tools/publish-sdk.ps1 -Preset sdk-win-x64 -Store I:/EngineSDKs`。下列流程全部由 Luban 仓库或其 CI 执行。

1. 从独立干净检出开始。固定提交、递归子模块、编译器、工具集和 Windows SDK。当前 `third_party/CMakeLists.txt` 会应用 `DiligentCore.patch`，需核验应用结果。固定图形后端、脚本、音频、Steam、分析等开关，记录最终生效值。内部依赖由发布环境准备，完全脱离 CEE。
2. 新增 `sdk-win-x64` 配置预设，使用 Ninja Multi-Config，开启 `LUBAN_INSTALL_SDK`。预设选择完整桌面交付所需的功能。需要 `lbimport`、`lbasset` 时按现有目标创建条件启用 `LUBAN_BUILD_APPS` 和 `LUBAN_EDITOR`。新增聚合目标 `luban_sdk_artifacts`，依赖 `luban_sdk`、所选工具、运行文件和清单生成任务。
3. 在 VS x64 开发者 PowerShell 中执行下列构建段。每种配置安装到同一个全新暂存前缀。所有待交付文件的安装规则都指定 `COMPONENT LubanSDK`。三种配置的公共文件必须一致。

```powershell
$ErrorActionPreference = 'Stop'
$work = Join-Path $env:TEMP ("luban-dist-" + [guid]::NewGuid())
$build = Join-Path $work 'build'
$stage = Join-Path $work 'stage'
cmake --preset sdk-win-x64 -B $build
if ($LASTEXITCODE) { throw 'configure failed' }
foreach ($cfg in 'Debug', 'RelWithDebInfo', 'Release') {
    cmake --build $build --config $cfg --target luban_sdk_artifacts --parallel
    if ($LASTEXITCODE) { throw "build failed $cfg" }
    cmake --install $build --config $cfg --prefix $stage --component LubanSDK
    if ($LASTEXITCODE) { throw "install failed $cfg" }
}
```

4. 生成 `sdk.json`，记录协议版本、项目版本、完整提交、打包修订号、平台、编译器、每配置 CRT、ABI 主版本、功能、工具、私有依赖版本与补丁散列。`runtime.json` 记录所需运行文件的配置、源相对路径和部署相对路径。清单可供追溯，消费方不据此拼接私有库路径。
5. 按相对路径排序生成 `files.sha256`，覆盖其余所有文件。仅压缩暂存前缀内的交付物，包外记录压缩包及索引的 SHA256。重新解压到另一位置执行第 7 节验收。禁止递归复制源码或 `build` 目录。
6. 验收通过后发布压缩包、校验值、版本信息、公开接口变更和测试报告。仅本机开发时可直接将同卷暂存目录提升到版本目录。保留一个已验证的安装前缀即可。

## 5. 多后端如何放置和升级

### 5.1 固定逻辑目录，物理位置只指定一次

```text
I:/EngineSDKs/                         # CEE_SDK_ROOT，可改盘符
  luban/0.1.0-7a0562f-r1/win-x64-msvc1952-md/desktop-d3d12/
  rbfx/<发行号>/<平台与工具链>/<变体>/
  godot/<发行号>/<平台与工具链>/<变体>/
  filament/<发行号>/<平台与工具链>/<变体>/
  diligent/<发行号>/<平台与工具链>/<变体>/

G:/CrossEngineEditor/
  cmake/BackendSdks.lock.json          # 提交，记录各后端已验证的包
  cmake/BackendSdks.cmake        # 提交，统一定位和核验
  Code/Editor/cmake/Luban.cmake        # 提交，后端专用适配
  CMakeUserPresets.json                # 本机设置，已忽略
  3rdParty/SDKs/                       # 可选的离线根目录，已忽略
```

每行末尾的变体目录是一个**完整安装前缀**，内含多种编译配置。此处版本用于示意，实际首包应记录实现新接口后的真实提交。`r1` 是打包修订号。同一源码重打包且内容改变也要换号，不覆盖旧目录。不要通过目录名猜测兼容性。

| 使用场景 | 建议操作 |
| --- | --- |
| 本机同时开发 Luban 和 CEE | 优先让发布脚本把已验证的暂存目录直接提升到共享根。已有发布目录时用 `CEE_LUBAN_SDK_DIR` 指向它，保证该版本在 CEE 使用期间保持不变 |
| 团队与 CI | 按版本锁从制品库或共享盘取压缩包，先校验再解压到新目录，复用已验证的本地缓存。CMake 配置阶段不联网 |
| 离线交接或希望固定放进 CEE | 可以将发布包按同一层级解压到 `G:/CrossEngineEditor/3rdParty/SDKs`，显式将 `CEE_SDK_ROOT` 设到这里。只保留这一份，无须再复制到外部根 |
| 升级与回退 | 新旧版并存。新分支用新锁和新构建目录通过验收后合入。回退时恢复旧锁，重建对应的 CEE 适配 DLL，无须重新编译引擎 |

### 5.2 版本锁和路径解析

下例是 `cmake/BackendSdks.lock.json` 的单后端示意。两个散列值由发布流程实算，正式锁不接受占位符。每个后端一项，只有启用的后端才解析。

```json
{
  "schema": 1,
  "backends": {
    "luban": {
      "package": "Luban",
      "version": "0.1.0",
      "revision": "7a0562f38eaaab658f8a765866ca2c47bbbefb6c",
      "packaging": 1,
      "platform": "win-x64-msvc1952-md",
      "variant": "desktop-d3d12",
      "abiMajor": 1,
      "components": ["Engine"],
      "capabilities": ["scene-edit", "scene-io", "viewport"],
      "indexSha256": "<files.sha256 的 SHA256>",
      "archiveSha256": "<发布压缩包的 SHA256>"
    }
  }
}
```

1. [共用解析器](cmake/BackendSdks.cmake)从锁生成 `<后端>/<version>-<revision前7位>-r<packaging>/<platform>/<variant>`。本机用 CMake 参数或未跟踪的预设设置 `CEE_SDK_ROOT`，未设置时读同名环境变量。仓库不提交盘符。用完整提交和散列核验，短提交仅用于显示和定位。
2. 显式 `CEE_LUBAN_SDK_DIR` 优先，值直接指向完整前缀，仍须满足已有的锁。否则由根和相对路径拼出前缀。当前[版本锁](cmake/BackendSdks.lock.json)为空，尚无已验收发行物。首次试包时允许显式前缀或 `CEE_SDK_ROOT/luban`，仍核对包内文件、平台和 ABI，此时尚无独立发布散列可比对。二者都未提供、已指定路径无效、包被修改或特性不符时，输出所需版本、实际版本和检查路径并停止。关闭后端时跳过全部检查。禁止按最新日期、旧缓存或其他盘符自动改选。
3. 校验 `files.sha256` 本身及其列出的文件，再加载包内 CMake 文件。检查清单、目标和配置与锁一致。相同版本的私有试验包在独立分支更新锁，不能靠换路径绕过校验。切换版本时使用独立构建目录，避免 `Luban_DIR`、已编译对象和部署 DLL 沿用旧值。
4. 缓存下载和解压由独立脚本完成。先写同卷临时目录，验证通过后改名，若目标已存在则校验复用或报冲突。并行任务按包标识互斥。保留仍被分支或发布版本引用的旧包。

### 5.3 各后端的接入要求

[构建入口](Code/Editor/CMakeLists.txt) 为每个后端分别创建编译目标，宿主只包含 [BackendFactory.h](Code/Editor/Source/BackendAPI/BackendFactory.h) 和公共接口。Qt、AZ、ADS 与可选 Tracy 属于编辑器依赖。只有某个后端启用时才解析它的包。每个包提供 `<包名>::Engine` 导入共享库、三配置产物及 `<小写包名>_deploy_runtime(target)`。CMake 的 Engine 目标不得发布第三方链接、源文件、编译选项或宏。各包在 `share/<小写包名>/sdk.json` 声明能力。其余引擎的名称和能力也属于接入约定，未确认上游已有对应包。

| 包和能力 | 适配器只使用的接口 |
| --- | --- |
| Luban · `scene-edit`、`scene-io`、`viewport` | 使用第 2 节的 ABI，部署 `Luban.dll`。由 CEE 单独构建并按需加载 `CeeLubanRuntime.dll` |
| Rbfx · `external-event-loop`、`scene-edit` | Urho3D 公共头和自有 `String`、`Vector` 类型。传入 `EP_EXTERNAL_WINDOW` 后由宿主管理消息循环，SDK 不得再次分派关闭消息 |
| Godot · `gdextension`、`libgodot` | 包提供 `include/core/extension/gdextension_interface.gen.h`，并在编辑器旁部署 `libgodot.dll`。使用 GDExtension C API，显式加载，免导入库。运行时按包版本核对主次版本 |
| Filament · `scene-document`、`material-tools` | 需要公开 `gltfio/SceneDocument.h`，通过 `getSceneDocument` 取得文档。支持节点与实体对应、变换、光源、包围盒、子树分离，以及保留蒙皮和动画引用的 glTF/GLB 序列化。工具为 `Filament::matc`、`Filament::resgen`。所需声明以 [FilamentBackend.cpp](Code/Editor/Source/Backends/FilamentBackend.cpp) 的调用为准 |
| Diligent · `d3d12` | 仅独立演示目标调用其公开图形接口。它与其他后端分别选包、分别编译 |
| Null | 不依赖任何引擎包，所有 SDK 缺失时仍可构建运行 |

## 6. 消费方示例

### 6.1 完全独立的最小工程

使用 `-DLuban_DIR=<prefix>/lib/cmake/Luban` 配置。此例请求第 2 节的拟议 API，场景操作只依赖 Luban 自有头和标准库。用真实版本替换示意版本号。

```cmake
cmake_minimum_required(VERSION 3.28)
project(LubanConsumer LANGUAGES CXX)
find_package(Luban 0.1.0 EXACT CONFIG REQUIRED COMPONENTS Engine)
add_executable(scene_smoke main.cpp)
target_link_libraries(scene_smoke PRIVATE Luban::Engine)
luban_deploy_runtime(scene_smoke)
enable_testing()
add_test(NAME scene_smoke COMMAND scene_smoke)
```

```cpp
#include <luban/Api.h>
#include <cstddef>

int main()
{
    const auto* api = LubanGetApi(1);
    constexpr auto required = offsetof(LubanApi, parent_of) + sizeof(LubanApi::parent_of);
    if (!api || api->abi_major != 1 || api->struct_size < required ||
        !api->create_scene || !api->destroy_scene || !api->create_node || !api->parent_of)
        return 1;
    auto* scene = api->create_scene();
    if (!scene)
        return 2;
    auto parent = api->create_node(scene, 0);
    auto child = api->create_node(scene, parent);
    bool ok = parent && child && api->parent_of(scene, child) == parent;
    api->destroy_scene(scene);
    return ok ? 0 : 3;
}
```

### 6.2 CEE 端切换

[Luban.cmake](Code/Editor/cmake/Luban.cmake) 调用第 5 节的统一解析器，只有适配 DLL 链接 `Luban::Engine`。以下为关键调用。

```cmake
cee_import_sdk(Luban scene-edit scene-io viewport)
target_link_libraries(CeeLubanRuntime PRIVATE AZ::AzCore Luban::Engine)
luban_deploy_runtime(CeeLubanRuntime)
```

[CEE 根配置](CMakeLists.txt) 对通用 `profile` 优先选取 `Release`。按 [CMake 导入配置映射规则](https://cmake.org/cmake/help/latest/prop_tgt/MAP_IMPORTED_CONFIG_CONFIG.html) 在创建 Luban 目标前局部指定 `profile → RelWithDebInfo`、`debug → Debug`、`release → Release`，预期 CRT 分别为 `/MD`、`/MDd`、`/MD`。缺配置即失败。不要改动 Qt 和其他后端的映射。

- [LubanBackend.cpp](Code/Editor/Source/Backends/LubanBackend.cpp) 继续按需加载 CEE 自己的 `CeeLubanRuntime.dll`。宿主与适配器之间的私有入口更新为 `CreateCeeLubanV5`，拒绝误载旧适配器。适配器把 AZ、Qt 侧数据转换为 Luban 公开操作。Luban 的发行包无需知道 CEE 的类型和入口。
- 从该适配器移除直接使用 Diligent 的源文件，改用 Luban 视口操作。将 [格式测试](Code/Editor/Tests/LubanFormatTests.cpp) 切换到公开 API 和固定测试样本。构造特殊内部组件的测试由 Luban 自测，CEE 继续独立验证原生读回、拒绝覆盖及文件不变。
- 原 `CEE_LUBAN_ROOT`、`CEE_LUBAN_PREBUILT`、`CEE_LUBAN_DILIGENT_ROOT` 和 `load_cache` 全部退出新接入路径。若包不符合第 2 节约定，明确报告缺失能力并停止，不从历史镜像补文件。
- 修改 [搬迁测试](Scripts/cee_smoke_portable.ps1)，同时带上 `CeeLubanRuntime.dll`、`Luban.dll` 和必要运行文件，分别验证缺失时的诊断。发布的编辑器无需开发包、头文件、导入库或 SDK 环境变量。

首次试包可将下例的共享根设置为含 `luban` 安装子目录的位置。若直接消费 Luban 已发布的版本目录，把最后一个配置参数换成 `-DCEE_LUBAN_SDK_DIR=<完整前缀>`。

```powershell
cmake --preset windows -B build/cee-luban-sdk-r1 -DCEE_ENABLE_LUBAN=ON -DCEE_SDK_ROOT=I:/EngineSDKs
cmake --build build/cee-luban-sdk-r1 --config profile --target CrossEngineEditor
ctest --test-dir build/cee-luban-sdk-r1 -C profile --output-on-failure --no-tests=error
```

## 7. 发布验收和交接顺序

| 负责人 | 必过检查 |
| --- | --- |
| Luban · 公开头 | 每个公开头作为唯一项目头独立编译，递归检查包含树。只允许自有头和语言标准库。对照公开签名和布局检查前置声明、别名、模板和函数表，禁止任何第三方类型。用 C11 和 C++ 分别验证 C 接口 |
| Luban · 包边界 | 在没有引擎源码、构建树、第三方开发包和网络的环境，解压到含中文和空格的目录，三配置编译、链接并运行第 6.1 节示例。核对导出目标属性、编译命令和链接命令。除系统工具链外只允许 Luban 公开头与自己的导入库。再换目录重测 |
| Luban · 真实能力 | 验证第 2.2 节每一项，含稳定键、场景重开、实际 D3D12 首帧、表面销毁重建。验证缺组件、错误 ABI、架构和配置。对完整包逐项测试声明的引擎模块、主机工具及离线运行资源 |
| Luban → CEE | 提交经验证的版本化压缩包或安装前缀、散列、清单、公开接口说明、独立示例和报告。以上通过后再锁定正式版本并运行 CEE 原生验收 |
| CEE · 独立构建 | 仅给共享根和版本锁，在无 Luban 工作区、无源码副本和私有库的机器上构建。校验错误提交、改过的头、缺 DLL 和旧缓存均能被发现。关闭后端时不查找 SDK |
| CEE · 交付 | 对照 [M2 验收记录](Docs/SandboxReview/M2/acceptance.md) 运行原生和 Null 全套 CTest、`Scripts/check_no_atom.ps1`、`Scripts/cee_smoke_luban.ps1 -Bin <bin> -Documents` 和只读搬迁。验证默认 Luban、显式 Null、编辑保存、独立读回、恢复副本、版本并存和回退 |

**当前状态。** CEE 已按此约定修改构建和调用代码。真实 SDK 的发布、接口对齐与原生验收仍待完成。既有 M2 构建缓存引用的 `3rdParty/luban-7a0562f` 在本次检查时已不在原位，旧配置无法直接按原路径重建。`build/luban-7a0562f` 内的历史静态库不作为新 SDK 输入。
