# F2 界面对照

2026-12-22 · Windows x64 · 英文 · Open Sans 12 像素

| 缩放 | 主窗口 | 浮动 Inspector | 资产选择 | 材质 |
| --- | --- | --- | --- |
| 100% | [官方](100/o3de-window.png) · [CEE](100/cee-window.png) | [官方](100/o3de-floating.png) · [CEE](100/cee-floating.png) | [官方](100/o3de-picker.png) · [CEE](100/cee-picker.png) | [官方](100/o3de-material.png) · [CEE](100/cee-material.png) |
| 150% | [官方](150/o3de-window.png) · [CEE](150/cee-window.png) | [官方](150/o3de-floating.png) · [CEE](150/cee-floating.png) | [官方](150/o3de-picker.png) · [CEE](150/cee-picker.png) | [官方](150/o3de-material.png) · [CEE](150/cee-material.png) |
| 200% | [官方](200/o3de-window.png) · [CEE](200/cee-window.png) | [官方](200/o3de-floating.png) · [CEE](200/cee-floating.png) | [官方](200/o3de-picker.png) · [CEE](200/cee-picker.png) | [官方](200/o3de-material.png) · [CEE](200/cee-material.png) |
| 主屏 100%，副屏 200% | [官方](mixed/o3de-window.png) · [CEE](mixed/cee-window.png) | [官方](mixed/o3de-floating.png) · [CEE](mixed/cee-floating.png) | [官方](mixed/o3de-picker.png) · [CEE](mixed/cee-picker.png) | [官方](mixed/o3de-material.png) · [CEE](mixed/cee-material.png) |

## 复现

- 官方 O3DE 26.05、Qt 5.15.1。使用独立桌面和 ScriptOnlyProject 副本。主窗经 PySide2 恢复普通窗口并固定内容区为 1600 × 900。浮动 Inspector，移到末块屏幕并设 400 × 500。打开 Asset Editor 的 Open 命令，在 AssetPickerDialog 可见时抓图后取消。MaterialEditor.exe 打开 SDK 的 basic_grey.material。原版进程不读取 CEE 的设置。保留原有 Windows 注册表，无法证明上游 QSettings 全为空。
- CEE profile、Qt 6.11.1。以空的独立用户目录运行 RunDocuments.cmake 的 A2，设 CEE_VISUAL_CASE 为 first，再以相同 SHARED_USER_ROOT 启动新进程，设为 restart。A3 使用包含三个 JSON 的副本。RunGodot.cmake 创建 StandardMaterial3D 后以第二进程重开。构建树 evidence/M1 下保存日志和其他截图。主屏原始缩放为 150%，三个单屏试验分别设置 QT_SCALE_FACTOR 为 0.6666666667、1、1.3333333333，混合屏使用 QT_SCREEN_SCALE_FACTORS 依次为 1 和 2。未修改系统缩放。
- 主窗口对比按内容区归一，外框为 1602 × 933 逻辑像素。程序通过 QWidget::grab 获取界面，原版的 DX12 原生表面未被此方法捕获。两种材质属于不同引擎，这组图只比较工具界面，不能据此推断着色一致。

## 差异与验证

- 主窗六个顶层菜单同序，原版初始最大化，CEE 默认普通窗口。原版在主工具栏右侧排列 Play Controls，CEE 左侧还有跨引擎场景和历史命令。两者的菜单字形、下划线、标签高度、面板灰阶、视口工具和状态栏内容有区别。CEE 的 ADS 面板保留自动隐藏、浮动和关闭按钮。原版根据屏幕分配比例，CEE 按可用编辑区域计算，因此缩放后分隔条位置没有逐像素重合。
- 对照 QtViewPaneManager::RestoreDefaultLayout，修复 Inspector 未占用右下角。ADS 的 setSplitterSizes 对尺寸列表长度有严格要求，隐藏面板也计入。复测检查 Inspector 在底部标签组右侧，Asset Browser 为当前页，Console 仍同组。
- 资产选择器都有搜索、树、预览、确认和取消。100% 原版 652 × 447，CEE 652 × 434。输入焦点、预选、按钮启用状态及列表内容取决于样本。两侧标题均有省略。原版材质为独立工具，有渲染管线、光照和模型选项，CEE 在宿主内提供后端属性和球体预览。
- 复现重启时窗口外框从 933 缩到 888、903、911 像素。记录表明首轮 Qt 回调收到的值正确，首次 Expose 之后宿主才变小。改为首次 Expose 后用已验收的几何数据恢复普通窗口，不持续监听用户调整。三档与混合屏的新进程均恢复到 1600 × 900，原生构建 evidence/M1/F2-expose 下保留恢复前后的数值、浮窗和重启图。
- 原版首次在遍历所有顶层窗口截图时崩溃，堆栈见 F1-probe-error.log。限定抓取目标后四组 Editor 主窗和浮窗均正常退出。资产选择器在关闭 autotest_mode 后由 QEvent::Show 确认。原版材质初次编译资源超时，限制临时项目的处理并发后打开成功。150% 和混合屏的 MaterialEditor 在关闭窗口时各出现一次 0xC0000005，改用官方 atomtools.general.exit 接口，两次重测退出码均为 0。没有给普通关闭流程签收。
- CEE 原先同时追加两个狭窄列，材质预览被裁切。改为在默认布局中复用左右标签组，保留用户已保存的停靠状态。默认打开时左侧预览 240、右侧属性 320 逻辑像素。关闭最后的文档时只切回同组仍打开的场景面板。长路径、标签标题仍会省略，部分属性需要水平滚动。修复前后分别见 F2-probe 和 F2-material 下的 material 子目录。
- [100% 重启](100/cee-restart.png) · [150% 重启](150/cee-restart.png) · [200% 重启](200/cee-restart.png) · [混合屏重启](mixed/cee-restart.png)。原版重复启动的初始图在 evidence/M1/F2 各倍率目录的 official/initial.png。原版保持启动最大化，尚未证明与 CEE 相同的脱离停靠后跨进程恢复行为。
