// SPDX-License-Identifier: Apache-2.0 OR MIT
// Bake valid products with the SDK in a different module from the editor's reader.
#include <Backends/LubanRuntime.h>
#include <luban/scene/Bake.h>
#include <luban/scene/ComponentTraits.h>
#include <luban/scene/Scene.h>
#include <Windows.h>
#include <algorithm>
#include <cstdio>
#include <memory>
#include <vector>

namespace luban::scene
{
    struct Extension { uint64_t value = 27; };

    template<> struct ComponentTraits<Extension>
    {
        static constexpr asset::TypeId Id = asset::Fnv1a64("cee.test.extension");
        static constexpr uint32_t Version = 1;
        static constexpr uint32_t Size = 8;
        static void Write(const Extension& value, WriteContext& out) { out.U64(value.value); }
        static void Read(Extension& value, ReadContext& in) { value.value = in.U64(); }
    };
}

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

int main()
{
    using namespace luban;
    using namespace CrossEngineEditor;
    HMODULE library = LoadLibraryW(L"CeeLubanRuntime.dll");
    CHECK(library);
    auto create = reinterpret_cast<CreateLubanRuntime>(GetProcAddress(library, "CreateCeeLubanV2"));
    CHECK(create);
    std::unique_ptr<LubanRuntime> runtime(create(L".", 123));
    CHECK(runtime);
    scene::RegisterComponent<scene::Extension>();
    scene::Scene source;
    const auto root = source.Create("Legacy");
    auto& transform = source.Registry().get<scene::Transform>(root);
    const auto product = [&]()
    {
        auto bytes = scene::Bake(source, root, { 345, 0 });
        if (!bytes)
        {
            return std::vector<char>{};
        }
        const auto* data = reinterpret_cast<const char*>(bytes->data());
        return std::vector<char>(data, data + bytes->size());
    };
    const auto legacy = product();
    CHECK(!legacy.empty() && runtime->Load(legacy));
    const auto key = runtime->Nodes().front().m_id;
    const auto upgraded = runtime->Bake();
    const std::vector<char> saved(upgraded.begin(), upgraded.end());
    CHECK(saved.size() > legacy.size() && runtime->Load(saved));
    const auto reject = [&]()
    {
        const auto incompatible = product();
        if (incompatible.empty() || runtime->Load(incompatible))
        {
            return false;
        }
        const auto retained = runtime->Bake();
        return std::equal(saved.begin(), saved.end(), retained.begin(), retained.end()) &&
            runtime->Nodes().size() == 1 && runtime->Nodes().front().m_id == key;
    };
    transform.scale = math::Vector3(1, 2, 1);
    CHECK(reject());
    transform.scale = math::Vector3(0.f);
    CHECK(reject());
    transform.scale = math::Vector3(-1.f);
    CHECK(reject());
    transform.scale = math::Vector3(1.f);
    source.Registry().emplace<scene::Extension>(root);
    CHECK(reject());
    runtime.reset();
    FreeLibrary(library);
    std::puts("Luban legacy upgrade and preservation after rejected loads passed");
    return 0;
}
