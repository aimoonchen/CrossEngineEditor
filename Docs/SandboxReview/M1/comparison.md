# F2 界面对照

2026-12-22 · Windows x64 · 英文 · Open Sans 12 像素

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

**混合档已在实测 1.00 和 2.00 的两块屏幕上重采。** 双屏使用 Qt 进程倍率，系统缩放未改。

## 操作与证据范围

沿用第二轮官方 O3DE 26.05、Qt 5.15.1 成对基准。第三轮重新测量官方菜单字体和选择器，使用 `I:/CEE-F1-Official-2605` 的 Editor.exe、ScriptOnlyProject 副本和独立桌面。没有重新构建原版。CEE 使用 Qt 6.11.1 profile。两侧均使用 en_US，应用字体 Open Sans 12 像素。主屏系统缩放 150%，分别以 QT_SCALE_FACTOR=0.6666666667、1、1.3333333333 取三组单倍率图。混合屏以 QT_SCREEN_SCALE_FACTORS=1;2 运行，没有改动系统设置。

1. 原生构建树 `evidence/M1/round2/F2` 中的 ref.py 调用官方自动化入口。项目 Editor/Scripts/bootstrap.py 在布局载入前将当前进程的 HKCU 映射到每档独立的临时分支。各档 settings.log 显示重定向前有 3 个键，重定向后首次启动时 O3DE/O3DE 设置为 0 个键。重启沿用该档分支，均见 fancyWindowLayouts/last 和 mainWindowState。不能证明 Python 启动前的所有设置或独立材质工具也为空。四组共八次退出码均为 0。完成采集后已清理这四个临时分支。
2. 两侧先抓首启图，再恢复普通窗口，固定外框 1602 × 933、内容 1600 × 900。将 Inspector 浮动并在末屏设置 400 × 500 后保持浮动退出。新进程直接抓取恢复状态。官方原生 DX12 表面不能由 QWidget::grab 完整捕获。CEE 的 A2 运行 Null，无渲染内容。
3. 同一构建树 `evidence/M1/round3/visual.ps1` 以每档独立空用户目录执行 RunDocuments.cmake，A2 的 CEE_VISUAL_CASE 依次为 first 和 restart，SHARED_USER_ROOT 保持一致。A3 以三个 JSON 验证选择和取消。RunGodot.cmake 分两次启动，创建与重开 standard.tres。出厂比例修正后四档全部重采，最终证据见 F2-tabs-final-{100,150,200,mixed}、F2-tabs-final-dimensions.txt 与 F2-tabs-final-digests.txt。中途系统只枚举一屏，F2-aligned-mixed 两窗实测均为 1.50，排除该结果。双屏恢复后用 F2-dual-mixed 首次重采，最终复测仍为双屏，LG HDR 4K 为 1.00，DELL P2715Q 为 2.00。实测首启 2538 × 1370、普通窗口 1602 × 933、浮窗 800 × 1000 和材质 1602 × 933 均与官方物理尺寸相同。重启时 CEE 仍为普通窗口，官方为 2538 × 1370。对照工具栏和停靠尺寸见各自 first/sandbox_A2.log。
4. 官方选择器从 Asset Editor 的 Open 命令打开，禁用 autotest_mode，QEvent::Show 后抓图并取消。官方 MaterialEditor.exe 打开 SDK 的 basic_grey.material。上轮初次遍历全部顶层窗口时崩溃，改为只抓目标窗口。150% 和混合屏的独立材质工具普通退出各有一次 0xC0000005，改用官方 atomtools.general.exit 才正常。此处没有签收普通退出。

## 修复和剩余差异

归一化后以下四个尺寸在两侧均相同，单位为逻辑像素。底部含标签栏，视口宽度不计分隔条。最大化首启及重启另见图中的原始状态。

| 缩放 | Outliner 宽 | Inspector 宽 | 底部高 | 视口宽 |
| --- | ---: | ---: | ---: | ---: |
| 100% | 323 | 421 | 441 | 850 |
| 150% | 323 | 421 | 360 | 850 |
| 200% | 323 | 384 | 270 | 887 |
| 混合屏 | 323 | 421 | 360 | 850 |

- **首启和恢复**　Qt 6.11.1 的 Windows 插件在 QWindowsWindow::setCustomMargins 中重新计算外框。AzQtComponents 现在通过 Windows 原生接口更新边距，保留系统给定的外框。旧实现运行时设置平台属性无效。三档首启由多 11、11、12 像素变为双方均 3840 × 2088，恢复普通窗口后均为 1602 × 933 逻辑像素。出厂布局采用工具宽度与可用区域比例下限。手调分隔、停靠或恢复后不再重分配。
- **最大化时的侧栏**　按上表顺序，官方左栏均宽 323，CEE 为 479、323、323、323。官方右栏宽 421、421、384、421，CEE 为 639、426、384、422。底栏同宽度档的高度一致。复测发现固定窄栏会违反已有布局测试的最小可用比例，因此保留左栏至少 1/8、右栏至少 1/6 的限制。宽屏首启宽度未完全对齐。
- **字体和命令**　重新在官方 Editor.exe 内查询 QFontInfo，菜单请求 Amazon Ember，实际为宋体 12 像素。CEE 在该字体缺失时优先回退 SimSun，本机原先为 Tahoma。四档六项宽度与官方一样，依次为 52、52、52、58、52、52。菜单栏 30、主工具栏 29、视口工具栏 39、状态栏 29，主工具图标 16 × 16。保留场景文件和历史工具。动画、Track View、Prefab、源控、资源处理依赖相应服务。图形表面、工具栏内容及主题细节仍有差异。
- **停靠**　修正 ADS 标签对齐、内容边距和禁用色，保留浮动、自动隐藏与关闭按钮。ADS 的 CElidingLabel 现对字体的小数宽度向上取整，并由标签容器承担留白。100% 复查 Entity Outliner、Inspector、Asset Browser 和 Material Inspector 字尾均完整。两侧右栏都延伸至底部，Asset Browser 与 Console 同组。官方重启时 100%、150%、混合屏的 Inspector 恢复为停靠，200% 保留浮窗。CEE 按要求保留浮窗。该结果只描述这组自动化运行。浮窗移动采用 Qt 几何接口。
- **资产选择**　搜索框打开时请求焦点，浏览器刷新换为标准图标。两侧均保留搜索、树、预览、确认和取消。在官方 Editor.exe 记录 Show、Resize 和 ParentChange，见 round3/F2/life/probe.log。100% 档客户区先为 AssetPickerDialog.ui 的 650 × 400，装饰窗口显示后原生顶边距从 14 变为 0，客户区扩到 650 × 414。按原版 359c297830 的 TitleBarOverdrawHandler_win.cpp，创建前用 Windows 默认逻辑 DPI 估算，显示时取实际窗口 DPI 并保留外框。四档外框现在均与官方相同，依次为 652 × 447、978 × 665、1304 × 880、652 × 447。未修改对话框初值。列表及按钮状态取决于样本，标题均有省略。
- **材质**　视口标签组显示文件名、脏标记和路径提示，右侧属性按 Godot 反射分组省去重复前缀，保留原生键。F4 新增 Open。四档材质图已随 F2-tabs-final 更新，用户根移到项目外，六个工具按钮均有图标并处于可见范围。关闭最后一份材质切回场景。长属性名或窄标签仍可能显示省略号。官方独立工具另有光照、模型和管线配置，Godot 球体用于验证预览与读回，不比较着色效果。四档创建与重读的预览 SHA256 均为 `138497E75408F329418E9E28EB738FE2309ADBB8551078EE1D8109EE64C8AAB2`。
