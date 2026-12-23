#include "UIFont.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <mutex>

#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include "Rendering/Core/Graphics.h"
#include "Rendering/Renderer/SpriteRenderer.h"
#include "Resource/Texture.h"
#include "Resource/ResourceManager.h"

UIFont& UIFont::Default()
{
	static UIFont instance;

	return instance;
}

std::shared_ptr<UIFont> UIFont::Load(const std::string& path)
{
	static std::mutex fontMutex;
	static std::unordered_map<std::string, std::shared_ptr<UIFont>> fonts;

	const auto& resources = ResourceManager::Instance();
	const std::string key = resources.ResolvePath(
		resources.ResolveResourcePath(path, ResourceManager::ResourceType::Font));

	std::lock_guard lock(fontMutex);
	if (const auto it = fonts.find(key); it != fonts.end()) return it->second;

	auto font = std::shared_ptr<UIFont>(new UIFont(key));
	if (!font->IsReady()) return nullptr;

	fonts.emplace(key, font);

	return font;
}

UIFont::UIFont(const std::string& path)
{
	const auto& resources = ResourceManager::Instance();
	const auto resolved = resources.ResolvePath(
		resources.ResolveResourcePath(path, ResourceManager::ResourceType::Font));
	std::ifstream stream(resolved, std::ios::binary | std::ios::ate);
	if (!stream) return;

	const std::streamsize length = stream.tellg();
	if (length <= 0) return;

	stream.seekg(0, std::ios::beg);
	fontData.resize(static_cast<size_t>(length));
	if (!stream.read(reinterpret_cast<char*>(fontData.data()), length))
	{
		fontData.clear();

		return;
	}

	fontOffset = stbtt_GetFontOffsetForIndex(fontData.data(), 0);
	stbtt_fontinfo info{};
	if (fontOffset < 0 || !stbtt_InitFont(&info, fontData.data(), fontOffset))
	{
		fontData.clear();

		return;
	}

	int ascent, descent, gap;
	stbtt_GetFontVMetrics(&info, &ascent, &descent, &gap);

	const float scale = stbtt_ScaleForPixelHeight(&info, bakedPixelSize);
	baseline = ascent * scale;
	lineHeight = (ascent - descent + gap) * scale;
}

const UIFont::Glyph& UIFont::GetGlyph(unsigned int codepoint) const
{
	if (const auto found = glyphs.find(codepoint); found != glyphs.end()) return found->second;

	return glyphs.emplace(codepoint, CreateGlyph(codepoint)).first->second;
}

UIFont::Glyph UIFont::CreateGlyph(unsigned int codepoint) const
{
	Glyph glyph;
	stbtt_fontinfo info{};
	if (!IsReady() || !stbtt_InitFont(&info, fontData.data(), fontOffset)) return glyph;

	const float scale = stbtt_ScaleForPixelHeight(&info, bakedPixelSize);
	int advance, bearing;
	stbtt_GetCodepointHMetrics(&info, static_cast<int>(codepoint), &advance, &bearing);
	glyph.advance = advance * scale;

	int width, height, offsetX, offsetY;
	unsigned char* bitmap = stbtt_GetCodepointBitmap(&info, scale, scale,
		static_cast<int>(codepoint), &width, &height, &offsetX, &offsetY);
	glyph.offset = {static_cast<float>(offsetX), static_cast<float>(offsetY)};
	glyph.sourceSize = {static_cast<float>(width), static_cast<float>(height)};

	if (bitmap && width > 0 && height > 0) glyph.texture = CreateGlyphTexture(bitmap, width, height);
	stbtt_FreeBitmap(bitmap, nullptr);

	return glyph;
}

std::shared_ptr<Texture> UIFont::CreateGlyphTexture(const unsigned char* bitmap, int width, int height)
{
	// 白い画像に文字の透明度を設定する
	const size_t pixelCount = static_cast<size_t>(width) * height;
	std::vector<unsigned char> pixels(pixelCount * 4, 255);
	for (size_t i = 0; i < pixelCount; ++i) pixels[i * 4 + 3] = bitmap[i];

	D3D11_TEXTURE2D_DESC description{};
	description.Width = width;
	description.Height = height;
	description.MipLevels = 1;
	description.ArraySize = 1;
	description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	description.SampleDesc.Count = 1;
	description.Usage = D3D11_USAGE_IMMUTABLE;
	description.BindFlags = D3D11_BIND_SHADER_RESOURCE;

	D3D11_SUBRESOURCE_DATA data{};
	data.pSysMem = pixels.data();
	data.SysMemPitch = width * 4;

	Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
	auto* device = Game::Graphics::Instance().GetDevice();
	if (FAILED(device->CreateTexture2D(&description, &data, texture.GetAddressOf()))) return nullptr;
	if (FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, view.GetAddressOf()))) return nullptr;

	return std::make_shared<Texture>(view.Get(), description);
}

