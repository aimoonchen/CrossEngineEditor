# Filament Backend 修复进度

> **日期**: 2026-09-09/10/11
> **审查来源**: review_filament_migration_glm.md (GLM独立复审) + review_filament_migration_kimi.md (Kimi独立复审)
> **工作树**: `kfengine` 分支, G:\o3de

---

## §1 总评

GLM 和 Kimi 两份 review 的核心结论**一致且正确**：
1. 方案文档质量高，架构方向正确（KISS，无过度设计）
2. 首轮实施代码存在 **10 处编译断点 + 4 处运行期致命 + 7 处镜像层错误**，引擎从未创建，进度失实
3. 修复策略：**不推倒架构，逐条修补**（与 GLM §8 建议一致）

2026-09-10 会话完成 P0 全部 + P1 场景循环全部 + E2 契约瘦身 + P2 材质源主体（见 §2），
并新增一项**方案级变更**：构建集成从 add_subdirectory 改为 **预构建独立树消费**（§3）。

---

## §2 已完成（2026-09-10 会话）

### P0-A 编译修复（首轮 10 项 → 全部完成）

| # | 问题 | 修复 |
|---|---|---|
| C1 | `AZ_PUSH_DISABLE_WARNING` 缺右引号 | ✅ 头文件整体重写时修正 |
| C2 | `m_s.depthTest` 成员不存在 | ✅ 双材质实例方案不需要该成员 |
| C3 | `FILAMENT_DEFAULT_MATERIAL_DATA` 宏不存在 | ✅ CEE matc+resgen 管线（Assets/Filament/*.mat → `cee_filamat.h`，宏 `CEE_FILAMAT_CEE_OVERLAY_DATA/SIZE`） |
| C4 | `filament::createTextureProvider` 不存在 | ✅ `createStbProvider`/`createKtx2Provider` + 注册 png/jpeg/ktx2 |
| C5 | `SetClassName` 不存在 | ✅ `SetMirrorData(className, PropertyBag&&)` |
| C6 | `rm.setCount` 不存在 | ✅ `setGeometryAt(inst, 0, type, vb, ib, 0, count)`，空帧 count=0 |
| C7 | `EntityInstance` 无 `operator bool` | ✅ 全部 `.isValid()` |
| C8 | `setCustomProjection` 单参重载不存在 | ✅ `setProjection(fovDeg, aspect, near, far)` |
| C9 | cgltf include 缺失 | ✅ facade include `third_party/cgltf` |
| C10 | files.cmake 无条件收录 | ✅ 仅条件块收录（含新 FilamentMaterialSource） |

其余编译面修复：命名空间 `filament::gltfio::*`（AssetLoader/ResourceLoader/FilamentAsset/TextureProvider 原写作 `filament::`）；`ResourceLoader` 是构造函数非静态 create（且补 `.gltfPath`，否则外部 .bin/贴图 URI 解析不出，字段弃用警告 C4996 用 AZ_PUSH 包裹）；`setGeometryAt/setMaterialInstanceAt` 收 `Instance` 而非 Entity；`materials/uberarchive.h` 补 include。

### P0-B 渲染闭环（4 项 → 全部完成）

| # | 问题 | 修复 |
|---|---|---|
| F1 | Engine 从未创建 | ✅ `Initialize()` 里 `Engine::create()`，失败返 `RenderDeviceUnavailable` |
| F2 | 相机矩阵三重错误 | ✅ rbfx/Godot 模式：逆矩阵→pos/rot→`Rx(90°)·Ry(180°)`（与 Godot 同款，空间相同）→`TransformToEngine`→`lookAt`；fovY 从 `viewToClip[1][1]` 反解；`setExposure(16, 1/125, 100)`（物理相机不设曝光 glTF 场景近乎全黑） |
| F3 | AssetLoader 空 provider 崩溃 | ✅ `createUbershaderProvider(e, UBERARCHIVE_DEFAULT_DATA, UBERARCHIVE_DEFAULT_SIZE)` + NameComponentManager |
| F4 | Overlay 顶点零坐标转换 | ✅ Submit* 逐点 `PositionToEngine`；颜色直用 `AZ::Color::ToU32()`（AZ 0xAABBGGRR == filament RGBA 字节序，无需 swizzle） |

其他：`OnSurfaceResized`/`OnSurfaceAboutToBeDestroyed` 前 `flushAndWait()`；overlay 顶点/索引带 `HeapDescriptor`（拷贝到堆块 + 删除回调，修复 E7 BufferDescriptor 生命周期）；kMaxVerts=16384 钳制；空批 count 清零。

### P1 场景循环（全部完成）

| 内容 | 落地 |
|---|---|
| 场景加载 | `LoadSceneAsset()` 在 OnSurfaceCreated：读文件字节 → `createAsset` → 同步 `loadResources` → `scene->addEntities` → `getSourceAsset()` 存活文档；未调 `releaseSourceData` |
| node→entity 映射 | `BuildNodeEntityMap()`：TransformManager 父子链（children 前插 = cgltf 子序**逆序**）逐层关联；根层因 gltfio robin_map 根序任意，用（name, TRS, mesh/light 标志）签名匹配，特征完全相同的根互换不可观测 |
| M5 GetWorldBounds | accessor min/max（O(1)）→ `cgltf_node_transform_world`（自动走父链）→ 8 角变换 → `ConvertAabb` |
| M6 SaveScene | 保存期可达性合并落地：可达集 = 场景 BFS + skin joints + 动画 target（祖先闭包）→ 合并节点数组（旧可达 + created 物化）+ 全部裸指针重映射（parent/children/scene roots/lights/skins joints/animations target_node，**深度拷贝** joints/channels 防活文档悬垂）→ 浅拷 cgltf_data 指向合并结构 → cgltf_write → `.cee.tmp`+`.bak` 崩溃安全落盘 |
| M7 OnEditorTransformChanged | world→engine→`world·parentWorld⁻¹`→分解 TRS 写文档（matrix 节点转 TRS）+ `TransformManager::setTransform` 双写 |
| FinishSync | SetParent + 世界变换播种（`cgltf_node_transform_world` 分解，含均匀 scale）+ created 节点播种 |
| CreateObject | createdNodes 表（空节点/方向光/点光/聚光，glTF 单位：lux/candela）；立即创建渲染实体 + LightManager 组件；镜像实体走下次全量 re-sync（rbfx 同款返回 Invalid） |
| DestroyObject | 文档层：父 children/scene roots 压缩 + 死记号；渲染层：子树实体 `scene->remove` + `engine->destroy`；保存期合并才真正剪除 |
| RaycastScene | 文档 mesh 节点 ray-AABB（O3DE 空间 slab 测试 + 法线），overlay 天然不可见 |
| OnEditorPropertyChanged | 策展表 Color/Intensity/Range/Inner Cone/Outer Cone → cgltf 光源字段 + LightManager setters（directional=lux, point/spot=candela + setSpotLightCone） |
| 灯光线框 | GetWireKind 增加 PointLight/SpotLight/DirectionalLight 精确名 |

### E2 契约瘦身（已执行，方案 §7.1）

- `IEntityMirror` 12 → **7 纯虚**（SyncToEditor/EnumerateObjectTypes/OnEditorTransformChanged/OnEditorPropertyChanged/CreateObject/DestroyObject/RaycastScene + 4 哨兵不变）
- `IEngineBackend::InvokeCustom(command, args, payload)` 新增（默认 false）：CreatePrefabFromNodes/AssignMaterial/AssignAnimation/SerializeNodes/PasteNodes 迁入；rbfx 五个真实现搬至 `RbfxBackend::InvokeCustom`（EntityId 走 "[id]" 字符串解析，`ToString()` 无 FromString 对偶）；Godot/Null 删桩回落默认；EntityMirrorBridge/EditorMainWindow/rbfx ExportPrefab 动作全部改走 InvokeCustom
- `check_no_atom.ps1` 增加 IEntityMirror==7 断言（Ruler 3）
- **BackendCaps 缓办**：无消费者，加了就是死代码（C3），挂到方案 §7.1 记录

### P2 材质源（主体完成）

- `MaterialEditor/FilamentMaterialSource.h/.cpp`（8 纯虚 + 2 哨兵）：
  - 类型 = `cee_lit_opaque.mat`（lit/opaque，参数 baseColor float3/metallic/roughness/baseColorMap sampler2d）→ matc → resgen 内嵌 `CEE_FILAMAT_CEE_LIT_OPAQUE_DATA/SIZE`
  - 文档 = MaterialSchema value JSON（`.fmat.json`，复用现有 Load/SaveToFile 两层格式）
  - 值表存于条目侧（filament 无参数读回 API，M3/M4）；`getParameters` 交叉校验落地为 `hasParameter` 隐藏不匹配项
  - 预览 = 离屏 RenderTarget(COLOR+BLIT_SRC + DEPTH24) + 独立 Scene/View/Camera + SUN；**经长 UV 球体带解析 TBN 四元数**（TANGENTS 须为四元数，VertexBuffer.h:127）；`RenderPreviewFrame` 挂在 EndOverlayFrame 的 beginFrame/endFrame 内（零额外 present）+ `readPixels` 异步回调三态（Unchanged→Updated），回调内 y 翻转（L6）
  - 贴图 = stbi（链接 filament 预构建 stb.lib）→ SRGB8_A8；未设槽绑 1x1 白纹理
- `TestAssets/MaterialTypes/filament/LitOpaque.json` 策展 schema

---

## §3 方案级变更：预构建独立树消费（2026-09-10）

**add_subdirectory 不可行（R1 兑现）**：Filament 平铺目标名与既有目标碰撞——
O3DE 自带 FetchContent 的 `gtest`/`meshoptimizer`，rbfx 自带 embree 的 `math`、glslang/spirv 家族
（工具链经 `IS_HOST_PLATFORM` 硬编码引入，无旋钮可关）。

**落地**：Filament 独立 cmake 构建（`G:/o3de/build/filament-standalone`，Debug，`/MD`，
`cmake -E env --unset=MSYSTEM` 绕过其对 MSYS2 的一票否决——Git Bash 会设 MSYSTEM），
CEE facade GLOB 预构建 .lib/.exe 按名消费；缺失项 FATAL_ERROR 列明。方案 §4 已改写。
引导命令在 External/CMakeLists.txt 注释块。

---

## §4 编译验证状态（2026-09-10 实测，全部通过）

- ✅ standalone Filament 构建 0 error（`-DFILAMENT_SHORTEN_MSVC_COMPILATION=OFF`：否则 Debug 库烙入 `_ITERATOR_DEBUG_LEVEL=0`，与编辑器 IDL-2 对象 LNK2038；Debug + RelWithDebInfo 两配置；filament/gltfio_core/uberarchive/stb/matc/resgen/filaflat/filabridge/math/utils/backend/geometry/image/imageio/ktxreader/bluegl/basis_transcoder/mikktspace）
- ✅ O3DE configure 0 error（facade 探测全绿，`cee_filamat_resources` 管线生成，matc/resgen 实测跑通：CEE_FILAMAT_CEE_OVERLAY_DATA=28145B、CEE_LIT_OPAQUE=197770B）
- ✅ **CrossEngineEditor 编译+链接 0 error**（facade 按配置自动选库：编辑器 Debug↔filament Debug，Profile/Release↔filament RelWithDebInfo，团队惯例 Profile 工作流即用 RelWithDebInfo 库）
- ✅ `check_no_atom.ps1` PASS（IMaterialSource==8、IEntityMirror==7 新断言、C1）
- ✅ **Profile 冒烟 PASS**（`--backend filament`，`Scripts/cee_smoke_filament.ps1`：无 assert 弹窗 + 进程存活；脚本含弹窗检测——**进程存活≠通过**，模态断言弹窗也会让进程"活着"，Debug 误判教训）
- 修复：`Initialize` 删除 projectPath 空判失败（rbfx/Godot 均不查；无 `--project` 启动时 filament 曾因此整个后端拒绝初始化——Debug 弹窗即此失败链的下游 vendor 断言）
- 定性：启动日志中的 AtomTools vendor 断言族（duplicate Uuid/EBus 双反射/Inspector size mismatch）为**材质编辑器 vendor 侧既有噪声**（null 后端同样出现），非 filament 引入

### 编译期踩坑实录（复机必读）

| 坑 | 原因 | 修法 |
|---|---|---|
| add_subdirectory 全线目标碰撞 | O3DE FetchContent 的 gtest/meshotron+rbfx embree `math`/glslang 家族同名 | 改预构建独立树消费（§3） |
| MSYS2 一票否决 | Filament 检测 `ENV{MSYSTEM}`（Git Bash 必设） | `cmake -E env --unset=MSYSTEM` |
| DriverEnums.h 大面积语法错 | **rbfx 公有宏 `DESKTOP=1`** 把 `ShaderModel::DESKTOP` 改写成 `1 = 2` | include 岛 `#pragma push_macro("DESKTOP")/#undef/#pragma pop_macro`（两处） |
| `<math/...>`/`<stb_image.h>` 解析到 rbfx 的 embree/vendored-stb | rbfx INTERFACE include 顺序在前 | `target_include_directories(BEFORE PRIVATE filament 根)` |
| `MaterialEnums.h` 找不到 | 在 filabridge | include 追加 `libs/filabridge/include` |
| `tsl/robin_map.h` 找不到 | gltfio 依赖 | include 追加 `third_party/robin-map/include` |
| `materials/uberarchive.h` 找不到 | 生成为产物，在预构建树 | include 追加 `<prebuilt>/libs/gltfio` |
| embree `/Ox` × O3DE `/RTCsu` D8016 | embree 强制优化 | rbfx 段 per-config 剥 `/RTC[sum1]` |
| matc 解析失败 | 材质名含空格（CEE Overlay→CEEOverlay） | 单词化命名 |
| LNK2038 IDL 不匹配 | `FILAMENT_SHORTEN_MSVC_COMPILATION` 默认 ON | 重建 standalone 时 OFF |
| LNK2019 basist/genTangSpaceDefault | ktxreader/geometry 的传递依赖 | facade 链 `basis_transcoder`+`mikktspace` |
| 其余小坑 | `utils::Entity`（无 `filament::Entity`）、callback 首参 `void*` 非 `const void*`、`setParameter` 参数序 (name,RgbType,float3)、`SystemFile::SF_OPEN_READ_ONLY`+`Read(size,buf)`、`Entity` 无 `SetTransform`、嵌套类型出参用 trailing-return、`Read`/`Size()`→`Length()` | 已全部落码 |

---

## §5 遗留（下次会话）

1. **运行期人工点检**：Ruler 1-8 逐条（清屏视口→`--scene` 加载 .gltf/.glb→镜像/gizmo 双写→灯编辑→Create/Delete→保存往返→picking→材质预览三态）。冒烟只证明不崩+无弹窗，画面正确性（相机朝向/坐标/overlay 对齐）需要人眼
2. New/Open Level 对 `.gltf/.glb` 的 UI 路由（当前仅 `--scene` 启动路径，与 rbfx 对齐）
3. InvokeCustom:AssignMaterial（`.filamat` → `setMaterialInstanceAt`）
4. 材质预览 IBL（cmgen 一次性资产，P3）
5. GLB 内嵌 bin 扩展（L2，v1 spawn 仅 .gltf）
6. 已知接受的 v1 边界：非均匀缩放镜像为均匀（L 表）；重复同签名根节点的实体分配互换；`View::pick` 精确拾取（v2）；created 节点不设父（顶级创建）
7. 预构建树升级提醒：Filament 换版本 → 重跑 External/CMakeLists.txt 注释块里的 bootstrap（**Debug 与 RelWithDebInfo 两个配置都要建**），matc 与引擎库同源保证 M5 版本锁

---

## §6 文件变更清单（2026-09-10 会话）

| 文件 | 变更 |
|---|---|
| `Code/Source/BackendAPI/IEntityMirror.h` | E2 瘦身：删 5 纯虚 |
| `Code/Source/BackendAPI/IEngineBackend.h` | 新增 `InvokeCustom` 默认实现 |
| `Code/Source/Backends/NullBackend.h/.cpp` | 删 5 桩 |
| `Code/Source/Backends/GodotBackend.h/.cpp` | 删 5 桩（回落默认） |
| `Code/Source/Backends/RbfxBackend.h/.cpp` | 5 实现迁至 `InvokeCustom`；ResolveNode 转 public；ExportPrefab 动作改走 InvokeCustom |
| `Code/Source/Application/EntityMirrorBridge.cpp` | Assign 走 InvokeCustom |
| `Code/Source/Window/EditorMainWindow.cpp` | Copy/Cut/Paste/Duplicate 走 InvokeCustom |
| `Code/Source/Framework/EngineNodeComponent.cpp` | GetWireKind + Filament 灯类名 |
| `Code/Source/Backends/FilamentBackend.h/.cpp` | 全量重写（P0+P1） |
| `Code/Source/MaterialEditor/FilamentMaterialSource.h/.cpp` | 新增（P2） |
| `Code/CMakeLists.txt` | Filament 条件块 + MaterialSource 文件 |
| `External/CMakeLists.txt` | Filament 段改预构建消费 + matc/resgen 管线 |
| `Assets/Filament/cee_overlay.mat` | 修（去 transparency 键，对齐 matc 合法键） |
| `Assets/Filament/cee_lit_opaque.mat` | 新增 |
| `TestAssets/MaterialTypes/filament/LitOpaque.json` | 新增（策展 schema） |
| `Scripts/check_no_atom.ps1` | IEntityMirror==7 断言 |
| `Scripts/cee_smoke_filament.ps1` | 新增：filament 后端冒烟脚本 |
| `filament_migration.md` | §4 改写 / §5 相机规则 / §7.1 E2 执行 / §9 注记 / Ruler 3 / §17 日志 |

---

## §7 第二轮双复审吸收（2026-09-11，全部亲核源码后落地）

二轮 GLM（3🔴+3🟠+10🟡）与 Kimi（7🔴+7🟠+7🟡）独立复审同一代码态，**三🔴收敛**（预览球判断反/共享VB/created灯不写渲染层），Kimi 独有四🔴（旋转提取转置/SetDepthTest契约塌陷/quatf参数序/createdNodes下标erase错位）全部亲核证实并修复。对 rbfx/Godot/材质编辑器既有支持：**零回归面**（两份 review 的回归论证逐条复核成立；RbfxMaterialSource/GodotMaterialSource/IMaterialSource 本轮零改动）。

| # | 缺陷 | 亲核锚点 | 修复 |
|---|---|---|---|
| R1 | 旋转提取转置（镜像播种/gizmo写回=逆旋转） | cgltf.h:2155-2173 列主序 + Matrix3x3.inl:285 `GetBasisX=GetColumn(0)` + Quaternion.cpp:298 CreateFromBasis(columns) | 提取改 `SetColumn`（新 helper `RotationFromCgltfMatrix` 收口 FinishSync/OnEditorTransformChanged 两处）；删死代码 `LocalTransformFromNode`；v·M 点变换链本就对，不动 |
| R2 | overlay 线/三角共享 VB（setBufferAt 延迟命令，绘制时只剩三角数据） | 命令流模型 | 4 桶（线/三角 × depth/overlay）各自 VB/IB/renderable，注释里错误的"two-pass draw"理由删除 |
| R3 | SetDepthTest 契约塌陷（全局切换≠提交时属性） | GenericDebugDisplay.cpp:83-101 + RbfxBackend.cpp:574/590 | staging 按提交时标志分桶（`m_depthTest` 成员，rbfx 同构），实例创建期固定绑定 |
| R4 | 预览球永不创建（`isNull()==false` 恒反）+ 摘除后不再挂回 + VB/IB 泄漏 | utils::Entity 默认 null | 条件改 `isNull()`；DestroyMaterial 改**重绑模板默认实例**（不再 remove）；sphereVB/IB 入 preview 结构随 DestroyPreviewScene 销毁 |
| R5 | created 灯属性编辑不写渲染层 | 文档分支有双写、created 分支没有 | `ApplyLightToRender` helper 两分支共用（含 gltfio 对齐的 falloff 启发式 `(I/0.05)^(1/4)`，AssetLoader.cpp:1361-1387；CreateObject builder 同款 falloff） |
| R6 | `quatf` 参数序 (w,x,y,z) 按 (x,y,z,w) 传 | math/quat.h:103 | 1 行参数重排 |
| R7 | createdNodes 下标句柄 + erase → 多选删除错位 | EditorMainWindow.cpp:584-593 重镜像前循环 DestroyObject | CreatedNode 加稳定 id，句柄存 id，ResolveCreated 线性扫 |
| R8 | 保存合并漏 remap `skin->skeleton` → 脏索引 | cgltf_write.h:889 指针差 | skins 循环内重映射（不可达则置空） |
| R9 | RaycastScene 命中已删除节点 + SA_INSIDE 漏检 | IntersectSegment.h:144-146 | 改走**默认场景遍历**（镜像同款）：删除子树摘离即不可达，孤儿/overlay 天然排除；接受 SA_INSIDE(t=0) |
| R10 | dock 浮动表面重建：gltfio 整栈泄漏+复制+丢未保存编辑 | OnSurfaceCreated 无重入护栏 | **只重建 swapchain**（view/scene/camera/renderer/gltfio 栈/文档全部存活，未保存编辑随车带过）；全量销毁收口 `Teardown()` 供 Shutdown 调。两份 review 建议的"对称拆除重建"/"复用重挂"两案均被此更小解取代 |
| R11 | Engine::create 失败 → `GetMaterialSource()` 解空指针 | 外壳策略=失败也保留后端跑空契约 | 材质源挪进构造函数（只持 m_state 指针，不依赖引擎） |
| R12 | 贴图换绑泄漏旧 Texture | setParameter 不接管所有权 | MaterialEntry 持 `m_texture` 所有权，换绑后 destroy 旧件；析构扫全体实例+贴图 |
| R13 | 🟡 批次 | — | 死字段 m_dirty/m_texturePath 删；`nodes[docCount+i]` 越界取址改 `nodes.data()+`；零场景文件+created 加 AZ_Warning；CreateObject 用显示名（"Directional Light" 等）；BuildNodeEntityMap 注释去 "camera"；EnumerateFolder `.Native()`→`.String()` 对齐 Null；EngineState::projectPath 死成员删；BackendTypes.h m_scenePath 注释改"约定按后端"；两处 review 文档引用改引方案条目；"SS"→"§" 清理 |
| R14 | CMake 三件 | — | provenance message `${CEE_FILAMENT_CONFIG}`→`_OPT`；dummy.c 改 configure 期 `file(WRITE)`（Ninja 不吃 `>`）；facade 闭合校验扩到全链接集+双配置（Debug 半建树 FATAL/全缺 WARNING 保 Profile-only 工作流）；External↔Code 两份 include 清单互相点名防漂移 |

**驳回**：kimi L3 的跨后端 EnumerateFolder helper 抽取（为 ~35 行重复动 Null/Godot 两后端=scope creep；仅统一分隔符）；GLM §5.5 的 Debug 全量 FATAL（改两级制，理由见上）。
**待跑**：尺 1/2/4/5/6 人工点检（本轮修复全部落在冒烟盲区，点检前不具备判读条件）+ `-DCEE_ENABLE_FILAMENT=OFF` 全后端构建复跑（尺 8 欠账）。
