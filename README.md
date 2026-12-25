# CrossEngineEditor

独立 Qt 6 跨引擎编辑器。宿主位于 `Code/Editor`，随项目构建的工具框架位于 `Code/Framework`。依赖、后端配置和验证结果见 [独立迁移方案](cee_independent.md)。

独立程序支持 Null、Godot、Filament 和 rbfx。Luban 使用本仓库的通用编辑器框架，原生后端和应用入口位于 Luban 主仓的 `editor/`。开发 Luban 编辑器时请在主仓使用 `windows-editor` 预设。

在已备齐第三方包的 Windows x64 环境中可以从源码构建。第一次配置默认仅启用 Null。已有构建目录沿用缓存中的后端选项。

```powershell
cmake --preset windows
cmake --build --preset windows --parallel 2
ctest --preset windows
& ./build/windows/bin/profile/CrossEngineEditor.exe --engine=null
```

`Plan.md`、`Progress.md`、各迁移记录和评审保留原仓库历史。当前构建以本目录的 CMake 工程为准。
