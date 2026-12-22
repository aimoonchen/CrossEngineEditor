# 里程碑一验收报告

2026-12-22 · `feature/sandbox-parity` · 产品及测试代码 `d734626` · Windows x64 profile

**A7 未通过，B4 未通过。** 样本编辑与保存读回已通过自动化验证。完整视觉与实际键鼠操作仍有缺口，系统剪贴板测试跳过。未建立里程碑标签，未推送。以下结果仅适用于本次构建、样本和操作。

## 验收依据

| 验收项 | 结论 | 证据和范围 |
| --- | --- | --- |
| A7 宿主、路径与部署 | 通过 | Null 11/11。原生 14 项通过、1 项跳过、0 项失败。两套 profile 重建、依赖检查与只读搬迁均通过 |
| A7 原版对照、资源与默认布局 | 部分通过 | [主窗、浮窗、选择器、材质与重启图](comparison.md)。官方 Qt 5.15.1 和 CEE Qt 6.11.1 的四组主窗与浮窗像素尺寸逐组相同。修正右下角、重启高度和材质裁切。菜单、灰阶、工具栏、标签及状态栏仍有可见差异 |
| A7 资产、面板和动作 | 自动化通过 | 资产选择与取消、过滤、两窗口、通知、动态工厂、布局损坏恢复、快捷键焦点和文档路由。[44 个动作](../actions-cee.csv) 中绑定 29 个，禁用 14 个，1 个只见于上游菜单。原始 URL 可读 174/291，独立磁盘资源 452 项与上游及部署一致 |
| A7 与 B4 失败保护 | 本次故障场景通过 | 临时文件短写、提交取消、原件被锁、原生回放和回滚同时失败。核对原始字节、恢复副本、存活对象选择、历史与重试。未实施物理断电或填盘 |
| B1 和 B2 原生编辑 | Luban 样本通过 | 七条命令逐步撤销与重做，重做第 4 步回到保存点。取消关闭两次，退出后重开，独立运行时只读核对原件和恢复文件各 5 个节点的键、父子、顺序、名称、禁用和局部变换 |
| B3 和 B4 交互 | 部分通过 | Qt 合成事件验证菜单、工具栏、焦点、Outliner 投放、吸附、旋转、缩放与 Esc。双屏 DPR 1/2 重测通过，副屏上窗口和表面均为 2.00。移除屏幕采用真实处理函数和模拟移除列表。没有物理拔线或人工键鼠签收 |
| B4 原生材质 | Godot 样本通过 | 新建、改值、取消关闭、撤销重做、预览、保存、关闭并用新进程读回。StandardMaterial3D.metallic 为 0.75。创建和重开得到的 512 × 512 预览 SHA256 一致，四组 UI 创建及重开均可见，关闭后切回场景 |
| B4 综合判定 | 未通过 | A7 是前置条件。还缺实际输入全流程与剪贴板正向证据。未把跳过折算为通过 |

## 后端能力清单

| 后端 | 已验证 | 边界 |
| --- | --- | --- |
| Null | 独立宿主、Prefab 和通用材质文档，拒绝无效修改 | 无原生场景读回承诺 |
| Luban | 受支持的 .lbp 子集，持久键、历史、保存、重开、旧版升级、失败保护，冒烟 50 帧 | 拒绝不支持的缩放及未知组件。SDK 头快照 cd2ed21，本地源码 5fbe26bcaa63，发布前需统一版本 |
| Godot | 4.8.dev，挂载临时工程、场景镜像、StandardMaterial3D 的 .tres 往返，冒烟 87 帧 | 纹理、复杂依赖、UID、嵌套实例与场景写回留给里程碑二 |
| Filament | 带空格路径的 Box GLB 加载及资源准备，冒烟 556 帧 | 无多场景、动画、外部 URI 或复杂 glTF 写回结论 |
| rbfx | 本轮配置关闭 | 未验完整链接、VFS、XML 读写 |
| Diligent 独立后端 | 本轮配置关闭 | 不从 Luban 的图形依赖推断该入口可用 |
| o3de | 未实现的参数以退出码 2 拒绝 | 官方 Editor 仅供对照，不作为宿主运行时 |

