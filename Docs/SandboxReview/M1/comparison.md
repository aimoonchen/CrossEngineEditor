# F2 界面对照

2026-12-23 · Windows x64 · 英文 · Open Sans 12 像素

| 缩放 | 主窗口 | 浮动 Inspector | 资产选择 | 材质 |
| --- | --- | --- | --- |
| 100% | [官方](100/o3de-window.png) · [CEE](100/cee-window.png) | [官方](100/o3de-floating.png) · [CEE](100/cee-floating.png) | [官方](100/o3de-picker.png) · [CEE](100/cee-picker.png) | [官方](100/o3de-material.png) · [CEE](100/cee-material.png) |
| 150% | [官方](150/o3de-window.png) · [CEE](150/cee-window.png) | [官方](150/o3de-floating.png) · [CEE](150/cee-floating.png) | [官方](150/o3de-picker.png) · [CEE](150/cee-picker.png) | [官方](150/o3de-material.png) · [CEE](150/cee-material.png) |
| 200% | [官方](200/o3de-window.png) · [CEE](200/cee-window.png) | [官方](200/o3de-floating.png) · [CEE](200/cee-floating.png) | [官方](200/o3de-picker.png) · [CEE](200/cee-picker.png) | [官方](200/o3de-material.png) · [CEE](200/cee-material.png) |
| 主屏 100%，副屏 200% | [官方](mixed/o3de-window.png) · [CEE](mixed/cee-window.png) | [官方](mixed/o3de-floating.png) · [CEE](mixed/cee-floating.png) | [官方](mixed/o3de-picker.png) · [CEE](mixed/cee-picker.png) | [官方](mixed/o3de-material.png) · [CEE](mixed/cee-material.png) |

| 缩放 | 初始状态 | 同目录重启 | CEE 重启浮窗 | CEE 材质重开 |
| --- | --- | --- | --- | --- |
| 100% | [官方](100/o3de-initial.png) · [CEE](100/cee-initial.png) | [官方](100/o3de-restart.png) · [CEE](100/cee-restart.png) | [Inspector](100/cee-restart-floating.png) | [StandardMaterial3D](100/cee-reopen.png) |
| 150% | [官方](150/o3de-initial.png) · [CEE](150/cee-initial.png) | [官方](150/o3de-restart.png) · [CEE](150/cee-restart.png) | [Inspector](150/cee-restart-floating.png) | [StandardMaterial3D](150/cee-reopen.png) |
| 200% | [官方](200/o3de-initial.png) · [CEE](200/cee-initial.png) | [官方](200/o3de-restart.png) · [官方浮窗](200/o3de-restart-floating.png) · [CEE](200/cee-restart.png) | [Inspector](200/cee-restart-floating.png) | [StandardMaterial3D](200/cee-reopen.png) |
| 混合屏 | [官方](mixed/o3de-initial.png) · [CEE](mixed/cee-initial.png) | [官方](mixed/o3de-restart.png) · [CEE](mixed/cee-restart.png) | [Inspector](mixed/cee-restart-floating.png) | [StandardMaterial3D](mixed/cee-reopen.png) |

## 采集条件

官方样本沿用 I:/CEE-F1-Official-2605 的 O3DE 26.05 和 Qt 5.15.1。CEE 使用 Qt 6.11.1、profile、en_US 和 Open Sans 12 像素。Windows 实机在 F6 为 LG 150%、Dell 200%，round4 的 F2 最后一批采集时均为 150%。四组对照采用进程内倍率，前三组 QT_SCREEN_SCALE_FACTORS 设为 1.5;1.5，QT_SCALE_FACTOR 分别为 0.6666666667、1 和 1.3333333333。混合组仅设 QT_SCREEN_SCALE_FACTORS 为 1;2。两屏实际系统 DPI 下的输入测试见[验收报告](acceptance.md)。

1. 原生构建树 `evidence/M1/round2/F2` 中的 ref.py 调用官方自动化入口。项目 Editor/Scripts/bootstrap.py 在布局载入前将当前进程的 HKCU 映射到每档独立的临时分支。各档 settings.log 显示重定向前有 3 个键，重定向后首次启动时 O3DE/O3DE 设置为 0 个键。重启沿用该档分支，均见 fancyWindowLayouts/last 和 mainWindowState。不能证明 Python 启动前的所有设置或独立材质工具也为空。四组共八次退出码均为 0。完成采集后已清理这四个临时分支。
2. 两侧先抓首启图，再恢复普通窗口，固定外框 1602 × 933、内容 1600 × 900。将 Inspector 浮动并在末屏设置 400 × 500 后保持浮动退出。新进程直接抓取恢复状态。官方原生 DX12 表面不能由 QWidget::grab 完整捕获。CEE 的 A2 运行 Null，无渲染内容。
3. 官方选择器从 Asset Editor 的 Open 进入，显示后抓图并取消。MaterialEditor.exe 使用 basic_grey.material。上轮 150% 和混合屏普通退出各出现一次 0xC0000005，改由官方 atomtools.general.exit 退出。普通退出未签收。
4. CEE 的本轮证据位于 build/sandbox-native/evidence/M1/round5，保留 round4 原图与日志。visual-all.ps1 分四组执行 visual.ps1，各组使用独立的全新用户目录。RunDocuments 的 A2 先后以 first、restart 使用同一目录。A3 使用三个 JSON 验证选择、取消及焦点。RunGodot 在两个进程中创建、重开 standard.tres。对照文件为 F2-index-{100,150,200,mixed}、F2-index-dimensions.txt、F2-index-layout.log、F2-index-visual.log 和 F2-index-digests.txt。系统级输入另测，图中浮窗由 Qt 接口先移动到目标屏再设置客户区尺寸。