unsigned int UIFont::NextCodepoint(const std::string& text, size_t& index)
{
	const unsigned char first = static_cast<unsigned char>(text[index++]);
	if (first < 0x80) return first;

	const int count = first >= 0xF0 && first <= 0xF4 ? 3
		: first >= 0xE0 && first <= 0xEF ? 2 : first >= 0xC2 && first <= 0xDF ? 1 : 0;
	if (!count) return 0xFFFD;

	unsigned int value = first & (0x7F >> (count + 1));
	for (int i = 0; i < count; ++i)
	{
		if (index >= text.size()) return 0xFFFD;

		const unsigned char next = static_cast<unsigned char>(text[index]);
		if ((next & 0xC0) != 0x80) return 0xFFFD;

		++index;
		value = (value << 6) | (next & 0x3F);
	}

	if (value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)
		|| (count == 1 && value < 0x80) || (count == 2 && value < 0x800)
		|| (count == 3 && value < 0x10000)) return 0xFFFD;

	return value;
}

float UIFont::MeasureWidth(const std::string& text, float fontSize) const
{
	if (!IsReady() || fontSize <= 0.0f) return 0.0f;

	const float scale = fontSize / bakedPixelSize;
	float width = 0.0f;
	float widest = 0.0f;

	for (size_t i = 0; i < text.size();)
	{
		const unsigned int codepoint = NextCodepoint(text, i);
		if (codepoint == '\n')
		{
			widest = std::max(widest, width);
			width = 0.0f;
		}
		else if (codepoint == '\t') width += GetGlyph(' ').advance * scale * 4;
		else if (codepoint >= 32) width += GetGlyph(codepoint).advance * scale;
	}

	return std::max(widest, width);
}

void UIFont::DrawFont(const std::string& text, const Vector2& position, const Vector2& boxSize,
	float fontSize, const Color& color, UITextAlignment alignment,
	float angle, const Vector2& rotationCenter,
	WidgetShaderId shaderId, const WidgetRenderParams* params) const
{
	if (!IsReady() || fontSize <= 0.0f) return;

	const float scale = fontSize / bakedPixelSize;
	const float radians = DirectX::XMConvertToRadians(angle);
	const float cosine = std::cos(radians);
	const float sine = std::sin(radians);
	const size_t lineCount = 1 + std::count(text.begin(), text.end(), '\n');
	float penY = position.y + (boxSize.y - fontSize - (lineCount - 1) * lineHeight * scale) * 0.5f
		+ baseline * scale;

	auto* renderer = Game::Graphics::Instance().GetSpriteRenderer();

	for (size_t start = 0; start <= text.size();)
	{
		const size_t end = text.find('\n', start);
		const std::string line = text.substr(start, end == std::string::npos ? end : end - start);

		const float width = MeasureWidth(line, fontSize);
		float penX = position.x;
		if (alignment == UITextAlignment::Center) penX += (boxSize.x - width) * 0.5f;
		else if (alignment == UITextAlignment::Right) penX += boxSize.x - width;

		for (size_t i = 0; i < line.size();)
		{
			const unsigned int codepoint = NextCodepoint(line, i);
			if (codepoint == '\t')
			{
				penX += GetGlyph(' ').advance * scale * 4;
				continue;
			}

			if (codepoint < 32) continue;

			const Glyph& glyph = GetGlyph(codepoint);
			if (glyph.texture)
			{
				const Vector2 size = glyph.sourceSize * scale;
				const Vector2 center = Vector2(penX + glyph.offset.x * scale,
					penY + glyph.offset.y * scale) + size * 0.5f;
				const Vector2 offset = center - rotationCenter;
				const Vector2 rotatedCenter = rotationCenter + Vector2(
					offset.x * cosine - offset.y * sine,
					offset.x * sine + offset.y * cosine);
				const Vector2 topLeft = rotatedCenter - size * 0.5f;
				renderer->Draw(shaderId, glyph.texture,
					{topLeft.x, topLeft.y, 0.0f}, size,
					glyph.sourcePosition, glyph.sourceSize, angle, color, params);
			}

			penX += glyph.advance * scale;
		}

		if (end == std::string::npos) break;
		start = end + 1;
		penY += lineHeight * scale;
	}
}
