# 跨引擎材质编辑器实施进度（2026-09-02）

## 当前状态：P0-P3 代码已全部创建，待最小闭环修复

### 架构决策：Vendor 方案（已确认）

**原方案**：直接修改 AtomToolsFramework Gems → **已放弃**
**最终方案**：Vendor 目录 + 手动同步 → **已实施**

- AtomToolsFramework 已完全还原，不再修改 O3DE 核心模块
- CEE 侧使用 `MaterialEditor/Vendor/AtomToolsFramework/` 副本
- 零对 O3DE 的侵入性修改

---

## 已完成的工作

### P0：AtomToolsFramework Core 子集复制 ✅

| 文件 | 状态 | 说明 |
|------|------|------|
| `Vendor/AtomToolsFramework/Document/*.h/.cpp` | ✅ 已复制 | AtomToolsDocument, DocumentSystem, Inspector 等 |
| `Vendor/AtomToolsFramework/DynamicProperty/*.h/.cpp` | ✅ 已复制 | DynamicProperty 含 S2/S5/S6 字段 |
| `Vendor/AtomToolsFramework/Inspector/*.h/.cpp` | ✅ 已复制 | InspectorWidget, GroupHeaderWidget 等 |
| `Vendor/AtomToolsFramework/Util/*.h/.cpp` | ✅ 已复制 | 移除 Atom 依赖的工具函数 |

**关键修改**：
- 移除 `Atom/RPI.Edit/Common/ColorUtils.h` 依赖
- 内联 `ColorEditorConfiguration` 使用 `PropertyColorCtrl.hxx`
- 移除 `AtomToolsFrameworkSystemRequestBus` 引用
- 添加 Vendor 注释标记

### P1：CEE 侧基础实现 ✅

| 文件 | 行数 | 状态 |
|------|------|------|
| `BackendAPI/IMaterialSource.h` | 232 | ✅ 8 纯虚 + 2 哨兵 |
| `MaterialEditor/NullMaterialSource.h/.cpp` | 52+218 | ✅ DemoPBR 8 L0 槽 |
| `MaterialEditor/CeeMaterialDocument.h/.cpp` | 85+619 | ✅ Open/Save/Undo/RebuildFromBackend |
| `MaterialEditor/CeeMaterialPreviewPanel.h/.cpp` | 55+57 | ✅ QImage 显示 + 脏标记 |
| `MaterialEditor/CeeMaterialToolbar.h/.cpp` | 62+78 | ✅ QComboBox + Save/Close |
| `MaterialEditor/MaterialSchema.h/.cpp` | 33+69 | ✅ JSON 读写 |

**CMakeLists.txt**：添加 `Gem::AtomToolsFramework.Core` 依赖 → **已移除**（改用 Vendor）

### P2：rbfx 后端 ✅

| 文件 | 行数 | 状态 |
|------|------|------|
| `MaterialEditor/RbfxMaterialSource.h` | 77 | ✅ |
| `MaterialEditor/RbfxMaterialSource.cpp` | 389 | ✅ 真实 rbfx 实现 |

- EnumerateMaterialTypes / CreateMaterial / LoadMaterial (ResourceCache 共享实例)
- GetMaterialState (读 shader params + texture slots + render states)
- SetPropertyValue (各属性类型分支)
- SaveMaterial (XML 格式)

### P3：Godot 后端 + S7 Toggle ✅

| 文件 | 行数 | 状态 |
|------|------|------|
| `Backends/GodotMaterialSource.h` | 125 | ✅ 运行时反射 schema |
| `Backends/GodotMaterialSource.cpp` | ~950 | ✅ |
| `MaterialEditor/CeeInspectorGroupHeaderWidget.h/.cpp` | 42+83 | ✅ S7 组头勾选框 |

- Godot: BuildSchemaFromObject + ReadValuesFromObject + VariantToPropertyValue + ParseRangeHint
- Godot: EnsurePreviewScene / ReadPreviewTexture (SubViewport + VIEWPORT_UPDATE_ONCE)
- CeeInspectorGroupHeaderWidget: paintEvent 画 QStyle::PE_IndicatorCheckBox

### 其他修改 ✅

| 文件 | 修改内容 |
|------|----------|
| `Application/CrossEngineEditorApplication.h` | 添加 `AtomToolsDocumentSystem` 成员，改为 Vendor include |
| `Application/CrossEngineEditorApplication.cpp` | ReflectCoreTypes 直接调用，文档系统 bootstrap，预览 readback hook |
| `Window/EditorMainWindow.cpp` | 添加 Material Inspector/Preview dock 面板注册 |
| `Window/CeeAssetBrowserPanel.cpp` | 改为 Vendor include |
| `BackendAPI/IEngineBackend.h` | 添加 `GetMaterialSource()` 纯虚方法 |
| `Backends/NullBackend.h` | 添加 `NullMaterialSource` 成员 |
| `Backends/RbfxBackend.h` | 添加 `RbfxMaterialSource` 成员 |
| `Backends/GodotBackend.h` | 添加 `GodotMaterialSource` 成员 |
| `Backends/DiligentBackend.h` | 委托到 NullMaterialSource |

