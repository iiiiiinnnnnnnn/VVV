#include "Graphics.h"
#include "Core/Foundation/Console.h"

#include <d3d11_4.h>

#include "Resource/Texture.h"
#include "Resource/ResourcePath.h"
#include "Rendering/Lighting/LightManager.h"
#include "CommonBufferSlots.h"
#include "Rendering/Shader/FogData.h"
#include "Rendering/Shader/TimeData.h"
#include "Rendering/Core/MaterialManager.h"

namespace Game
{
	float Graphics::ScreenWidth = 0.0f;
	float Graphics::ScreenHeight = 0.0f;

	Vector2 Graphics::GetMouseNDC(float mouseX, float mouseY) const
	{
		const float width = std::max(ScreenWidth, 1.0f);
		const float height = std::max(ScreenHeight, 1.0f);

		return {
			mouseX / width * 2.0f - 1.0f,
			1.0f - mouseY / height * 2.0f};
	}

	void Graphics::Initialize(HWND hWnd)
	{
		this->hWnd = hWnd;
		RECT rc;
		GetClientRect(hWnd, &rc);

		UINT screenWidth  = rc.right - rc.left;
		UINT screenHeight = rc.bottom - rc.top;

		HRESULT hr = S_OK;

		// デバイス＆スワップチェーンの生成
		{
			UINT createDeviceFlags = 0;
			#if defined(DEBUG) || defined(_DEBUG)
			createDeviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
			#endif

			D3D_FEATURE_LEVEL featureLevels[] =
			{
				D3D_FEATURE_LEVEL_11_0,
				D3D_FEATURE_LEVEL_10_1,
				D3D_FEATURE_LEVEL_10_0,
				D3D_FEATURE_LEVEL_9_3,
				D3D_FEATURE_LEVEL_9_2,
				D3D_FEATURE_LEVEL_9_1,
			};

			DXGI_SWAP_CHAIN_DESC swapchainDesc;
			{
				swapchainDesc.BufferDesc.Width                   = screenWidth;
				swapchainDesc.BufferDesc.Height                  = screenHeight;
				swapchainDesc.BufferDesc.RefreshRate.Numerator   = 60;
				swapchainDesc.BufferDesc.RefreshRate.Denominator = 1;
				swapchainDesc.BufferDesc.Format                  = DXGI_FORMAT_R16G16B16A16_FLOAT;
				swapchainDesc.BufferDesc.ScanlineOrdering        = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
				swapchainDesc.BufferDesc.Scaling                 = DXGI_MODE_SCALING_UNSPECIFIED;
				swapchainDesc.SampleDesc.Count                   = 1;
				swapchainDesc.SampleDesc.Quality                 = 0;
				swapchainDesc.BufferUsage                        = DXGI_USAGE_RENDER_TARGET_OUTPUT;
				swapchainDesc.BufferCount                        = 2;
				swapchainDesc.OutputWindow                       = hWnd;
				swapchainDesc.Windowed                           = TRUE;
				swapchainDesc.SwapEffect                         = DXGI_SWAP_EFFECT_FLIP_DISCARD;
				swapchainDesc.Flags                              = 0;
			}

			D3D_FEATURE_LEVEL featureLevel;
			hr = D3D11CreateDeviceAndSwapChain(
				nullptr,
				D3D_DRIVER_TYPE_HARDWARE,
				nullptr,
				createDeviceFlags,
				featureLevels,
				ARRAYSIZE(featureLevels),
				D3D11_SDK_VERSION,
				&swapchainDesc,
				swapchain.GetAddressOf(),
				device.GetAddressOf(),
				&featureLevel,
				immediateContext.GetAddressOf()
			);
			if (FAILED(hr)) Console::LogThrow("D3D11デバイスの作成に失敗しました");
			if (FAILED(hr) || !immediateContext)
				Console::LogThrow("D3D11デバイスの作成に失敗しました");

			// マルチスレッド保護の有効化
			Microsoft::WRL::ComPtr<ID3D11Multithread> multithread;
			hr = immediateContext.As(&multithread);
			if (FAILED(hr) || !multithread)
				Console::LogThrow(
					"D3D11コンテキストがマルチスレッド保護に対応していません");
			multithread->SetMultithreadProtected(TRUE);
		}

		// フレームバッファ生成
		RecreateFrameBuffers(screenWidth, screenHeight);

		////////////////////////////////////////////////////////////////////////////////////////////////////
		// 共通定数バッファ生成
		////////////////////////////////////////////////////////////////////////////////////////////////////
		cameraConstantBuffer = std::make_unique<Gpu::ConstantBuffer>(device.Get(), sizeof(CameraData));
		lightConstantBuffer = std::make_unique<Gpu::ConstantBuffer>(device.Get(), sizeof(LightData));
		fogConstantBuffer = std::make_unique<Gpu::ConstantBuffer>(device.Get(), sizeof(FogData));
		timeConstantBuffer = std::make_unique<Gpu::ConstantBuffer>(device.Get(), sizeof(TimeData));
		skinningConstantBuffer = std::make_unique<Gpu::ConstantBuffer>(device.Get(), sizeof(SkinningData));
		shadowConstantBuffer = std::make_unique<Gpu::ConstantBuffer>(device.Get(), sizeof(ShadowData));

		// 初期値設定して更新回しておく
		const SkinningData skinningData{};
		UpdateSkinningData(skinningData);

		////////////////////////////////////////////////////////////////////////////////////////////////////
		// 共通ステート生成
		////////////////////////////////////////////////////////////////////////////////////////////////////
		OpaqueBlendState = std::make_unique<Gpu::BlendState>(device.Get(), false, D3D11_BLEND_ONE, D3D11_BLEND_ZERO);
		TransparentBlendState = std::make_unique<Gpu::BlendState>(device.Get(), true, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA);
		AdditiveBlendState = std::make_unique<Gpu::BlendState>(device.Get(), true, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_ONE);
		SubtractiveBlendState = std::make_unique<Gpu::BlendState>(device.Get(), true, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_ONE, D3D11_BLEND_OP_REV_SUBTRACT);
		MultiplicativeBlendState = std::make_unique<Gpu::BlendState>(device.Get(), true, D3D11_BLEND_DEST_COLOR, D3D11_BLEND_ZERO);
		DepthWriteState = std::make_unique<Gpu::DepthStencilState>(device.Get(), true, true);
		DepthReadState = std::make_unique<Gpu::DepthStencilState>(device.Get(), true, false);
		DepthWriteOnlyState = std::make_unique<Gpu::DepthStencilState>(device.Get(), true, true, D3D11_COMPARISON_ALWAYS);
		DepthDisabledState = std::make_unique<Gpu::DepthStencilState>(device.Get(), false, false);
		SolidRasterizerState = std::make_unique<Gpu::RasterizerState>(device.Get(), D3D11_FILL_SOLID, D3D11_CULL_NONE);
		BackCullRasterizerState = std::make_unique<Gpu::RasterizerState>(device.Get(), D3D11_FILL_SOLID, D3D11_CULL_BACK);
		WireframeRasterizerState = std::make_unique<Gpu::RasterizerState>(device.Get(), D3D11_FILL_WIREFRAME, D3D11_CULL_NONE, true);
		WireframeBackCullRasterizerState = std::make_unique<Gpu::RasterizerState>(device.Get(), D3D11_FILL_WIREFRAME, D3D11_CULL_BACK, true);
		PointWrapSamplerState = std::make_unique<Gpu::SamplerState>(device.Get(), D3D11_FILTER_MIN_MAG_MIP_POINT, D3D11_TEXTURE_ADDRESS_WRAP);
		PointWrapBaseLevelSamplerState = std::make_unique<Gpu::SamplerState>(device.Get(), D3D11_FILTER_MIN_MAG_MIP_POINT, D3D11_TEXTURE_ADDRESS_WRAP, 1, 0.0f, 0.0f);
		PointClampSamplerState = std::make_unique<Gpu::SamplerState>(device.Get(), D3D11_FILTER_MIN_MAG_MIP_POINT, D3D11_TEXTURE_ADDRESS_CLAMP);
		LinearWrapSamplerState = std::make_unique<Gpu::SamplerState>(device.Get(), D3D11_FILTER_MIN_MAG_MIP_LINEAR, D3D11_TEXTURE_ADDRESS_WRAP);
		LinearClampSamplerState = std::make_unique<Gpu::SamplerState>(device.Get(), D3D11_FILTER_MIN_MAG_MIP_LINEAR, D3D11_TEXTURE_ADDRESS_CLAMP);
		AnisotropicWrapSamplerState = std::make_unique<Gpu::SamplerState>(device.Get(), D3D11_FILTER_ANISOTROPIC, D3D11_TEXTURE_ADDRESS_WRAP, 16);
		
		RenderContext commonContext{};
		UpdateCommonBuffers(commonContext);

		////////////////////////////////////////////////////////////////////////////////////////////////////
		// 共通レンダラー生成
		////////////////////////////////////////////////////////////////////////////////////////////////////

		primitiveRenderer = std::make_unique<PrimitiveRenderer>(device.Get());
		debugSolidRenderer = std::make_unique<DebugSolidRenderer>(device.Get());
		trailRenderer	  = std::make_unique<TrailRenderer>(device.Get());
		shapeRenderer     = std::make_unique<ShapeRenderer>(device.Get());
		modelRenderer     = std::make_unique<ModelRenderer>();
		spriteRenderer    = std::make_unique<SpriteRenderer>(device.Get());
		shadowMapRenderer = std::make_unique<ShadowMapRenderer>(device.Get());
		skyBoxRenderer    = std::make_unique<SkyBoxRenderer>(device.Get());

		///////////////////////////////////////////////////////////////////////////////////////////////////////
		// IBLテクスチャ生成
		///////////////////////////////////////////////////////////////////////////////////////////////////////
		RefreshSkyMapList();
		LoadSkyMap("Default");
	}

