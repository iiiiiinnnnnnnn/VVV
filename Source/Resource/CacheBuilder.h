#pragma once

#include <filesystem>
#include <string>
#include <vector>
#include <windows.h>

// ゲーム内のキャッシュ生成
namespace CacheBuilder
{
std::vector<std::string> ListResources(const std::filesystem::path& sourceRoot);

// 更新分を生成し、変更した実行用パスを返す
std::vector<std::string> Build(const std::filesystem::path& sourceRoot, const std::filesystem::path& outputRoot,
	bool force = false, const std::filesystem::path& savedSource = {});

// ミップマップ付きDDSを生成
HRESULT CreateDDSCache(const std::filesystem::path& source, const std::filesystem::path& destination);
} // namespace CacheBuilder
