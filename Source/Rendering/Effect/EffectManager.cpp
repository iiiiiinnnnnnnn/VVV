#include "EffectManager.h"
#include "Core/Foundation/Console.h"

#include <ProfileKit/ProfileKit.h>

#pragma push_macro("Log")
#undef Log
#include <EffekseerRendererCommon/EffekseerRenderer.Renderer_Impl.h>
#pragma pop_macro("Log")

#include "Rendering/Core/Graphics.h"
#include "Effect.h"
#include "Rendering/Core/RenderContext.h"
#include "Rendering/Effect/EffekseerOverride/Shader.h"

#include "Application/Time/GameTime.h"
#include "Core/Object/Object.h"
#include "Resource/ResourceManager.h"
#include "Resource/ResourcePath.h"

namespace
{
	// Matrix を Effekseer の 4x3 行列にして渡す
	void SetBaseMatrix(const Effekseer::ManagerRef& manager, Effekseer::Handle handle,
		const Matrix& transform)
	{
		if (!manager || handle < 0 || !manager->Exists(handle)) return;

		Effekseer::Matrix43 matrix;
		for (int row = 0; row < 4; ++row)
			for (int column = 0; column < 3; ++column)
				matrix.Value[row][column] = transform.m[row][column];
		manager->SetBaseMatrix(handle, matrix);
	}

	// 再生元と別に残るエフェクト、再生が終わると消える
	class DetachedEffectObject final : public Object
	{
	public:
		DetachedEffectObject(std::shared_ptr<Effect> effect, const Matrix& transform)
			: Object("Detached Effect"), effect(std::move(effect)),
			manager(EffectManager::Instance().Get_effekseerManager())
		{
			if (!this->effect) return;

			handle = this->effect->Play(Vector3::Zero);
			if (handle >= 0) this->effect->SetTransform(handle, transform);
		}

		~DetachedEffectObject() override
		{
			if (effect && manager && handle >= 0 && manager->Exists(handle)) effect->Stop(handle);
		}

		GETTER(handle)

	protected:
		void OnUpdate() override
		{
			if (!manager || handle < 0 || !manager->Exists(handle)) Destroy();
		}

	private:
		std::shared_ptr<Effect> effect;
		Effekseer::ManagerRef manager;
		Effekseer::Handle handle = -1;
	};
}

void EffectManager::Initialize()
{
	Game::Graphics& graphics = Game::Graphics::Instance();

	// レンダラ
	effekseerRenderer = EffekseerRendererDX11::Renderer::Create(graphics.GetDevice(),
		graphics.GetDeviceContext(), 2048);
	effekseerRenderer->SetMaintainGammaColorInLinearColorSpace(true);
	InitializeFog();

	// マネージャー
	effekseerManager = Effekseer::Manager::Create(2048);

	effekseerManager->SetSpriteRenderer(effekseerRenderer->CreateSpriteRenderer());
	effekseerManager->SetRibbonRenderer(effekseerRenderer->CreateRibbonRenderer());
	effekseerManager->SetRingRenderer(effekseerRenderer->CreateRingRenderer());
	effekseerManager->SetTrackRenderer(effekseerRenderer->CreateTrackRenderer());
	effekseerManager->SetModelRenderer(effekseerRenderer->CreateModelRenderer());

	effekseerManager->SetTextureLoader(effekseerRenderer->CreateTextureLoader());
	effekseerManager->SetModelLoader(effekseerRenderer->CreateModelLoader());
	effekseerManager->SetMaterialLoader(effekseerRenderer->CreateMaterialLoader());


	// 左手座標系
	effekseerManager->SetCoordinateSystem(Effekseer::CoordinateSystem::LH);
}

