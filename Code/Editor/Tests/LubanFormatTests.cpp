// SPDX-License-Identifier: Apache-2.0 OR MIT
// Published binary fixtures exercise the reader without linking a second engine registry.
#include <Backends/LubanRuntime.h>
#include <Windows.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string_view>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

int wmain(int argc, wchar_t** argv)
{
    using namespace CrossEngineEditor;
    CHECK(argc == 2);
    const auto fixture = [&](const char* name)
    {
        std::ifstream file(std::filesystem::path(argv[1]) / name, std::ios::binary);
        return std::vector<char>(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    };
    HMODULE library = LoadLibraryW(L"CeeLubanRuntime.dll");
    CHECK(library);
    auto create = reinterpret_cast<CreateLubanRuntime>(GetProcAddress(library, LubanRuntimeEntry));
    CHECK(create);
    std::unique_ptr<LubanRuntime> runtime(create(L".", 123));
    CHECK(runtime);
    const auto legacy = fixture("legacy.lbp");
    CHECK(!legacy.empty() && runtime->Load(legacy) && runtime->Nodes().size() == 1);
    const auto key = runtime->Nodes().front().m_id;
    CHECK(key != 0);
    const auto upgraded = runtime->Bake();
    const std::vector<char> saved(upgraded.begin(), upgraded.end());
    CHECK(saved.size() > legacy.size() && runtime->Load(saved) && runtime->CanLoad(legacy));
    CHECK(runtime->Nodes().size() == 1 && runtime->Nodes().front().m_id == key);
    for (const char* name : { "nonuniform.lbp", "zero-scale.lbp", "negative-scale.lbp", "bad-rotation.lbp",
             "unknown-component.lbp", "external-reference.lbp", "embedded-nul.lbp", "invalid-utf8.lbp",
             "zero-key.lbp", "partial-keys.lbp", "duplicate-keys.lbp" })
    {
        const auto bytes = fixture(name);
        std::fprintf(stderr, "Checking SDK fixture %s\n", name);
        CHECK(!bytes.empty() && !runtime->CanLoad(bytes) && !runtime->Load(bytes));
        const auto retained = runtime->Bake();
        CHECK(std::equal(saved.begin(), saved.end(), retained.begin(), retained.end()));
        CHECK(runtime->Nodes().size() == 1 && runtime->Nodes().front().m_id == key);
    }
    CHECK(runtime->Load(fixture("utf8.lbp")) && runtime->Nodes().size() == 1);
    CHECK(std::string_view(runtime->Nodes().front().m_name) == "节点");
    const auto named = runtime->Bake();
    const std::vector<char> copy(named.begin(), named.end());
    CHECK(!copy.empty() && runtime->Load(copy) && runtime->Nodes().size() == 1);
    CHECK(std::string_view(runtime->Nodes().front().m_name) == "节点");
    CHECK(runtime->Load(fixture("keyed.lbp")));
    const auto nodes = runtime->Nodes();
    CHECK(nodes.size() == 2 && nodes[0].m_id == 42 && nodes[1].m_id == 43 && nodes[1].m_parent == 42);
    runtime.reset();
    FreeLibrary(library);
    std::puts("Luban legacy upgrade and preservation after rejected loads passed");
    return 0;
}