三个真实后端冒烟均启动、关闭各一次，violations=0。模板与场景使用副本。未承担主样本的后端不影响本期判定。

## 失败、后置与尚未验证

- **未通过**　完整视觉一致性和物理交互验收。原版材质普通关闭两次异常，使用官方自动化退出接口复测才正常。无法证明官方 HKCU 设置为空，也未拿到原版同一浮窗重启恢复的配对证据。
- **跳过**　Windows 独占非交互窗口站不可用，新建命名站返回错误 5。早期独立站复制成功，粘贴未触发。已接入剪贴板变化更新 Paste 的逻辑。需要在专用 Windows 会话复测系统剪切、复制与粘贴及单次命令数，保留用户交互剪贴板。
- **性能限制**　1,000 和 10,000 个节点的 100 次编辑分别增用 14,127,104 和 87,056,384 字节。10,000 节点撤销、重做、镜像重建分别耗时 41.61、45.26、46.97 秒。100,000 节点原生 100 次修改完成，宿主首次镜像 180 秒超时，缺宿主编辑和回放数据。已共享连续历史中相同的不可变快照，仍需优化镜像装入和回放。
- **缺服务后置**　游戏、模拟、音频、完整产品资产索引和预览、多视口、电影与脚本等服务。117 个未部署 URL 分属 TrackView 102、多视口 9、关卡选择及新建各 2、启动图 2。未逐一人工访测外链、系统文件选择器或旧插件 ABI。

## 命令与证据

从 `G:/CrossEngineEditor` 运行，分别在两套构建树的 `evidence/M1/` 查找同名日志。保留原有 0.2 基线。配置启用文档测试，未重建独立项目。

```powershell
cmake --preset windows -B build/sandbox-null -DCEE_ENABLE_DOCUMENT_TESTS=ON
cmake --preset windows-native -B build/sandbox-native -DCEE_ENABLE_DOCUMENT_TESTS=ON
foreach ($tree in 'build/sandbox-null', 'build/sandbox-native') {
    cmake --build $tree --config profile --target CrossEngineEditor --parallel 1
    ctest --test-dir $tree -C profile --output-on-failure --no-tests=error
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/check_no_atom.ps1 -BuildDir $tree
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_smoke_portable.ps1 -BuildDir $tree
}
$bin = (Resolve-Path build/sandbox-native/bin/profile).Path
$sample = Get-Content build/sandbox-native/evidence/M1/F8-samples.txt -First 1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_smoke_luban.ps1 -Bin $bin -Documents -GodotProject "$sample/Godot" -FilamentScene "$sample/Box with spaces.glb"
```

- 两套构建的 F8-config.log、F8-build.log、F8-ctest.log、F8-last.log、F8-noatom.log 和 F8-portable.log 分别记录配置、编译、全量结果、用例明细、依赖与搬迁验证。两套搬迁测试均仅取 Null 宿主所需文件，在拒写副本中验证文档、资源、资产浏览、面板及动作。
- 原生 F8-engines.log 与 F8-{luban,godot,filament}.err 记录 VS 18 x64 冒烟，F8-samples.txt 指向本次 Godot、Filament 和 Luban 编辑副本。F8-mixed/run.log 及其同目录 sandbox_Luban*.log 为 QT_SCREEN_SCALE_FACTORS 设置为 1、2 且 CEE_MIXED_DPI=1 的 RunLuban.cmake 补测，两个会话分别 450、90 帧。
- 关键反例与复现条件按[主记录第 6.3 节](../../../cee_independent.md) 的任务号检索。原生 F4-digests.txt 记录两个后端的实际文件路径与哈希。原版分发、模块路径及 Qt 版本见 F1-process.txt 和 F1-official-layout.log。官方对照目录为 `I:/CEE-F1-Official-2605`，SDK、测试项目、安装包及构建缓存均未提交。