void EffectManager::InitializeFog()
{
	auto* impl = effekseerRenderer->GetImpl();
	const auto replace = [this](std::unique_ptr<EffekseerRenderer::ShaderBase>& shader,
		EffekseerRenderer::RendererShaderType type, const char* name) {
		const std::string base = std::string("Resources/Shader/System/Effekseer") + name;
		Gpu::ShaderBytecode vs;
		vs.Load((base + "VS.cso").c_str());
		Gpu::ShaderBytecode ps;
		ps.Load((base + "PS.cso").c_str());

		auto replacement = effekseerRenderer->GetGraphicsDevice()->CreateShaderFromBinary(
			vs.GetData(), static_cast<int32_t>(vs.GetSize()),
			ps.GetData(), static_cast<int32_t>(ps.GetSize()));
		if (!replacement) Console::LogThrow("エフェクト用フォグシェーダーの作成に失敗しました: " + base);

		auto device = effekseerRenderer->GetGraphicsDevice();
		auto layout = EffekseerRenderer::GetVertexLayout(device, type);
		std::unique_ptr<EffekseerRendererDX11::Shader> fogShader(
			EffekseerRendererDX11::Shader::Create(device, replacement, layout, name));
		if (!fogShader) Console::LogThrow("エフェクト用フォグの入力レイアウト作成に失敗しました: " + base);

		const auto* original = static_cast<EffekseerRendererDX11::Shader*>(shader.get());
		fogShader->SetVertexConstantBufferSize(original->GetVertexConstantBufferSize());
		fogShader->SetPixelConstantBufferSize(original->GetPixelConstantBufferSize());
		// 本体ごと置き換えて必ずフォグ版を使う
		shader = std::move(fogShader);
	};
	replace(impl->ShaderUnlit, EffekseerRenderer::RendererShaderType::Unlit, "Unlit");
	replace(impl->ShaderLit, EffekseerRenderer::RendererShaderType::Lit, "Lit");
	replace(impl->ShaderDistortion, EffekseerRenderer::RendererShaderType::BackDistortion, "Distortion");
	replace(impl->ShaderAdUnlit, EffekseerRenderer::RendererShaderType::AdvancedUnlit, "AdvancedUnlit");
	replace(impl->ShaderAdLit, EffekseerRenderer::RendererShaderType::AdvancedLit, "AdvancedLit");
	replace(impl->ShaderAdDistortion, EffekseerRenderer::RendererShaderType::AdvancedBackDistortion, "AdvancedDistortion");
	fogConstantBuffer = std::make_unique<Gpu::ConstantBuffer>(Game::Graphics::Instance().GetDevice(), sizeof(FogConstants));
}

void EffectManager::Finalize()
{
	playbackObjects.clear();
	effectPlaybacks.clear();
	effectData.clear();
	fogConstantBuffer.reset();
}

void EffectManager::Update(const Camera* camera)
{
	PROFILE_FUNCTION();
	// 行列は Update で反映されるので先に設定
	if (camera)
	{
		const Matrix& view = camera->GetView();
		for (const EffectPlayback& playback : effectPlaybacks)
		{
			if (playback.layer != 0 || !playback.billboard) continue;
			SetBaseMatrix(effekseerManager, playback.handle,
				CreateBillboardTransform(playback.transform, view));
		}
	}

	// 引数は 60fps でのフレーム数
	effekseerManager->Update(Game::Time::deltaTime * 60.0f);

	// 終わったものを消す
	for (const auto& object : playbackObjects)
		if (object && !object->IsPendingDestroy()) object->Update();
	std::erase_if(playbackObjects, [](const std::shared_ptr<Object>& object)
	{
		return !object || object->IsPendingDestroy();
	});
	std::erase_if(effectPlaybacks, [this](const EffectPlayback& playback)
	{
		return !effekseerManager || playback.handle < 0 ||
			!effekseerManager->Exists(playback.handle);
	});
}

void EffectManager::Render(const RenderContext& rc)
{
	PROFILE_FUNCTION();
	if (!rc.camera) return;

	const Matrix& view = rc.camera->GetView();
	const Matrix& projection = rc.camera->Get_projection();
	const RenderSettings& settings = rc.renderSettings;
	effekseerRenderer->SetCameraMatrix(*reinterpret_cast<const Effekseer::Matrix44*>(&view));
	effekseerRenderer->SetProjectionMatrix(*reinterpret_cast<const Effekseer::Matrix44*>(&projection));
	for (const EffectPlayback& playback : effectPlaybacks)
	{
		if (playback.layer != 0) continue;

		if (!effekseerManager->Exists(playback.handle)) continue;

		if (playback.billboard)
			SetBaseMatrix(effekseerManager, playback.handle,
				CreateBillboardTransform(playback.transform, view));

		effekseerManager->SetLayer(playback.handle, 0);
	}

	effekseerRenderer->BeginRendering();

	ID3D11DeviceContext* dc = rc.deviceContext;

	// フォグ
	const auto viewport = RenderOutput::GetViewport(dc);
	FogConstants fog{};
	fog.inverseViewProjection = (view * projection).Invert();
	const Vector3 eye = rc.camera->GetEye();
	fog.cameraPosition = {eye.x, eye.y, eye.z, 1.0f};
	fog.viewport = {viewport.TopLeftX, viewport.TopLeftY,
		1.0f / std::max(viewport.Width, 1.0f), 1.0f / std::max(viewport.Height, 1.0f)};
	fog.parameters = {settings.distanceFogStart, settings.distanceFogEnd,
		settings.distanceFogStrength, settings.showFog && settings.distanceFogEnabled ? 1.0f : 0.0f};
	auto previousFogBuffer = Gpu::ConstantBuffer::GetBoundPS(dc, 13);
	fogConstantBuffer->Update(dc, &fog);
	fogConstantBuffer->BindPS(dc, 13);

	Effekseer::Manager::DrawParameter param;
	param.CameraCullingMask = 1 << 0;
	const Matrix viewProjection = view * projection;
	param.ViewProjectionMatrix =
		*reinterpret_cast<const Effekseer::Matrix44*>(&viewProjection);
	effekseerManager->Draw(param);

	effekseerRenderer->EndRendering();
	Gpu::ConstantBuffer::BindNativePS(dc, 13, previousFogBuffer.Get());
}

