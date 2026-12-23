/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

// Standalone integration test. Load the exact module deployed beside the editor.
#include <Backends/LubanRuntime.h>
#include <Windows.h>
#include <psapi.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <algorithm>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <string>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

// One line per node in breadth-first sibling order. IDs are decimal uint64_t,
// followed by disabled, position XYZ, rotation XYZW, scale and a quoted UTF-8 name.
static int Verify(const wchar_t* file, const wchar_t* expected, CrossEngineEditor::LubanRuntime& runtime)
{
    std::ifstream input(std::filesystem::path(file), std::ios::binary | std::ios::ate);
    CHECK(input && input.tellg() > 0);
    std::vector<char> product(static_cast<size_t>(input.tellg()));
    CHECK(input.seekg(0).read(product.data(), static_cast<std::streamsize>(product.size())));
    CHECK(runtime.Load(product));
    std::ifstream manifest{ std::filesystem::path(expected) };
    CHECK(manifest);
    const auto nodes = runtime.Nodes();
    CHECK(!nodes.empty());
    for (const auto& node : nodes)
    {
        uint64_t id{}, parent{};
        bool disabled{};
        CrossEngineEditor::LubanPose pose;
        std::string name;
        CHECK(manifest >> id >> parent >> disabled);
        for (auto& value : pose.m_position)
        {
            CHECK(manifest >> value);
        }
        for (auto& value : pose.m_rotation)
        {
            CHECK(manifest >> value);
        }
        CHECK(manifest >> pose.m_scale >> std::quoted(name));
        std::printf("Verify node %llu parent %llu %s\n", node.m_id, node.m_parent, node.m_name);
        CHECK(node.m_id == id && node.m_parent == parent && node.m_disabled == disabled && name == node.m_name);
        CHECK(std::equal(std::begin(pose.m_position), std::end(pose.m_position), node.m_local.m_position));
        CHECK(std::equal(std::begin(pose.m_rotation), std::end(pose.m_rotation), node.m_local.m_rotation));
        CHECK(pose.m_scale == node.m_local.m_scale);
    }
    CHECK((manifest >> std::ws).eof());
    std::puts("Luban read-only verification passed");
    return 0;
}

// Native baseline for the editor measurements. A bounded fanout avoids
// measuring a pathological linked list of siblings while building the scene.
static int Benchmark(CrossEngineEditor::LubanRuntime& runtime, int count)
{
    using namespace std::chrono;
    CHECK(count == 1000 || count == 10000 || count == 100000);
    const auto memory = []()
    {
        PROCESS_MEMORY_COUNTERS_EX stats{};
        return K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&stats),
            sizeof(stats)) ? stats.PrivateUsage : 0;
    };
    auto time = steady_clock::now();
    const auto elapsed = [&]()
    {
        const auto end = steady_clock::now();
        const auto ms = duration<double, std::milli>(end - time).count();
        time = end;
        return ms;
    };
    std::vector<uint64_t> ids{runtime.Nodes().front().m_id};
    for (int i = 1; i < count; ++i)
    {
        ids.push_back(runtime.Create(ids[(i - 1) / 32], {}));
        CHECK(ids.back());
    }
    const auto bytes = runtime.Bake();
    CHECK(!bytes.empty());
    const auto productSize = bytes.size();
    FILE* file{};
    CHECK(!_wfopen_s(&file, L"scene.lbp", L"wbx"));
    CHECK(std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size() && !std::fclose(file));
    CHECK(runtime.Load(bytes) && runtime.Nodes().size() == count);
    std::printf("fixture nodes=%d bytes=%zu build_and_verify_ms=%.3f\n", count, productSize, elapsed());
    std::fflush(stdout);
    std::vector<std::vector<char>> history;
    const auto start = memory();
    CHECK(start);
    const auto capture = [&]()
    {
        const auto snapshot = runtime.Bake();
        history.emplace_back(snapshot.begin(), snapshot.end());
    };
    elapsed();
    for (int i = 1; i <= 100; ++i)
    {
        MEMORYSTATUSEX available{sizeof(available)};
        CHECK(GlobalMemoryStatusEx(&available) && available.ullAvailPageFile > (1024ull << 20) + 4 * productSize);
        capture();
        CrossEngineEditor::LubanPose move;
        move.m_position[0] = float(i);
        runtime.SetPose(ids.back(), ids[(count - 2) / 32], move);
        capture();
        CHECK(history.back().size() == productSize && history.back() != history[history.size() - 2]);
    }
    const double edits = elapsed();
    const auto end = memory();
    CHECK(end);
    CHECK(runtime.Load(history[198]));
    const auto undo = elapsed();
    CHECK(runtime.Load(history[199]));
    const auto redo = elapsed();
    const auto nodes = runtime.Nodes();
    const auto enumerate = elapsed();
    CHECK(nodes.size() == count && std::any_of(nodes.begin(), nodes.end(), [&](const auto& n)
        { return n.m_id == ids.back() && n.m_local.m_position[0] == 100.f; }));
    std::printf("native nodes=%d private_delta=%lld retained=%zu edits100_ms=%.3f undo_load_ms=%.3f redo_load_ms=%.3f enumerate_ms=%.3f\n",
        count, static_cast<long long>(end) - static_cast<long long>(start), productSize * history.size(), edits, undo, redo, enumerate);
    return 0;
}

