/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

// Standalone integration test. Load the exact module deployed beside the editor.
#include <Backends/LubanRuntime.h>
#include <Windows.h>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

int wmain(int argc, wchar_t** argv)
{
    using namespace CrossEngineEditor;
    CHECK(argc == 2 || argc == 3);
    HMODULE library = LoadLibraryW(L"CeeLubanRuntime.dll");
    CHECK(library);
    auto create = reinterpret_cast<CreateLubanRuntime>(GetProcAddress(library, "CreateCeeLubanV2"));
    CHECK(create);
    std::unique_ptr<LubanRuntime> runtime(create(L".", 42));
    CHECK(runtime && runtime->Nodes().size() == 1);
    const auto root = runtime->Nodes().front().m_id;
    const LubanPose pose{ { 1, 2, -3 }, { 0, 0, 0, 1 }, 2 };
    CHECK(!create(L".", 43));
    const auto gap = runtime->Create(root, {});
    const auto child = runtime->Create(root, pose);
    const auto leaf = runtime->Create(child, {});
    CHECK(root && gap && child && leaf);
    runtime->Destroy(gap); // Force Instantiate to renumber the remaining entities.
    runtime->SetProperties(child, "Parent", true);
    runtime->SetPose(leaf, child, pose);
    runtime->Tick(1.f / 60);
    const auto product = runtime->Bake();
    CHECK(product.size() > 64 && std::memcmp(product.data(), "LBAP", 4) == 0);
    std::vector<char> original(product.begin(), product.end());
    runtime->Destroy(child);
    CHECK(runtime->Nodes().size() == 1);
    runtime->Reset(43);
    CHECK(runtime->Load(original));
    const auto nodes = runtime->Nodes();
    CHECK(nodes.size() == 3 && nodes[1].m_parent == nodes[0].m_id && nodes[2].m_parent == nodes[1].m_id);
    CHECK(nodes[0].m_id == root && nodes[1].m_id == child && nodes[2].m_id == leaf);
    CHECK(nodes[1].m_disabled && std::strcmp(nodes[1].m_name, "Parent") == 0);
    CHECK(nodes[2].m_local.m_position[2] == -3 && nodes[1].m_local.m_scale == 2);
    // Prove a native snapshot can restore a deleted subtree with its original keys,
    // ordering and same-named siblings before allowing structural replay in the editor.
    CHECK(!runtime->Create(gap, {}));
    const auto sibling = runtime->Create(root, pose);
    CHECK(sibling && sibling != child && sibling != leaf);
    runtime->SetProperties(sibling, "Parent", false);
    const auto beforeDelete = runtime->Bake();
    std::vector<char> intact(beforeDelete.begin(), beforeDelete.end());
    runtime->Destroy(child);
    CHECK(runtime->Nodes().size() == 2);
    const auto removed = runtime->Bake();
    std::vector<char> afterDelete(removed.begin(), removed.end());
    CHECK(runtime->Load(intact));
    const auto restored = runtime->Nodes();
    CHECK(restored.size() == 4 && restored[3].m_id == leaf && restored[3].m_parent == child);
    CHECK(std::strcmp(restored[1].m_name, "Parent") == 0 && std::strcmp(restored[2].m_name, "Parent") == 0);
    const auto rebaked = runtime->Bake();
    CHECK(rebaked.size() == intact.size() && std::memcmp(rebaked.data(), intact.data(), intact.size()) == 0);
    CHECK(runtime->Load(afterDelete) && runtime->Nodes().size() == 2 && runtime->Nodes()[1].m_id == sibling);
    CHECK(runtime->Load(original));
    const auto roundTrip = runtime->Bake();
    CHECK(roundTrip.size() == original.size() && std::memcmp(roundTrip.data(), original.data(), original.size()) == 0);
    CHECK(!runtime->Load(roundTrip.first(roundTrip.size() - 1)));
    auto corrupt = original;
    corrupt.back() ^= 1;
    CHECK(!runtime->Load(corrupt));
    CHECK(runtime->Nodes().size() == 3);
    LubanPose badScale = pose;
    badScale.m_scale = 0;
    runtime->SetPose(leaf, child, badScale);
    CHECK(runtime->Bake().empty());
    runtime->SetPose(leaf, child, pose);
    CHECK(runtime->Bake().size() == original.size());
    runtime->Destroy(root);
    CHECK(runtime->Nodes().size() == 3);
    runtime->SetPose(child, leaf, {}); // would create a cycle
    CHECK(runtime->Nodes()[1].m_parent == root && runtime->Nodes()[1].m_local.m_scale == 2);
    const LubanPose rotated{ { -1, 7, 0 }, { 0, 1, 0, 0 }, 0.5f };
    runtime->SetPose(leaf, 0, rotated);
    runtime->SetProperties(leaf, "New name", false);
    runtime->Destroy(child);
    const auto moved = runtime->Nodes();
    CHECK(moved.size() == 2 && moved[1].m_parent == root);
    CHECK(!moved[1].m_disabled && std::strcmp(moved[1].m_name, "New name") == 0);
    CHECK(moved[1].m_local.m_scale == 0.5f && moved[1].m_local.m_rotation[1] == 1);
    const auto edited = runtime->Bake();
    CHECK(!edited.empty() && runtime->Load(edited));
    CHECK(runtime->Nodes().size() == 2);
    FILE* file = nullptr;
    CHECK(_wfopen_s(&file, argv[1], L"wb") == 0);
    CHECK(std::fwrite(original.data(), 1, original.size(), file) == original.size());
    CHECK(std::fclose(file) == 0);
    runtime.reset();
    runtime.reset(create(L".", 44));
    CHECK(runtime && runtime->Nodes().size() == 1);
    if (argc == 3)
    {
        CHECK(_wfopen_s(&file, argv[2], L"rb") == 0);
        std::vector<char> legacy(327);
        CHECK(std::fread(legacy.data(), 1, legacy.size(), file) == legacy.size());
        CHECK(std::fclose(file) == 0);
        CHECK(runtime->Load(legacy) && runtime->Nodes().size() == 3);
        const auto migratedId = runtime->Nodes()[2].m_id;
        const auto migrated = runtime->Bake();
        CHECK(migrated.size() > legacy.size() && runtime->Load(migrated));
        CHECK(runtime->Nodes()[2].m_id == migratedId);
    }
    runtime.reset();
    FreeLibrary(library);
    std::puts("Luban runtime tests passed");
    return 0;
}