void EffectManager::Render2D(const RenderContext& rc)
{
	PROFILE_FUNCTION();
	const float width = Game::Graphics::ScreenWidth;
	const float height = Game::Graphics::ScreenHeight;
	if (width <= 0.0f || height <= 0.0f) return;

	const Matrix view = Matrix::Identity;
	const Matrix projection = DirectX::XMMatrixOrthographicLH(width, height, -10000.0f, 10000.0f);

	constexpr int layer = 1;

	effekseerRenderer->SetCameraMatrix(*reinterpret_cast<const Effekseer::Matrix44*>(&view));
	effekseerRenderer->SetProjectionMatrix(
		*reinterpret_cast<const Effekseer::Matrix44*>(&projection));

	effekseerRenderer->BeginRendering();

	ID3D11DeviceContext* dc = rc.deviceContext;

	// 2D はフォグなし、空の値を渡す
	FogConstants fog{};
	auto previousFogBuffer = Gpu::ConstantBuffer::GetBoundPS(dc, 13);

	fogConstantBuffer->Update(dc, &fog);
	fogConstantBuffer->BindPS(dc, 13);

	const Matrix viewProjection = view * projection;

	// 2D のレイヤーだけ描く
	Effekseer::Manager::DrawParameter parameter;
	parameter.CameraCullingMask = 1 << layer;
	parameter.ViewProjectionMatrix =
		*reinterpret_cast<const Effekseer::Matrix44*>(&viewProjection);

	effekseerManager->Draw(parameter);

	effekseerRenderer->EndRendering();
	Gpu::ConstantBuffer::BindNativePS(dc, 13, previousFogBuffer.Get());
}

std::shared_ptr<Effect> EffectManager::LoadEffect(std::string_view effectPath)
{
	PROFILE_FUNCTION();
	if (effectPath.empty()) Console::LogThrow("エフェクトのパスが空です");

	const auto path = std::filesystem::weakly_canonical(ResourceManager::ResolveSourcePath(
		ResourcePath::Path(ResourceManager::Instance().ResolveResourcePath(effectPath, ResourceManager::ResourceType::Effect))));
	const std::string key = ResourcePath::Text(path);
	const std::vector<uint8_t>* data = nullptr;
	if (const auto found = effectData.find(key); found != effectData.end()) data = &found->second;
	else
	{
		auto file = BinaryFile::Read(path);
		if (!file.Is_valid() || !file.Get_size()) Console::LogThrow("エフェクトファイルの読み込みに失敗しました: " + key);

		data = &effectData.emplace(key, file.TakeData()).first->second;
	}
	auto loaded = std::shared_ptr<Effect>(new Effect(data->data(), data->size()));
	if (!loaded->Is_valid()) Console::LogThrow("エフェクトの読み込みに失敗しました: " + key);

	return loaded;
}

std::vector<std::string> EffectManager::GetEffectPaths()
{
	auto root = ResourceManager::GetResourceRoot();
	root /= "Effect";
	std::vector<std::string> paths;
	std::error_code error;
	for (std::filesystem::recursive_directory_iterator iterator(root, error), end;
		!error && iterator != end; iterator.increment(error))
	{
		if (!iterator->is_regular_file(error)) continue;
		auto extension = ResourcePath::Text(iterator->path().extension());
		std::transform(extension.begin(), extension.end(), extension.begin(),
			[](unsigned char character) { return static_cast<char>(std::tolower(character)); });
		if (extension != ".efkpkg") continue;
		auto relative = iterator->path().lexically_relative(root);
		paths.push_back(ResourceManager::ShortResourcePath(ResourcePath::Text(relative), ResourceManager::ResourceType::Effect));
	}
	std::sort(paths.begin(), paths.end());

	return paths;
}

Effekseer::Handle EffectManager::PlayDetached(
	const std::shared_ptr<Effect>& effect, const Matrix& transform, bool billboard)
{
	if (!effect || !effect->Is_valid()) return -1;

	auto object = std::make_shared<DetachedEffectObject>(effect, transform);
	const Effekseer::Handle handle = object->Get_handle();
	if (handle < 0) return -1;

	if (auto* playback = FindPlayback(effect.get(), handle)) playback->billboard = billboard;

	object->Awake();
	object->Start();
	playbackObjects.push_back(std::move(object));

	return handle;
}