int wmain(int argc, wchar_t** argv)
{
    using namespace CrossEngineEditor;
    const bool benchmark = argc == 3 && std::wcscmp(argv[1], L"--benchmark") == 0;
    const bool verify = argc > 1 && std::wcscmp(argv[1], L"--verify") == 0;
    const bool generate = argc > 1 && std::wcscmp(argv[1], L"--generate") == 0;
    CHECK(verify ? argc == 4 : generate ? (argc == 4 || argc == 5) :
        (benchmark || ((argc == 2 || argc == 3) && argv[1][0] != L'-')));
    HMODULE library = LoadLibraryW(L"CeeLubanRuntime.dll");
    CHECK(library);
    auto create = reinterpret_cast<CreateLubanRuntime>(GetProcAddress(library, "CreateCeeLubanV3"));
    CHECK(create);
    std::unique_ptr<LubanRuntime> runtime(create(L".", 42));
    CHECK(runtime && runtime->Nodes().size() == 1);
    if (benchmark)
    {
        const auto result = Benchmark(*runtime, _wtoi(argv[2]));
        runtime.reset();
        FreeLibrary(library);
        return result;
    }
    if (verify)
    {
        const int result = Verify(argv[2], argv[3], *runtime);
        runtime.reset();
        FreeLibrary(library);
        return result;
    }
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
    const uint64_t duplicate[]{ sibling, sibling }, wrongParent[]{ leaf, child }, reversed[]{ sibling, child };
    CHECK(!runtime->SetChildOrder(root, duplicate) && !runtime->SetChildOrder(root, wrongParent));
    CHECK(!runtime->SetChildOrder(root, std::span(reversed).first(1)));
    CHECK(runtime->Nodes()[1].m_id == child);
    CHECK(runtime->SetChildOrder(root, reversed));
    const auto reordered = runtime->Bake();
    CHECK(!reordered.empty() && runtime->Load(reordered));
    const auto ordered = runtime->Nodes();
    CHECK(ordered.size() == 4 && ordered[1].m_id == sibling && ordered[2].m_id == child);
    CHECK(ordered[3].m_id == leaf && ordered[3].m_parent == child);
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
    if (generate)
    {
        std::ofstream manifest{ std::filesystem::path(argv[3]) };
        manifest << root << " 0 0 0 0 0 0 0 0 1 1 \"Scene\"\n"
                 << child << ' ' << root << " 1 1 2 -3 0 0 0 1 2 \"Parent\"\n"
                 << leaf << ' ' << child << " 0 1 2 -3 0 0 0 1 2 \"Node\"\n";
        manifest.close();
        CHECK(manifest);
    }
    CHECK(_wfopen_s(&file, argv[generate ? 2 : 1], L"wb") == 0);
    CHECK(std::fwrite(original.data(), 1, original.size(), file) == original.size());
    CHECK(std::fclose(file) == 0);
    runtime.reset();
    runtime.reset(create(L".", 44));
    CHECK(runtime && runtime->Nodes().size() == 1);
    if (argc == (generate ? 5 : 3))
    {
        CHECK(_wfopen_s(&file, argv[generate ? 4 : 2], L"rb") == 0);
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
