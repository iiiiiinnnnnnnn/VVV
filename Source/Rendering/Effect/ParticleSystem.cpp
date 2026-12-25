#include "ParticleSystem.h"

#include <ProfileKit/ProfileKit.h>

#include "Resource/ResourceManager.h"
#include "Rendering/Core/Graphics.h"
#include "Application/Time/GameTime.h"

ParticleSystem::ParticleSystem(ID3D11Device* device, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shaderResourceView,
	int komax, int komay, int num)
	: particles(num), vertices(num), komax(komax), komay(komay), shaderResourceView(shaderResourceView)
{
	for (auto& particle : particles) particle.type = -1;

	// 頂点バッファ
	D3D11_BUFFER_DESC bd{};
	bd.ByteWidth = static_cast<UINT>(sizeof(Vertex) * num);
	bd.Usage = D3D11_USAGE_DEFAULT;
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vertexBuffer = std::make_unique<Gpu::VertexBuffer>(device, bd);

	// 定数バッファ
	D3D11_BUFFER_DESC cbd{};
	cbd.ByteWidth = sizeof(Constants);
	cbd.Usage = D3D11_USAGE_DEFAULT;
	cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

	constantBuffer = std::make_unique<Gpu::ConstantBuffer>(device, cbd, nullptr);

	// シェーダー
	const D3D11_INPUT_ELEMENT_DESC InputElementDesc[] =
	{
		{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"PARAMETER", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
	};

	vertexShader = std::make_unique<Gpu::VertexShader>(device, ResourceManager::Instance().ResolveShaderPath(
		"Resources/Shader/System/GeometryParticleVS.cso").c_str(),
		InputElementDesc);

	geometryShader = std::make_unique<Gpu::GeometryShader>(device, ResourceManager::Instance().ResolveShaderPath(
		"Resources/Shader/System/GeometryParticleGS.cso").c_str());

	pixelShader = std::make_unique<Gpu::PixelShader>(device, ResourceManager::Instance().ResolveShaderPath(
		"Resources/Shader/System/GeometryParticlePS.cso").c_str());
}

void ParticleSystem::Update()
{
	PROFILE_FUNCTION();
	const float deltaTime = Game::Time::deltaTime;

	for (auto& particle : particles)
	{
		if (particle.type < 0) continue;

		particle.velocity += particle.acceleration * deltaTime;
		particle.position += particle.velocity * deltaTime;
		particle.lifetime.Update();

		// フェード指定がなければ 1 のまま
		const float fadeIn = particle.fadeInDuration > 0.0f
			? std::clamp(particle.lifetime.Get_elapsed() / particle.fadeInDuration, 0.0f, 1.0f)
			: 1.0f;
		const float fadeOut = particle.fadeOutDuration > 0.0f
			? std::clamp(particle.lifetime.Get_remaining() / particle.fadeOutDuration, 0.0f, 1.0f)
			: 1.0f;
		particle.alpha = std::min(fadeIn, fadeOut);

		// コマを進める、animeSpeed は 1 秒あたりのコマ数
		if (particle.anime)
		{
			particle.type += deltaTime * particle.animeSpeed;
			const float frameCount = static_cast<float>(std::max(1, komax * komay));
			while (particle.type >= frameCount) particle.type -= frameCount;
			while (particle.type < 0.0f) particle.type += frameCount;
		}

		if (particle.lifetime.Get_remaining() <= 0) particle.type = -1;
	}
}

void ParticleSystem::Render(const RenderContext& rc)
{
	PROFILE_FUNCTION();
	ID3D11DeviceContext* dc = rc.deviceContext;

	// 定数バッファ
	Constants cb{};
	cb.viewProjection = rc.camera->GetView() * rc.camera->Get_projection();
	cb.cameraRight = rc.camera->GetRight();
	cb.cameraUp = rc.camera->GetUp();
	constantBuffer->Update(dc, &cb);
	constantBuffer->BindVS(dc, 0);
	constantBuffer->BindGS(dc, 0);
	constantBuffer->BindPS(dc, 0);

	// 生きているものを頂点に詰める
	int count = 0;
	for (const auto& particle : particles)
	{
		if (particle.type < 0) continue;

		Vertex& vertex = vertices[count++];
		vertex.position = particle.position;
		vertex.texcoord = particle.size;
		vertex.color = particle.color;
		vertex.color.w *= particle.alpha;
		vertex.param = {0.0f, particle.type, static_cast<float>(komax), static_cast<float>(komay)};
	}
	vertexBuffer->Update(dc, vertices.data());

	// 描画
	Gpu::VertexBuffer::SetTopology(dc, D3D11_PRIMITIVE_TOPOLOGY_POINTLIST);
	vertexShader->Bind(dc);
	geometryShader->Bind(dc);
	pixelShader->Bind(dc);
	Gpu::PixelShader::SetShaderResources(dc, 0, shaderResourceView.Get());
	vertexBuffer->Bind(dc, sizeof(Vertex), 0, 0);
	rc.graphics->BindCommonSamplers(dc);
	vertexBuffer->Draw(dc, count);

	// 後片付け
	Gpu::PixelShader::UnbindShaderResources(dc, 0);
	Gpu::VertexShader::Unbind(dc);
	Gpu::GeometryShader::Unbind(dc);
	Gpu::PixelShader::Unbind(dc);
}

void ParticleSystem::Set(
	int type,
	float timer,
	Vector3 p,
	Vector3 v,
	Vector3 f,
	Vector2 size,
	bool anime,
	float animeSpeed,
	Color color,
	float fadeInDuration,
	float fadeOutDuration)
{
	for (auto& particle : particles)
	{
		if (particle.type >= 0) continue;

		particle.type = static_cast<float>(type);
		particle.position = p;
		particle.velocity = v;
		particle.acceleration = f;
		particle.size = size;
		particle.color = color;
		particle.alpha = 1.0f;
		particle.lifetime.Reset(timer);
		particle.fadeInDuration = fadeInDuration;
		particle.fadeOutDuration = fadeOutDuration;
		particle.anime = anime;
		particle.animeSpeed = animeSpeed;
		break;
	}
}