	void Graphics::BindCommonBuffers() const
	{
		ID3D11Buffer* buffers[] = {
			cameraConstantBuffer->Get(),
			lightConstantBuffer->Get(),
			fogConstantBuffer->Get(),
			timeConstantBuffer->Get(),
			skinningConstantBuffer->Get(),
			shadowConstantBuffer->Get()
		};

		auto* dc = immediateContext.Get();
		dc->VSSetConstantBuffers(COMMON_CAMERA_SLOT, _countof(buffers), buffers);
		dc->HSSetConstantBuffers(COMMON_CAMERA_SLOT, _countof(buffers), buffers);
		dc->DSSetConstantBuffers(COMMON_CAMERA_SLOT, _countof(buffers), buffers);
		dc->GSSetConstantBuffers(COMMON_CAMERA_SLOT, _countof(buffers), buffers);
		dc->PSSetConstantBuffers(COMMON_CAMERA_SLOT, _countof(buffers), buffers);
		dc->CSSetConstantBuffers(COMMON_CAMERA_SLOT, _countof(buffers), buffers);
	}

	ID3D11SamplerState* Graphics::GetMaterialSampler(MaterialSampler sampler) const
	{
		switch (sampler)
		{
		case MaterialSampler::LinearWrap: return LinearWrapSamplerState->Get();
		case MaterialSampler::LinearClamp: return LinearClampSamplerState->Get();
		case MaterialSampler::PointWrap: return PointWrapSamplerState->Get();
		case MaterialSampler::PointClamp: return PointClampSamplerState->Get();
		case MaterialSampler::AnisotropicWrap: return AnisotropicWrapSamplerState->Get();
		case MaterialSampler::PointWrapBaseLevel: return PointWrapBaseLevelSamplerState->Get();
		default: Console::LogThrow("マテリアルのサンプラーが不正です");
		}
	}

