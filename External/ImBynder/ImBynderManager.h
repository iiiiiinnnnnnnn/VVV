#pragma once

#include <memory>
#include <functional>
#include <mutex>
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

        // 持ち主のインスペクタにだけ出す
        bool inspectorOnly = false;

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
        // 宣言順(アドレス順)のまま並べる
        std::vector<std::pair<std::string, const Entry*>> entries;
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

    // 読み込みスレッドからも登録される
    static std::recursive_mutex& GetMutex()
    {
        static std::recursive_mutex mutex;
        return mutex;
    }

    template<class T, FlagType type>
    static bool DrawFlagged(const char* name, void* ptr)
    {
        return Draw::DrawFlag(name, *static_cast<T*>(ptr), type);
    }

    template<class T>
    static auto SelectDraw(FlagType type) -> bool (*)(const char*, void*)
    {
        if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, float> || std::is_same_v<T, int>)
        {
            switch (type)
            {
            case FlagType::onoff: return &DrawFlagged<T, FlagType::onoff>;
            case FlagType::yesno: return &DrawFlagged<T, FlagType::yesno>;
            case FlagType::_1_percent: return &DrawFlagged<T, FlagType::_1_percent>;
            case FlagType::_2_percent: return &DrawFlagged<T, FlagType::_2_percent>;
            case FlagType::seconds: return &DrawFlagged<T, FlagType::seconds>;
            case FlagType::degrees: return &DrawFlagged<T, FlagType::degrees>;
            case FlagType::_1_seconds: return &DrawFlagged<T, FlagType::_1_seconds>;
            case FlagType::_2_seconds: return &DrawFlagged<T, FlagType::_2_seconds>;
            case FlagType::_1_degrees: return &DrawFlagged<T, FlagType::_1_degrees>;
            case FlagType::_2_degrees: return &DrawFlagged<T, FlagType::_2_degrees>;
            case FlagType::standard: break;
            }
        }
        return &DrawValue<T>;
    }

    // 描画中に押されたボタンの処理
    static std::function<void()>& GetPendingClick()
    {
        static std::function<void()> pending;
        return pending;
    }

    static bool DrawButton(const char* name, void* ptr)
    {
        if (ImGui::Button(name)) GetPendingClick() = *static_cast<std::function<void()>*>(ptr);
        return false;
    }

    // 描画が終わってから実行(処理の中で登録が変わっても安全)
    static void RunPendingClick()
    {
        const auto click = std::move(GetPendingClick());
        GetPendingClick() = nullptr;
        if (click) click();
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

        node->entries.emplace_back(entry.path.back(), &entry);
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

            if (editable && changed && entry->save)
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
        const bool* editable = nullptr,
        FlagType type = FlagType::standard)
    {
        const std::scoped_lock lock(GetMutex());

        Group& group = GetGroups()[owner];

        group.name = typeid(Owner).name();

        Entry entry;

        entry.path = SplitPath(name);

        // 保存済みの値を読み込む
        // 存在しなければ初期値をJSONに登録する
		JsonManager::LoadOrCreate(entry.path, instance);

        entry.ptr = std::addressof(instance);
        entry.editable = editable;
        entry.draw = SelectDraw<T>(type);
		entry.save = &JsonManager::SaveValue<T>;

        group.entries.insert_or_assign(entry.ptr, entry);
    }

    // ボタンは値を持たないので保存しない
    template<class Owner>
    static void RegisterButton(
        Owner* owner,
        const std::string& name,
        std::function<void()>& onClick,
        const bool* editable = nullptr)
    {
        const std::scoped_lock lock(GetMutex());

        Group& group = GetGroups()[owner];

        group.name = typeid(Owner).name();

        Entry entry;
        entry.path = SplitPath(name);
        entry.inspectorOnly = entry.path.size() == 1;
        entry.ptr = std::addressof(onClick);
        entry.editable = editable;
        entry.draw = &DrawButton;
        entry.save = nullptr;

        group.entries.insert_or_assign(entry.ptr, entry);
    }

    // 保存しない項目 描画は呼び出し側で用意する
    template<class Owner>
    static void RegisterView(
        Owner* owner,
        const std::string& name,
        void* view,
        bool (*draw)(const char*, void*),
        const bool* editable = nullptr)
    {
        const std::scoped_lock lock(GetMutex());

        Group& group = GetGroups()[owner];

        group.name = typeid(Owner).name();

        Entry entry;
        entry.path = SplitPath(name);
        entry.ptr = view;
        entry.editable = editable;
        entry.inspectorOnly = true;
        entry.draw = draw;
        entry.save = nullptr;

        group.entries.insert_or_assign(entry.ptr, entry);
    }

    template<class T>
    static void Unregister(const void* owner, T& instance)
    {
        const std::scoped_lock lock(GetMutex());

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
			std::unique_lock lock(GetMutex());

			// 現在登録されている変数から表示用ツリーを構築する
			for (const auto& [owner, group] : GetGroups())
			{
				for (const auto& [ptr, entry] : group.entries)
				{
					if (!entry.inspectorOnly) AddToTree(roots, owner, group, entry);
				}
			}

			lock.unlock();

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

		RunPendingClick();
	}

	static void DrawOwner(const void* owner)
	{
		DrawOwnerTree(owner);

		RunPendingClick();
	}

private:
	static void DrawOwnerTree(const void* owner)
	{
		std::unique_lock lock(GetMutex());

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

			node->entries.emplace_back(entry.path.back(), &entry);
		}

		lock.unlock();

		ImGui::PushID(owner);

		DrawTree(root);

		ImGui::PopID();
	}
};}
