// SPDX-License-Identifier: Apache-2.0 OR MIT
// Bake valid products with the SDK in a different module from the editor's reader.
#include <Backends/LubanRuntime.h>
#include <luban/scene/Bake.h>
#include <luban/scene/ComponentTraits.h>
#include <luban/scene/Scene.h>
#include <luban/scene/SceneData.h>
#include <Windows.h>
#include <algorithm>
#include <cstdio>
#include <memory>
#include <vector>

namespace luban::scene
{
    struct Extension { uint64_t value = 27; };
    struct Key { uint64_t value = 0; };
    struct Reference { asset::AssetId id{ 789, 1 }; };

    template<> struct ComponentTraits<Key>
    {
        static constexpr asset::TypeId Id = asset::Fnv1a64("cee.scene.node_id");
        static constexpr uint32_t Version = 1;
        static constexpr uint32_t Size = 8;
        static void Write(const Key& value, WriteContext& out) { out.U64(value.value); }
        static void Read(Key& value, ReadContext& in) { value.value = in.U64(); }
    };

    template<> struct ComponentTraits<Reference>
    {
        static constexpr asset::TypeId Id = asset::Fnv1a64("cee.test.reference");
        static constexpr uint32_t Version = 1;
        static constexpr uint32_t Size = 12;
        static void Write(const Reference& value, WriteContext& out)
        {
            out.AssetRef<SceneData>(value.id, asset::LoadPolicy::OnDemand);
        }
        static void Read(Reference& value, ReadContext& in) { value.id = { in.U64(), in.U32() }; }
    };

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
    auto create = reinterpret_cast<CreateLubanRuntime>(GetProcAddress(library, LubanRuntimeEntry));
    CHECK(create);
    std::unique_ptr<LubanRuntime> runtime(create(L".", 123));
    CHECK(runtime);
    scene::RegisterComponent<scene::Extension>();
    scene::RegisterComponent<scene::Key>();
    scene::RegisterComponent<scene::Reference>();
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
    CHECK(saved.size() > legacy.size() && runtime->Load(saved) && runtime->CanLoad(legacy));
    CHECK(runtime->Nodes().front().m_id == key);
    const auto reject = [&]()
    {
        const auto incompatible = product();
        if (incompatible.empty() || runtime->CanLoad(incompatible) || runtime->Load(incompatible))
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
    transform.rotation = math::Quaternion(0, 0, 0, 0);
    CHECK(reject());
    transform.rotation = math::Quaternion(0, 0, 0, 1);
    source.Registry().emplace<scene::Extension>(root);
    CHECK(reject());
    source.Registry().remove<scene::Extension>(root);
    source.Registry().emplace<scene::Reference>(root);
    const auto referenced = product();
    const auto meta = asset::ParseMeta(std::as_bytes(std::span(referenced)));
    CHECK(meta && meta->deps.size() == 1 && meta->deps.front().id == source.Registry().get<scene::Reference>(root).id);
    CHECK(reject());
    source.Registry().remove<scene::Reference>(root);
    auto& name = source.Registry().get<scene::Name>(root).value;
    name.assign("ab\0cd", 5);
    CHECK(reject());
    name.assign("\xc0\xaf", 2);
    CHECK(reject());
    name = "节点";
    CHECK(runtime->Load(product()) && std::string_view(runtime->Nodes().front().m_name) == name);
    const auto named = runtime->Bake();
    CHECK(!named.empty() && runtime->Load(named) && std::string_view(runtime->Nodes().front().m_name) == name);
    CHECK(runtime->Load(saved));
    source.Registry().emplace<scene::Key>(root);
    CHECK(reject()); // A zero key cannot identify the root.
    source.Registry().get<scene::Key>(root).value = 42;
    const auto child = source.Create("节点", root);
    CHECK(reject()); // Partial key table.
    source.Registry().emplace<scene::Key>(child, scene::Key{42});
    CHECK(reject()); // Duplicate keys, even on different entities.
    source.Registry().get<scene::Key>(child).value = 43;
    CHECK(runtime->Load(product()) && runtime->Nodes().size() == 2);
    CHECK(runtime->Nodes()[0].m_id == 42 && runtime->Nodes()[1].m_id == 43 && runtime->Nodes()[1].m_parent == 42);
    runtime.reset();
    FreeLibrary(library);
    std::puts("Luban legacy upgrade and preservation after rejected loads passed");
    return 0;
}
