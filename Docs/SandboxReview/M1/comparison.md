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

## 操作与证据范围

本次沿用官方 O3DE 26.05、Qt 5.15.1 和上一轮官方选择器、材质图。重新采集官方首启、归一后的主窗、浮窗与重启，使用 `I:/CEE-F1-Official-2605` 的 Editor.exe、ScriptOnlyProject 副本和独立桌面。没有重新构建原版。CEE 使用 Qt 6.11.1 profile。两侧均使用 en_US，应用字体 Open Sans 12 像素。主屏系统缩放 150%，分别以 QT_SCALE_FACTOR=0.6666666667、1、1.3333333333 取三组单倍率图。混合屏以 QT_SCREEN_SCALE_FACTORS=1;2 运行，没有改动系统设置。

1. 原生构建树 `evidence/M1/round2/F2` 中的 ref.py 调用官方自动化入口。项目 Editor/Scripts/bootstrap.py 在布局载入前将当前进程的 HKCU 映射到每档独立的临时分支。各档 settings.log 显示重定向前有 3 个键，重定向后首次启动时 O3DE/O3DE 设置为 0 个键。重启沿用该档分支，均见 fancyWindowLayouts/last 和 mainWindowState。不能证明 Python 启动前的所有设置或独立材质工具也为空。四组共八次退出码均为 0。完成采集后已清理这四个临时分支。
2. 两侧先抓首启图，再恢复普通窗口，固定外框 1602 × 933、内容 1600 × 900。将 Inspector 浮动并在末屏设置 400 × 500 后保持浮动退出。新进程直接抓取恢复状态。官方原生 DX12 表面不能由 QWidget::grab 完整捕获。CEE 的 A2 运行 Null，无渲染内容。
3. 同一构建树 `evidence/M1/round2/visual.ps1` 以每档独立空用户目录执行 RunDocuments.cmake，A2 的 CEE_VISUAL_CASE 依次为 first 和 restart，SHARED_USER_ROOT 保持一致。A3 以三个 JSON 验证选择和取消。RunGodot.cmake 分两次启动，创建与重开 standard.tres。四组结果在 F2-final-100、F2-final-150、F2-final-200、F2-final-mixed。对照工具栏和停靠尺寸见各自 first/sandbox_A2.log。
4. 官方选择器从 Asset Editor 的 Open 命令打开，禁用 autotest_mode，QEvent::Show 后抓图并取消。官方 MaterialEditor.exe 打开 SDK 的 basic_grey.material。上轮初次遍历全部顶层窗口时崩溃，改为只抓目标窗口。150% 和混合屏的独立材质工具普通退出各有一次 0xC0000005，改用官方 atomtools.general.exit 才正常。此处没有签收普通退出。

## 修复和剩余差异

归一化后以下四个尺寸在两侧均相同，单位为逻辑像素。底部含标签栏，视口宽度不计分隔条。最大化首启及重启另见图中的原始状态。

| 缩放 | Outliner 宽 | Inspector 宽 | 底部高 | 视口宽 |
| --- | ---: | ---: | ---: | ---: |
| 100% | 323 | 421 | 441 | 850 |
| 150% | 323 | 421 | 360 | 850 |
| 200% | 323 | 384 | 270 | 887 |
| 混合屏 | 323 | 421 | 360 | 850 |

- 首启改为最大化。主菜单六项顺序相同，菜单栏 30、主工具栏 29、视口工具栏 39、状态栏 29，主工具图标 16 × 16。Asset Editor 在左，Play Controls 在右。保留场景文件和历史工具。原版动画、Track View 以及 Prefab、源控、资源处理状态等依赖相应服务。CEE 展示已接入的操作、选中数量和后端。菜单请求 Amazon Ember 12 像素，Qt 6 本机实际回退到 Tahoma，字形、抗锯齿和助记键下划线仍有差异。
- 对照 QtViewPaneManager 和 ADS 行为，采用 3 像素分隔条、深色标签条和 #444444 工作区，去掉重复的活动标签关闭按钮。面板继续使用 ADS 的自动隐藏、浮动和关闭入口。原版与 CEE 都保持 Inspector 占用右下角，Asset Browser 与 Console 同组。初次将 4K 最大化窗口缩回普通窗口时，两侧保留 575、767 像素，中央只剩 252 像素。复测时根据可用区域重新分配出厂布局，手调分隔条、更改停靠或恢复工作区后停止。首启图的物理宽度相同，CEE 高度在 100%、150%、200%、混合屏依次多 11、11、12、11 像素。最大化时的比例、标题内边距、按钮和图形表面仍有差异。
- 官方重启时 100%、150%、混合屏的 Inspector 恢复为停靠，200% 保留了浮窗。这是本次自动化运行结果，不能外推为所有用户的默认行为。CEE 按布局恢复要求保留浮窗，另以 sandbox_scale_restart 验证主副屏缩放因子互换。浮窗移动采用 Qt 几何接口，未做物理热拔或人工跨屏拖动。
- 官方选择器和 CEE 均保留搜索、树、预览、确认和取消。100% 下为 652 × 447 和 652 × 433。按钮状态和列表内容取决于样本，两侧标题有省略。CEE 默认材质预览从左侧移到视口标签组，右侧属性工具栏显示文件名和完整路径提示，五个按钮均检查图标及可见范围。关闭最后一份材质后切回场景，保留已保存的旧布局。较长的属性名仍会省略。官方独立工具另有光照、模型和管线配置，Godot 球体预览仅用于验证原生读回与界面，不比较着色效果。
