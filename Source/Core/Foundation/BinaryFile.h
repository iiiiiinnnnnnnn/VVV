#pragma once

#include "Core/Foundation/Property.h"

class BinaryFile
{
public:
	/// <summary>
	/// 指定サイズ以下のファイルを読み込む開けない場合や読込に失敗した場合は無効な結果を返す
	/// </summary>
	static BinaryFile Read(const std::filesystem::path& path,
		size_t maxSize = std::numeric_limits<size_t>::max())
	{
		BinaryFile result;
		std::ifstream file(path, std::ios::binary | std::ios::ate);
		if (!file) return result;

		const std::streamoff size = file.tellg();
		if (size < 0 || static_cast<std::uintmax_t>(size) > maxSize) return result;
		
		result.data.resize(static_cast<size_t>(size));
		
		file.seekg(0, std::ios::beg);
		if (size && !file.read(reinterpret_cast<char*>(result.data.data()), static_cast<std::streamsize>(result.data.size())))
		{
			result.data.clear();
			return result;
		}
		result.valid = true;
		
		return result;
	}

	/// <summary>
	/// 読み込んだデータを、コピーせずに参照する
	/// </summary>
	GETTER(data)

	/// <summary>
	/// 読み込んだデータのバイト数を返す
	/// </summary>
	size_t Get_size() const { return data.size(); }

	/// <summary>
	/// 読込に成功したかを返す空のファイルでも、読込に成功していればtrueを返す
	/// </summary>
	IS(valid)

	/// <summary>
	/// データの所有権を呼び出し元へ渡し、この読込結果を無効にする
	/// </summary>
	std::vector<uint8_t> TakeData()
	{
		valid = false;
		return std::exchange(data, {});
	}

private:
	std::vector<uint8_t> data;
	bool valid = false;
};
