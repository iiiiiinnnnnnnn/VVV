#pragma once

#include <memory>
#include <map>
#include <string>
#include <vector>
#include <sstream>
#include <type_traits>
#include <typeinfo>
#include <imgui.h>
#include "ImBynderDraw.h"
#include "ImBynderManager.h"
#include "ImBynderJson.h"

namespace ImBynder
{
class Manager
{
private:
    struct Entry
    {
        std::vector<std::string> path;
        void* ptr;
        const bool* editable = nullptr;

        bool (*draw)(const char*, void*);
        void (*save)(const std::vector<std::string>&, const void*);
    };

    struct Group
    {
        std::string name;
        std::map<void*, Entry> entries;
    };

    // 再帰的にサブカテゴリを保持するツリー構造
    struct Node
    {
        std::map<std::string, std::unique_ptr<Node>> children;
        std::multimap<std::string, const Entry*> entries;
    };

    using RootTree = std::map<std::string, std::map<const void*, Node>>;

    static std::map<const void*, Group>& GetGroups()
    {
        static std::map<const void*, Group> groups;
        return groups;
    }

    // パスを「/」で分割する
    static std::vector<std::string> SplitPath(const std::string& name)
    {
        std::vector<std::string> path;
        std::istringstream stream(name);
        std::string part;

        while (std::getline(stream, part, '/'))
        {
            if (!part.empty())
            {
                path.push_back(part);
            }
        }

        if (path.empty())
        {
            path.push_back("Value");
        }

        return path;
    }

    // Draw arguments on ImGui
    template<class T>
    static bool DrawValue(const char* name, void* ptr)
    {
        T* value = static_cast<T*>(ptr);

        return Draw::Draw(name, *value);
    }

    // パスに沿ってカテゴリを生成し、末端に変数を登録する
    static void AddToTree(
        RootTree& roots,
        const void* owner,
        const Group& group,
        const Entry& entry)
    {
        std::string rootName = group.name;
        std::size_t start = 0;

        if (entry.path.size() > 1)
        {
            rootName = entry.path.front();
            start = 1;
        }

        Node* node = &roots[rootName][owner];

        // 最後の要素は変数名なので、カテゴリには含めない
        for (std::size_t i = start; i + 1 < entry.path.size(); ++i)
        {
            auto& child = node->children[entry.path[i]];

            if (!child)
            {
                child = std::make_unique<Node>();
            }

            node = child.get();
        }

        node->entries.emplace(entry.path.back(), &entry);
    }

    // 子カテゴリを再帰的に描画する
    static void DrawTree(const Node& node)
    {
        for (const auto& [name, child] : node.children)
        {
            if (ImGui::TreeNodeEx(name.c_str(), ImGuiTreeNodeFlags_FramePadding))
            {
                DrawTree(*child);

                ImGui::TreePop();
            }
        }

        for (const auto& [name, entry] : node.entries)
        {
            ImGui::PushID(entry->ptr);

            bool editable = !entry->editable || *entry->editable;
            ImGui::BeginDisabled(!editable);
            bool changed = entry->draw(name.c_str(), entry->ptr);
            ImGui::EndDisabled();

            if (editable && changed)
            {
				entry->save(entry->path, entry->ptr);
            }

            ImGui::PopID();
        }
    }

public:
    template<class Owner, class T>
    static void Register(
        Owner* owner,
        const std::string& name,
        T& instance,
        const bool* editable = nullptr)
    {
        Group& group = GetGroups()[owner];

        group.name = typeid(Owner).name();

        Entry entry;

        entry.path = SplitPath(name);

        // 保存済みの値を読み込む
        // 存在しなければ初期値をJSONに登録する
		JsonManager::LoadOrCreate(entry.path, instance);

        entry.ptr = std::addressof(instance);
        entry.editable = editable;
        entry.draw = &DrawValue<T>;
		entry.save = &JsonManager::SaveValue<T>;

        group.entries.insert_or_assign(entry.ptr, entry);
    }

    template<class T>
    static void Unregister(const void* owner, T& instance)
    {
        auto& groups = GetGroups();
        auto it = groups.find(owner);

        if (it == groups.end())
        {
            return;
        }

        it->second.entries.erase(std::addressof(instance));

        if (it->second.entries.empty())
        {
            groups.erase(it);
        }
    }

	static void Draw()
	{
		if (ImGui::Begin("ImBynder"))
		{
			RootTree roots;

			// 現在登録されている変数から表示用ツリーを構築する
			for (const auto& [owner, group] : GetGroups())
			{
				for (const auto& [ptr, entry] : group.entries)
				{
					AddToTree(roots, owner, group, entry);
				}
			}

			for (const auto& [name, owners] : roots)
			{
				if (!ImGui::TreeNodeEx(name.c_str(), ImGuiTreeNodeFlags_FramePadding))
				{
					continue;
				}

				for (const auto& [owner, node] : owners)
				{
					// インスタンスが一つなら余分な階層を作らない
					if (owners.size() == 1)
					{
						ImGui::PushID(owner);

						DrawTree(node);

						ImGui::PopID();
					}
					else if (ImGui::TreeNodeEx(
								 owner,
								 ImGuiTreeNodeFlags_FramePadding,
								 "Instance %p",
								 const_cast<void*>(owner)))
					{
						DrawTree(node);

						ImGui::TreePop();
					}
				}

				ImGui::TreePop();
			}
		}

		ImGui::End();
	}

	static void DrawOwner(const void* owner)
	{
		auto& groups = GetGroups();
		auto it = groups.find(owner);

		if (it == groups.end())
		{
			return;
		}

		Node root;

		// 指定されたオブジェクトの変数だけでツリーを構築する
		for (const auto& [ptr, entry] : it->second.entries)
		{
			Node* node = &root;

			// 最後の要素は変数名なのでカテゴリには含めない
			for (std::size_t i = 0; i + 1 < entry.path.size(); ++i)
			{
				auto& child = node->children[entry.path[i]];

				if (!child)
				{
					child = std::make_unique<Node>();
				}

				node = child.get();
			}

			node->entries.emplace(entry.path.back(), &entry);
		}

		ImGui::PushID(owner);

		DrawTree(root);

		ImGui::PopID();
	}
};}
