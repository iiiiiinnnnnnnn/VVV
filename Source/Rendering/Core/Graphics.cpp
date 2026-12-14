#include "Application/SettingsAndDebug/DebugUtil.h"
#include "Graphics.h"
#include "Resource/Texture.h"
#include "Rendering/Lighting/LightManager.h"
#include "Rendering/Shader/CommonBufferSlots.h"
#include "Rendering/Shader/FogData.h"
#include "Rendering/Shader/TimeData.h"

#include <d3d11_4.h>
#include <stdexcept>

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
			_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));
			if (FAILED(hr) || !immediateContext)
				throw std::runtime_error("D3D11 device creation failed.");

			// マルチスレッド保護の有効化
			Microsoft::WRL::ComPtr<ID3D11Multithread> multithread;
			hr = immediateContext.As(&multithread);
			if (FAILED(hr) || !multithread)
				throw std::runtime_error(
					"D3D11 immediate context does not support multithread protection.");
			multithread->SetMultithreadProtected(TRUE);
		}

		// フレームバッファ生成
		RecreateFrameBuffers(screenWidth, screenHeight);

		cameraConstantBuffer = std::make_unique<Gpu::ConstantBuffer>(device.Get(), sizeof(CameraData));
		lightConstantBuffer = std::make_unique<Gpu::ConstantBuffer>(device.Get(), sizeof(LightData));
		fogConstantBuffer = std::make_unique<Gpu::ConstantBuffer>(device.Get(), sizeof(FogData));
		timeConstantBuffer = std::make_unique<Gpu::ConstantBuffer>(device.Get(), sizeof(TimeData));
		skinningConstantBuffer = std::make_unique<Gpu::ConstantBuffer>(device.Get(), sizeof(SkinningData));

		const SkinningData skinningData{};
		UpdateSkinningData(skinningData);
		RenderContext commonContext{};
		UpdateCommonBuffers(commonContext);

		// 各レンダラー生成
		// 共通ステート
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
		primitiveRenderer = std::make_unique<PrimitiveRenderer>(device.Get());
		debugSolidRenderer = std::make_unique<DebugSolidRenderer>(device.Get());
		trailRenderer	  = std::make_unique<TrailRenderer>(device.Get());
		shapeRenderer     = std::make_unique<ShapeRenderer>(device.Get());
		modelRenderer     = std::make_unique<ModelRenderer>(device.Get());
		spriteRenderer    = std::make_unique<SpriteRenderer>(device.Get());
		shadowMapRenderer = std::make_unique<ShadowMapRenderer>(device.Get());
		skyBoxRenderer    = std::make_unique<SkyBoxRenderer>(device.Get());

		// IBLテクスチャ読み込み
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
			skinningConstantBuffer->Get()
		};
		auto* dc = immediateContext.Get();
		dc->VSSetConstantBuffers(COMMON_CAMERA_SLOT, _countof(buffers), buffers);
		dc->HSSetConstantBuffers(COMMON_CAMERA_SLOT, _countof(buffers), buffers);
		dc->DSSetConstantBuffers(COMMON_CAMERA_SLOT, _countof(buffers), buffers);
		dc->GSSetConstantBuffers(COMMON_CAMERA_SLOT, _countof(buffers), buffers);
		dc->PSSetConstantBuffers(COMMON_CAMERA_SLOT, _countof(buffers), buffers);
		dc->CSSetConstantBuffers(COMMON_CAMERA_SLOT, _countof(buffers), buffers);
	}

	void Graphics::UpdateCommonBuffers(const RenderContext& rc) const
	{
		CameraData cameraData{};
		if (rc.camera)
		{
			cameraData.viewProjection = rc.camera->GetView() * rc.camera->GetProjection();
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
		auto* dc = immediateContext.Get();

		// 全更新
		lightConstantBuffer->Update(dc, &lightData);
		fogConstantBuffer->Update(dc, &fogData);
		timeConstantBuffer->Update(dc, &timeData);

		// 共通cbufferバインド
		BindCommonBuffers();
	}

	void Graphics::UpdateCameraData(const CameraData& data) const
	{
		cameraConstantBuffer->Update(immediateContext.Get(), &data);
	}

	void Graphics::UpdateSkinningData(const SkinningData& data) const
	{
		skinningConstantBuffer->Update(immediateContext.Get(), &data);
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
		_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));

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
		const std::filesystem::path lutPath = skyDir / (name + "_lut_ggx.dds");
		const std::filesystem::path specularPath = skyDir / (name + "_specular_pmrem.dds");
		const std::filesystem::path diffusePath = skyDir / (name + "_diffuse_iem.dds");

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

		newGGXLUT = Texture(device.Get(), lutPath.generic_string().c_str(), true).GetShaderResourceView();

		newSpecularPMREM = Texture(device.Get(), specularPath.generic_string().c_str(), true).GetShaderResourceView();

		newDiffuseIEM = Texture(device.Get(), diffusePath.generic_string().c_str(), true).GetShaderResourceView();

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

			const std::string filename = path.filename().generic_string();
			const std::string suffix = "_specular_pmrem.dds";
			if (filename.size() <= suffix.size() ||
				filename.compare(filename.size() - suffix.size(), suffix.size(), suffix) != 0)
			{
				continue;
			}

			const std::string name = filename.substr(0, filename.size() - suffix.size());
			if (std::filesystem::exists(skyDir / (name + "_lut_ggx.dds")) &&
				std::filesystem::exists(skyDir / (name + "_diffuse_iem.dds")))
			{
				skyMapNames.push_back(name);
			}
		}

		std::sort(skyMapNames.begin(), skyMapNames.end());
	}

	void Graphics::DrawSkyMapGUI()
	{
		if (ImGui::Button("Refresh Sky Maps"))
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

		if (ImGui::BeginCombo("Sky Map", preview))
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