## 四档实测

两侧首启的左右栏宽度和底部高度均符合下表。普通窗口按 1600 × 900 内容区比较，同时保留左栏至少 1/8、右栏至少 1/6 的可用宽度检查。栏宽、底部高和普通视口宽为逻辑像素，底部含标签，视口不含分隔条。首启外框和 Inspector 客户区为物理像素。

| 缩放 | 首启外框 | Outliner | Inspector | 底部高 | 普通视口宽 | 浮窗客户区 |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| 100% | 3840 × 2088 | 323 | 421 | 441 | 850 | 400 × 500 |
| 150% | 3840 × 2088 | 323 | 421 | 360 | 850 | 600 × 750 |
| 200% | 3840 × 2088 | 323 | 384 | 270 | 887 | 800 × 1000 |
| 混合屏 | 2538 × 1370 | 323 | 421 | 360 | 850 | 800 × 1000 |

- **首启与重启**　旧版 100% 最大化左右栏为 479 和 639。现按用户确认的宽屏标准直接对齐官方 323 和 421。200% 用较窄的可用区域。普通外框和材质外框两侧依次均为 1602 × 933、2403 × 1400、3204 × 1866、1602 × 933。重启时 CEE 依照保存的普通尺寸恢复，Inspector 客户区仍为 400 × 500 逻辑像素。官方 100%、150% 和混合屏恢复成最大化及停靠，200% 主窗为 3204 × 1880 且保留浮窗。CEE 保留用户布局这一要求，重启截图差异仍在。
- **工具栏与图标**　上游 EditorWindow 样式未命中 CEE 的主窗，新增仅作用于宿主的 2 像素深色边线，状态栏分开显示选择和后端，长项目路径中间省略。菜单、主工具栏、视口栏和状态栏高度为 30、29、39、29。六个菜单项宽度分别为 52、52、52、58、52、52。菜单请求 Amazon Ember，本机实际回退 SimSun。Qt 版本间仍有字形、抗锯齿差异。主工具图标 16 × 16。保留可用的文件、历史、操作柄、坐标空间和速度入口，吸附紧跟变换工具。动画、Track View、Prefab 编辑模式等依赖未接入的服务。
- **面板**　分隔条为 #111111。Entity Outliner、Inspector 标签加宽，底部 Asset Browser 与 Console 合组，Inspector 延伸到底部。ADS 的浮动、自动隐藏和关闭按钮保留。官方项目浏览器含 SDK 索引及缩略图，Null 空项目与 Godot 临时项目按自身内容展示。原生 DX12 与 Null 的表面内容不可直接比较。
- **资产选择**　四组外框两侧同为 652 × 447、978 × 665、1304 × 880 和 652 × 447。窗口装饰完成后，模态窗口的焦点目标为 textSearch，初始选中、确认、取消和回填保持正确。初测灰底。复测在隔离桌面用 Qt 激活模态顶层，检查实际焦点、对取消用例发送 Qt 合成首字符，搜索框获得焦点时为白底，标题两侧均有省略。客户区与边框变化的记录在 round3/F2/life/probe.log。
- **材质**　CEE 在共享的中央标签预览原生 StandardMaterial3D，右栏反射属性保留 Godot 分组。ADS 初始化后重新应用材质标签样式，四档选中线宽分别为 181、271、362、181 物理像素。工具栏使用 UI20 的打开、保存和历史图标。文档列表刷新核对两份修改标记、当前 ID 和路径，关闭后清空旧图，禁用保存、关闭和历史按钮。预览支持适应窗口、25% 到 200% 的显示像素缩放和透明网格。创建和重开时均在预览内容区比较绘制结果并检查文档保持干净。四档的两份 512 × 512 原生图像 SHA256 均为 138497E75408F329418E9E28EB738FE2309ADBB8551078EE1D8109EE64C8AAB2。官方独立窗口依赖 Atom 的模型、光照和渲染管线。此处只验通用控件、可编辑状态和原生重开，不比较两种渲染器的着色效果。

## 本次复核结果

F2-current、F2-menu 中 A3 错把菜单首项 New Folder 当成 New Material，未计通过。现按创建器 ID 断言。F2-actions 四档通过后复看图像，发现新建的 standard.tres 直到重启才出现，追加保存成功后按需刷新和索引断言。以上尺寸和截图以 F2-index 为准。20 个阶段均以零失败退出。官方截图、旧版现场及人工副本保留。Godot 临时工程中的 initial.png 来自首启取证，standard.tres 已在保存后显示。round4 和 round5 都有 Qt 在 Windows 上设置线程优先级失败的警告，未见恢复线程失败或原生会话违规，未改 Qt。

- **样式和图标**　视口 Perspective 预留下拉箭头间距，刷新使用已有 AzQtComponents 单色图标。保持主工具栏和视口栏高度。资产浏览器补上原版类型筛选按钮。支持十类源文件扩展名、多个类型取并集、保留命中子项的目录和清空筛选。Godot Resource 包括多类资源，未把所有 .tres 认定为材质。
- **资产与材质**　支持创建的后端在可写目录提供 New Material，使用同一文档服务。Qt 自动测试确认取消不生成文件，创建、关闭和重开成功。从源文件行新建目录时传入父目录，创建后刷新。工具栏和文档接口保存新材质后都能更新共享模型。Luban 未提供原生材质类型，禁用新建与打开并说明原因。
- **保留差异**　保留 Qt 字形差别、ADS 的浮窗与自动隐藏按钮、用户工作区恢复以及集成式材质预览。项目缩略图、产品索引和 Atom 光照环境依赖未接入的服务。通用编辑控件按功能、可达性和重启状态验收。