	void Graphics::BindCommonSamplers(ID3D11DeviceContext* context) const
	{
		ID3D11SamplerState* samplers[CommonSamplerCount] = {
			GetMaterialSampler(MaterialSampler::LinearWrap),
			GetMaterialSampler(MaterialSampler::LinearClamp),
			GetMaterialSampler(MaterialSampler::PointWrap),
			GetMaterialSampler(MaterialSampler::PointClamp),
			GetMaterialSampler(MaterialSampler::AnisotropicWrap)
		};

		context->VSSetSamplers(0, CommonSamplerCount, samplers);
		context->PSSetSamplers(0, CommonSamplerCount, samplers);
		context->GSSetSamplers(0, CommonSamplerCount, samplers);
		context->HSSetSamplers(0, CommonSamplerCount, samplers);
		context->DSSetSamplers(0, CommonSamplerCount, samplers);
		context->CSSetSamplers(0, CommonSamplerCount, samplers);
	}

	void Graphics::UpdateCommonBuffers(const RenderContext& rc) const
	{
		auto* dc = immediateContext.Get();

		CameraData cameraData{};
		if (rc.camera)
		{
			cameraData.viewProjection = rc.camera->GetView() * rc.camera->Get_projection();
			cameraData.viewPosition = rc.camera->GetEye();
		}
		cameraData.previewShadingMode = static_cast<float>(rc.renderSettings.shadingMode);
		UpdateCameraData(cameraData);

		// ライト
		const LightData lightData = rc.lightManager ? rc.lightManager->Convert() : LightData{};

		// フォグ
		FogData fogData{};
		fogData.distanceFogColor = rc.renderSettings.distanceFogColor;
		fogData.distanceFogStart = rc.renderSettings.distanceFogStart;
		fogData.distanceFogEnd = rc.renderSettings.distanceFogEnd;
		fogData.distanceFogStrength = rc.renderSettings.distanceFogStrength;
		fogData.distanceFogEnabled = rc.renderSettings.distanceFogEnabled ? 1.0f : 0.0f;

		// タイム
		const TimeData timeData = TimeData::createFromGameTime();

		// 全更新
		lightConstantBuffer->Update(dc, &lightData);
		MaterialManager::Instance().SetCommonBuffer(COMMON_LIGHT_SLOT, &lightData, sizeof(lightData));
		fogConstantBuffer->Update(dc, &fogData);
		MaterialManager::Instance().SetCommonBuffer(COMMON_FOG_SLOT, &fogData, sizeof(fogData));
		timeConstantBuffer->Update(dc, &timeData);
		MaterialManager::Instance().SetCommonBuffer(COMMON_TIME_SLOT, &timeData, sizeof(timeData));

		UpdateShadowData(rc);

		// 共通cbufferバインド
		BindCommonBuffers();
	}

