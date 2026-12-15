#pragma once

#include "ResourcePath.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <windows.h>

// フォルダー単位の事前読み込み設定
class CacheSettings
{
public:
	static std::string Key(const std::string& path)
	{
		auto key = ResourcePath::Text(ResourcePath::Path(path).lexically_normal());
		std::transform(key.begin(), key.end(), key.begin(),
			[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return key;
	}

	static bool IsImage(const std::string& path)
	{
		const auto extension = ResourcePath::Path(Key(path)).extension().string();
		return extension == ".dds" || extension == ".png" || extension == ".jpg" ||
			extension == ".jpeg" || extension == ".tga" || extension == ".bmp" || extension == ".hdr";
	}

	bool Get(const std::string& path) const
	{
		auto current = ResourcePath::Path(Key(path));
		while (!current.empty())
		{
			if (const auto found = entries.find(ResourcePath::Text(current)); found != entries.end())
				return found->second;
			const auto parent = current.parent_path();
			if (parent == current) break;
			current = parent;
		}
		return false;
	}

	void Set(const std::string& path, bool preload)
	{
		const auto key = Key(path);
		const auto prefix = key + '/';
		auto child = entries.lower_bound(prefix);
		while (child != entries.end() && child->first.starts_with(prefix)) child = entries.erase(child);
		entries[key] = preload;
	}

	void Load(const std::filesystem::path& path)
	{
		entries.clear();
		if (!std::filesystem::exists(path)) return;
		std::ifstream input(path);
		if (!input) throw std::runtime_error("Cannot read ResourceSettings.ini");
		std::string line, current;
		while (std::getline(input, line))
		{
			if (line.starts_with("\xef\xbb\xbf")) line.erase(0, 3);
			const auto first = line.find_first_not_of(" \t\r");
			if (first == std::string::npos) continue;
			line = line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
			if (line[0] == ';' || line[0] == '#') continue;
			if (line.front() == '[' && line.back() == ']')
			{
				current = Key(line.substr(1, line.size() - 2));
				if ((current != "resources" && !current.starts_with("resources/")) ||
					current.find_first_of(":*?[]") != std::string::npos)
					throw std::runtime_error("Invalid ResourceSettings.ini path: " + current);
				entries[current] = false;
				continue;
			}
			if (current.empty()) throw std::runtime_error("Missing ResourceSettings.ini resource section");
			if (line == "preload=0") entries[current] = false;
			else if (line == "preload=1") entries[current] = true;
			else throw std::runtime_error("Invalid ResourceSettings.ini option: " + line);
		}
		if (!input.eof()) throw std::runtime_error("ResourceSettings.ini read failed");
	}

	std::string Serialize() const
	{
		std::ostringstream output;
		output << "; Folder preload settings\n";
		for (const auto& [path, preload] : entries)
			output << "\n[" << path << "]\npreload=" << preload << '\n';
		return output.str();
	}

	void Save(const std::filesystem::path& path) const
	{
		if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path());
		const std::filesystem::path temporary = path.wstring() + L".saving.tmp";
		std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
		output << Serialize();
		output.close();
		if (!output || !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
			throw std::runtime_error("Cannot save ResourceSettings.ini");
	}

private:
	std::map<std::string, bool> entries;
};
