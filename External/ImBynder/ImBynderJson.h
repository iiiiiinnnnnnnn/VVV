#pragma once

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <type_traits>
#include <stdexcept>

#include <nlohmann/json.hpp>

#include "ImBynderDraw.h"

namespace ImBynder
{
    class JsonManager
    {
    public:
        using Json = nlohmann::json;

    private:
        // ファイルごとにJSONデータを保持する
        static std::map<std::string, Json>& GetDocuments()
        {
            static std::map<std::string, Json> documents;
            return documents;
        }

        static std::string GetFileName(
            const std::vector<std::string>& path)
        {
            if (path.size() == 1)
            {
                return "Default";
            }

            return path.front();
        }

        static std::filesystem::path GetFilePath(
            const std::string& fileName)
        {
            const std::string name = fileName + ".json";
            return std::filesystem::path("Jsons") /
                std::filesystem::path(std::u8string(name.begin(), name.end()));
        }

        // 初回アクセス時のみファイルから読み込む
        static Json& GetDocument(const std::string& fileName)
        {
            auto& documents = GetDocuments();

            auto it = documents.find(fileName);

            if (it != documents.end())
            {
                return it->second;
            }

            Json document = Json::object();

            std::ifstream file(GetFilePath(fileName));

            if (file.is_open())
            {
                file >> document;
            }

            return documents.emplace(
                fileName, std::move(document)).first->second;
        }

        static void WriteFile(const std::string& fileName)
        {
            std::filesystem::create_directories("Jsons");

            std::ofstream file(GetFilePath(fileName));

            if (!file.is_open())
            {
                throw std::runtime_error(
                    "Failed to open JSON file: " + fileName);
            }

            file << GetDocument(fileName).dump(4);
        }

        // 最初の要素はファイル名として使用するため除外する
        // 最後の要素は変数名なので、その親まで移動する
        static Json& GetParent(
            const std::vector<std::string>& path)
        {
            Json* node = &GetDocument(GetFileName(path));

            for (std::size_t i = 1; i + 1 < path.size(); ++i)
            {
                node = &((*node)[path[i]]);
            }

            return *node;
        }

    public:
        // C++の値をJSONへ変換する
        template<class T>
        static Json ToJson(const T& value)
        {
            if constexpr (std::is_same_v<T, std::wstring>)
            {
                return Draw::ToUtf8(value);
            }
            else if constexpr (
                std::is_base_of_v<DirectX::XMFLOAT2, T> ||
                std::is_same_v<T, ImVec2>)
            {
                return Json
                {
                    {"x", value.x},
                    {"y", value.y}
                };
            }
            else if constexpr (
                std::is_base_of_v<DirectX::XMFLOAT3, T>)
            {
                return Json
                {
                    {"x", value.x},
                    {"y", value.y},
                    {"z", value.z}
                };
            }
            else if constexpr (
                std::is_base_of_v<DirectX::XMFLOAT4, T> ||
                std::is_same_v<T, ImVec4>)
            {
                return Json
                {
                    {"x", value.x},
                    {"y", value.y},
                    {"z", value.z},
                    {"w", value.w}
                };
            }
            else
            {
                return Json(value);
            }
        }

        // JSONからC++の値へ変換する
        template<class T>
        static void FromJson(const Json& data, T& value)
        {
            if constexpr (std::is_same_v<T, std::wstring>)
            {
                std::string text = data.get<std::string>();

                int size = MultiByteToWideChar(
                    CP_UTF8, MB_ERR_INVALID_CHARS,
                    text.c_str(), -1, nullptr, 0);

                if (size == 0)
                {
                    return;
                }

                std::wstring result(size, L'\0');

                MultiByteToWideChar(
                    CP_UTF8, MB_ERR_INVALID_CHARS,
                    text.c_str(), -1, result.data(), size);

                result.pop_back();

                value = std::move(result);
            }
            else if constexpr (
                std::is_base_of_v<DirectX::XMFLOAT2, T> ||
                std::is_same_v<T, ImVec2>)
            {
                data.at("x").get_to(value.x);
                data.at("y").get_to(value.y);
            }
            else if constexpr (
                std::is_base_of_v<DirectX::XMFLOAT3, T>)
            {
                data.at("x").get_to(value.x);
                data.at("y").get_to(value.y);
                data.at("z").get_to(value.z);
            }
            else if constexpr (
                std::is_base_of_v<DirectX::XMFLOAT4, T> ||
                std::is_same_v<T, ImVec4>)
            {
                data.at("x").get_to(value.x);
                data.at("y").get_to(value.y);
                data.at("z").get_to(value.z);
                data.at("w").get_to(value.w);
            }
            else
            {
                data.get_to(value);
            }
        }

        template<class T>
        static void LoadOrCreate(
            const std::vector<std::string>& path,
            T& value)
        {
            Json& parent = GetParent(path);

            const std::string& key = path.back();

            if (parent.contains(key))
            {
                FromJson(parent.at(key), value);
            }
            else
            {
                parent[key] = ToJson(value);

                WriteFile(GetFileName(path));
            }
        }

        template<class T>
        static void SaveValue(
            const std::vector<std::string>& path,
            const void* ptr)
        {
            const T* value = static_cast<const T*>(ptr);

            Json& parent = GetParent(path);

            parent[path.back()] = ToJson(*value);

            WriteFile(GetFileName(path));
        }

        // メンバ変数をJSONへ保存する
        template<class T>
        static void Field(Json& data, const char* name, const T& value)
        {
            data[name] = ToJson(value);
        }

        // JSONからメンバ変数を読み込む
        template<class T>
        static void Field(const Json& data, const char* name, T& value)
        {
            FromJson(data.at(name), value);
        }
    };
}