	void Graphics::UpdateCameraData(const CameraData& data) const
	{
		MaterialManager::Instance().SetCommonBuffer(COMMON_CAMERA_SLOT, &data, sizeof(data));
		cameraConstantBuffer->Update(immediateContext.Get(), &data);
	}

	void Graphics::UpdateSkinningData(const SkinningData& data) const
	{
		MaterialManager::Instance().SetCommonBuffer(COMMON_SKINNING_SLOT, &data, sizeof(data));
		skinningConstantBuffer->Update(immediateContext.Get(), &data);
	}

	void Graphics::UpdateShadowData(const RenderContext& rc) const
	{
		ShadowData data{};
		data.lightViewProjections = rc.shadowMapContext.lightViewProjections;
		data.cascadeSplits = rc.shadowMapContext.cascadeSplits;
		const Vector3 front = rc.camera ? rc.camera->GetFront() : Vector3::Zero;
		data.cameraFront = Vector4(front.x, front.y, front.z, 0.0f);
		data.shadowColor = rc.shadowMapContext.shadowColor;
		data.shadowBias = rc.shadowMapContext.shadowBias;
		data.pcfKernelSize = rc.shadowMapContext.pcfKernelSize;
		shadowConstantBuffer->Update(immediateContext.Get(), &data);
		MaterialManager::Instance().SetCommonBuffer(COMMON_SHADOW_SLOT, &data, sizeof(data));
	}

	void Graphics::Present(UINT syncInterval)
	{
		swapchain->Present(syncInterval, 0);

		const int requestedState = requestedBorderlessFullscreen.exchange(-1);
		if (requestedState >= 0 && borderlessFullscreen != (requestedState != 0))
		{
			ToggleBorderlessFullscreen();
		}

		if (requestToggleBorderlessFullscreen)
		{
			requestToggleBorderlessFullscreen = false;
			ToggleBorderlessFullscreen();
		}
	}

	void Graphics::RequestToggleBorderlessFullscreen()
	{
		requestToggleBorderlessFullscreen = true;
	}

	void Graphics::SetBorderlessFullscreen(bool enabled)
	{
		requestedBorderlessFullscreen.store(enabled ? 1 : 0);
	}

	void Graphics::ToggleBorderlessFullscreen()
	{
		if (!borderlessFullscreen)
		{
			// 排他的フルスクリーンにはせず、モニター全体を覆う枠なしウィンドウにする。
			swapchain->SetFullscreenState(FALSE, nullptr);

			windowedStyle = GetWindowLongPtr(hWnd, GWL_STYLE);
			windowedExStyle = GetWindowLongPtr(hWnd, GWL_EXSTYLE);
			windowedPlacement.length = sizeof(WINDOWPLACEMENT);
			GetWindowPlacement(hWnd, &windowedPlacement);

			MONITORINFO monitorInfo = {};
			monitorInfo.cbSize = sizeof(MONITORINFO);
			GetMonitorInfo(MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST), &monitorInfo);

			SetWindowLongPtr(
				hWnd,
				GWL_STYLE,
				windowedStyle & ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU));
			SetWindowLongPtr(
				hWnd,
				GWL_EXSTYLE,
				windowedExStyle & ~(WS_EX_DLGMODALFRAME | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE));
			SetWindowPos(
				hWnd,
				HWND_TOP,
				monitorInfo.rcMonitor.left,
				monitorInfo.rcMonitor.top,
				monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left,
				monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top,
				SWP_NOOWNERZORDER | SWP_FRAMECHANGED);