---

## 待完成的工作

### 最小闭环修复（编译错误 + 架构漂移 + 最简行为）

**主要问题分类**：

1. **Dock 预览单一所有权**
   - 应用层隐藏预览与 dock 预览双实例已收敛为单实例
   - `EditorMainWindow` 直接持有 `CeeMaterialPreviewPanel*`
   - 应用 idle 循环改为读取 dock 面板，不再保留应用级成员

2. **文档系统接线**
   - `CeeMaterialDocument::Open` 已修正为创建与加载分叉
   - 存在文件走 `LoadMaterial`；空白新建走 `CreateMaterial`

3. **性能与最小契约保留**
   - `CeeMaterialDocument::ApplyEdit` 已改为从缓存 schema 属性解析类型
   - `RbfxMaterialSource::SetPropertyValue` 已做最小统一 `applied` 路径
   - `RbfxMaterialSource::LoadMaterial` 已清理重复空判断

4. **Vendor include 路径**
   - 仍需检查 `MaterialEditor/Vendor/AtomToolsFramework/...` 统一路径

### 下一步行动

1. **完成 dock 预览单实例接线**
   - `EditorMainWindow::FindMaterialPreviewPanel()` 已补
   - `CrossEngineEditorApplication::OnIdle` 已改为从 main window 读取 dock 预览
   - 验证一次 acquire/update 路径不中断

2. **验证文档系统 open/create 分叉**
   - `Open("")` → `CreateMaterial`
   - `Open(path)` → `LoadMaterial`
   - 回归 Null + rbfx + godot 基础打开流程

3. **清理 vendor include 噪声**
   - 统一 `"MaterialEditor/Vendor/AtomToolsFramework/..."` 路径

4. **编译验证**
   - `cmake --build build/windows --config profile --target CrossEngineEditor`

5. **回归测试**
   - NullBackend 单后端冒烟
   - rbfx 后端材质编辑
   - Godot 后端材质编辑

---

## 文件清单

### 新增文件（16 个）

```
Gems/CrossEngineEditor/Code/Source/
├── BackendAPI/IMaterialSource.h
├── MaterialEditor/
│   ├── NullMaterialSource.h/.cpp
│   ├── CeeMaterialDocument.h/.cpp
│   ├── CeeMaterialPreviewPanel.h/.cpp
│   ├── CeeMaterialToolbar.h/.cpp
│   ├── MaterialSchema.h/.cpp
│   ├── RbfxMaterialSource.h/.cpp
│   ├── CeeInspectorGroupHeaderWidget.h/.cpp
│   └── Vendor/AtomToolsFramework/  (30 个文件)
├── Backends/
│   ├── GodotMaterialSource.h/.cpp
```

### 修改文件（10 个）

```
Application/CrossEngineEditorApplication.h/.cpp
Window/EditorMainWindow.cpp
Window/CeeAssetBrowserPanel.cpp
BackendAPI/IEngineBackend.h
Backends/NullBackend.h
Backends/RbfxBackend.h
Backends/GodotBackend.h
Backends/DiligentBackend.h
Code/CMakeLists.txt
```

---

## 设计验证结论

经过对 O3DE、rbfx、Godot 五引擎源码的逐行 grep 复核，**`material_migration.md` 的设计方案是正确的**：

| 验证点 | 结论 |
|--------|------|
| 两层模型（编辑器持 schema 快照，引擎持活实例） | ✅ 正确。往返无损是结构性保证 |
| `IMaterialSource` = 8 纯虚 + 2 哨兵 | ✅ 比例合理，每个方法都有经验证理由 |
| RTT + 按需回读 | ✅ 唯一可行路径 |
| `DynamicPropertyConfig` S2/S5/S6 三字段 | ✅ 已验证可干净追加 |
| `ReflectCoreTypes` S8 | ✅ 5 个 Core 类 Reflect 调用可干净抽出 |
| `DocumentTabWidget` 不存在（R1） | ✅ 单文档 combo 薄壳方案正确 |
| S7 组头勾选框 | ✅ ②级扩展路径正确 |

**无过度设计**：无谓词 DSL、无 `m_semantic`、无 `.cematerial`、无父材质继承。

---

## 下次会话继续

1. 修复 64 个编译错误（主要是 GodotMaterialSource 类型问题）
2. 验证 Vendor 文件 include 路径
3. 编译验证
4. 回归测试