Effekseer::Handle EffectManager::Play2D(const std::shared_ptr<Effect>& effect,
	const Vector2& screenPosition, float scale)
{
	if (!effekseerManager || !effect || !effect->Is_valid()) return -1;

	const float width = Game::Graphics::ScreenWidth;
	const float height = Game::Graphics::ScreenHeight;
	if (width <= 0.0f || height <= 0.0f) return -1;

	// 左上原点の画面座標 → 中央原点・上がプラスの座標
	const Vector3 position(screenPosition.x - width * 0.5f, height * 0.5f - screenPosition.y, 0.0f);

	const auto handle = effect->Play(position, scale);
	if (handle < 0) return handle;

	constexpr int layer = 1;
	effekseerManager->SetLayer(handle, layer);

	if (auto* playback = FindPlayback(effect.get(), handle))
	{
		playback->layer = layer;
		playback->billboard = false;
	}

	return handle;
}

Matrix EffectManager::CreateBillboardTransform(const Matrix& source, const Matrix& view)
{
	const Vector3 sourceRight(source._11, source._12, source._13);
	const Vector3 sourceUp(source._21, source._22, source._23);
	const Vector3 sourceFront(source._31, source._32, source._33);

	const float scaleX = sourceRight.Length();
	const float scaleY = sourceUp.Length();
	const float scaleZ = sourceFront.Length();
	const Vector3 position(source._41, source._42, source._43);

	// 元の回転を捨ててカメラの各軸へ置き換える
	const Matrix cameraTransform = view.Invert();
	const Vector3 right =
		Vector3(cameraTransform._11, cameraTransform._12, cameraTransform._13) * scaleX;
	const Vector3 up =
		Vector3(cameraTransform._21, cameraTransform._22, cameraTransform._23) * scaleY;
	const Vector3 front =
		Vector3(cameraTransform._31, cameraTransform._32, cameraTransform._33) * scaleZ;
	return Matrix(
		right.x, right.y, right.z, 0.0f,
		up.x, up.y, up.z, 0.0f,
		front.x, front.y, front.z, 0.0f,
		position.x, position.y, position.z, 1.0f);
}

EffectManager::EffectPlayback* EffectManager::FindPlayback(const Effect* effect, Effekseer::Handle handle)
{
	for (EffectPlayback& playback : effectPlaybacks)
		if (playback.effect == effect && playback.handle == handle) return &playback;

	return nullptr;
}

void EffectManager::RegisterPlayback(
	const Effect* effect, Effekseer::Handle handle, bool billboard)
{
	if (!effect || handle < 0) return;

	std::erase_if(effectPlaybacks, [handle](const EffectPlayback& playback)
	{
		return playback.handle == handle;
	});
	effectPlaybacks.push_back({effect, handle, Matrix::Identity, billboard});
	effekseerManager->SetLayer(handle, 0);
}

void EffectManager::SetPlaybackTransform(
	const Effect* effect, Effekseer::Handle handle, const Matrix& transform)
{
	if (auto* playback = FindPlayback(effect, handle))
	{
		playback->transform = transform;
		SetBaseMatrix(effekseerManager, handle, transform);
	}
}

void EffectManager::SetPlaybackPosition(
	const Effect* effect, Effekseer::Handle handle, const Vector3& position)
{
	if (auto* playback = FindPlayback(effect, handle))
	{
		playback->transform.Translation(position);
		SetBaseMatrix(effekseerManager, handle, playback->transform);
	}
}

void EffectManager::SetPlaybackScale(
	const Effect* effect, Effekseer::Handle handle, const Vector3& scale)
{
	auto* playback = FindPlayback(effect, handle);
	if (!playback) return;

	// 回転と位置は残してスケールだけ差し替える
	[[maybe_unused]] Vector3 currentScale;
	Quaternion rotation;
	Vector3 position;
	Matrix matrix = playback->transform;
	if (!matrix.Decompose(currentScale, rotation, position)) return;

	playback->transform = Matrix::CreateScale(scale) *
		Matrix::CreateFromQuaternion(rotation) * Matrix::CreateTranslation(position);
	SetBaseMatrix(effekseerManager, handle, playback->transform);
}

void EffectManager::SetBillboard(const Effect* effect, bool value)
{
	if (!effect) return;

	for (EffectPlayback& playback : effectPlaybacks)
	{
		if (playback.effect != effect) continue;
		playback.billboard = value;
		if (!value) SetBaseMatrix(effekseerManager, playback.handle, playback.transform);
	}
}

void EffectManager::StopPlayback(const Effect* effect, Effekseer::Handle handle)
{
	std::erase_if(effectPlaybacks, [effect, handle](const EffectPlayback& playback)
	{
		return playback.effect == effect && playback.handle == handle;
	});
}

void EffectManager::ReleaseEffect(const Effect* effect)
{
	std::erase_if(effectPlaybacks, [effect](const EffectPlayback& playback)
	{
		return playback.effect == effect;
	});
}