			borderlessFullscreen = true;
		}
		else
		{
			// ウィンドウ化

			SetWindowLongPtr(hWnd, GWL_STYLE, windowedStyle);
			SetWindowLongPtr(hWnd, GWL_EXSTYLE, windowedExStyle);
			SetWindowPlacement(hWnd, &windowedPlacement);
			SetWindowPos(
				hWnd,
				nullptr,
				0,
				0,
				0,
				0,
				SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);

			borderlessFullscreen = false;
		}

		RECT rc{};
		GetClientRect(hWnd, &rc);

		const UINT width = static_cast<UINT>(rc.right - rc.left);
		const UINT height = static_cast<UINT>(rc.bottom - rc.top);
		if (ScreenWidth != width || ScreenHeight != height) Resize(width, height);
	}

	void Graphics::Resize(UINT width, UINT height)
	{
		if (width == 0 || height == 0)
		{
			return;
		}

		immediateContext->OMSetRenderTargets(0, nullptr, nullptr);
		immediateContext->ClearState();

		for (auto& frameBuffer : frameBuffers)
		{
			frameBuffer.reset();
		}

		HRESULT hr = swapchain->ResizeBuffers(
			0,
			width,
			height,
			DXGI_FORMAT_UNKNOWN,
			0);
		if (FAILED(hr)) Console::LogThrow("スワップチェーンのサイズ変更に失敗しました");

		RecreateFrameBuffers(width, height);
		BindCommonBuffers();
	}

	void Graphics::RecreateFrameBuffers(UINT screenWidth, UINT screenHeight)
	{
		ScreenWidth = static_cast<float>(screenWidth);
		ScreenHeight = static_cast<float>(screenHeight);

		sceneDepthTarget = std::make_unique<DepthTarget>(device.Get(), screenWidth, screenHeight,
			DXGI_FORMAT_R24G8_TYPELESS, DXGI_FORMAT_D24_UNORM_S8_UINT, DXGI_FORMAT_R24_UNORM_X8_TYPELESS);

		UINT bloomWidth = screenWidth / 4;
		UINT bloomHeight = screenHeight / 4;

		if (bloomWidth < 1)
		{
			bloomWidth = 1;
		}

		if (bloomHeight < 1)
		{
			bloomHeight = 1;
		}

		frameBuffers[static_cast<int>(FrameBufferId::Display)] =
			std::make_unique<RenderTarget>(
				device.Get(),
				swapchain.Get(),
				screenWidth,
				screenHeight);

		frameBuffers[static_cast<int>(FrameBufferId::Scene)] =
			std::make_unique<RenderTarget>(
				device.Get(),
				screenWidth,
				screenHeight,
				DXGI_FORMAT_R16G16B16A16_FLOAT);

		frameBuffers[static_cast<int>(FrameBufferId::Luminance)] =
			std::make_unique<RenderTarget>(
				device.Get(),
				bloomWidth,
				bloomHeight,
				DXGI_FORMAT_R16G16B16A16_FLOAT);

		frameBuffers[static_cast<int>(FrameBufferId::BloomWork)] =
			std::make_unique<RenderTarget>(
				device.Get(),
				bloomWidth,
				bloomHeight,
				DXGI_FORMAT_R16G16B16A16_FLOAT);

		frameBuffers[static_cast<int>(FrameBufferId::SSAO)] =
			std::make_unique<RenderTarget>(
				device.Get(),
				screenWidth,
				screenHeight,
				DXGI_FORMAT_R16G16B16A16_UNORM);

		frameBuffers[static_cast<int>(FrameBufferId::PostProcess)] =
			std::make_unique<RenderTarget>(
				device.Get(),
				screenWidth,
				screenHeight,
				DXGI_FORMAT_R16G16B16A16_FLOAT);

		frameBuffers[static_cast<int>(FrameBufferId::PostProcess2)] =
			std::make_unique<RenderTarget>(
				device.Get(),
				screenWidth,
				screenHeight,
				DXGI_FORMAT_R16G16B16A16_FLOAT);
	}

	bool Graphics::LoadSkyMap(const std::string& name)
	{
		if (name.empty())
			return false;

		const std::filesystem::path skyDir = "Resources/Sky";
		const std::filesystem::path lutPath = skyDir / ResourcePath::Path(name + "_lut_ggx.dds");
		const std::filesystem::path specularPath = skyDir / ResourcePath::Path(name + "_specular_pmrem.dds");
		const std::filesystem::path diffusePath = skyDir / ResourcePath::Path(name + "_diffuse_iem.dds");

		if (!std::filesystem::exists(lutPath) ||
			!std::filesystem::exists(specularPath) ||
			!std::filesystem::exists(diffusePath))
		{
			return false;
		}

		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> newGGXLUT;
		const std::array paths = {lutPath, specularPath, diffusePath};
		std::array<std::filesystem::file_time_type, 3> updated{};
		std::array<std::uintmax_t, 3> sizes{};
		for (size_t i = 0; i < paths.size(); ++i)
		{
			updated[i] = std::filesystem::last_write_time(paths[i]);
			sizes[i] = std::filesystem::file_size(paths[i]);
		}
		if (name == skyMapName && iblGGXLUT && iblSpecularPMREM && iblDiffuseIEM &&
			updated == skyMapUpdated && sizes == skyMapSizes) return true;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> newSpecularPMREM;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> newDiffuseIEM;

		newGGXLUT = Texture(device.Get(), ResourcePath::Text(lutPath).c_str(), true).Get_shaderResourceView();

		newSpecularPMREM = Texture(device.Get(), ResourcePath::Text(specularPath).c_str(), true).Get_shaderResourceView();

		newDiffuseIEM = Texture(device.Get(), ResourcePath::Text(diffusePath).c_str(), true).Get_shaderResourceView();

		iblGGXLUT = newGGXLUT;
		iblSpecularPMREM = newSpecularPMREM;
		iblDiffuseIEM = newDiffuseIEM;
		skyMapName = name;
		skyMapUpdated = updated;
		skyMapSizes = sizes;

		return true;
	}

	void Graphics::RefreshSkyMapList()
	{
		skyMapNames.clear();

		const std::filesystem::path skyDir = "Resources/Sky";
		if (!std::filesystem::exists(skyDir))
		{
			return;
		}

		for (const auto& entry : std::filesystem::directory_iterator(skyDir))
		{
			if (!entry.is_regular_file())
			{
				continue;
			}

			const std::filesystem::path path = entry.path();
			if (path.extension() != ".dds")
			{
				continue;
			}

			const std::string filename = ResourcePath::Text(path.filename());
			const std::string suffix = "_specular_pmrem.dds";
			if (filename.size() <= suffix.size() ||
				filename.compare(filename.size() - suffix.size(), suffix.size(), suffix) != 0)
			{
				continue;
			}

			const std::string name = filename.substr(0, filename.size() - suffix.size());
			if (std::filesystem::exists(skyDir / ResourcePath::Path(name + "_lut_ggx.dds")) &&
				std::filesystem::exists(skyDir / ResourcePath::Path(name + "_diffuse_iem.dds")))
			{
				skyMapNames.push_back(name);
			}
		}

		std::sort(skyMapNames.begin(), skyMapNames.end());
	}

	void Graphics::DrawSkyMapGUI()
	{
		if (ImGui::Button("空マップを再読込"))
		{
			RefreshSkyMapList();
		}

		if (skyMapNames.empty())
		{
			ImGui::TextDisabled("No complete sky map set found.");

			return;
		}

		int currentIndex = 0;
		for (int i = 0; i < static_cast<int>(skyMapNames.size()); ++i)
		{
			if (skyMapNames[i] == skyMapName)
			{
				currentIndex = i;
				break;
			}
		}

		const char* preview =
			currentIndex < static_cast<int>(skyMapNames.size())
				? skyMapNames[currentIndex].c_str()
				: skyMapName.c_str();

		if (ImGui::BeginCombo("空マップ", preview))
		{
			for (int i = 0; i < static_cast<int>(skyMapNames.size()); ++i)
			{
				const bool selected = skyMapNames[i] == skyMapName;
				if (ImGui::Selectable(skyMapNames[i].c_str(), selected))
				{
					LoadSkyMap(skyMapNames[i]);
				}

				if (selected)
				{
					ImGui::SetItemDefaultFocus();
				}
			}
			ImGui::EndCombo();
		}
	}
}
