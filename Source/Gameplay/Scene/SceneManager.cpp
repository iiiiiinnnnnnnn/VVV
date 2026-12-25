#include "SceneManager.h"
#include "Core/Foundation/Console.h"

#include <ProfileKit/ProfileKit.h>

#include "Application/Time/GameTime.h"
#include "TimeScaleController.h"
#include "Audio/SoundSystem.h"
#include "LoadingScene.h"
#include "Physics/Core/PhysicsManager.h"
#include "Rendering/Core/Graphics.h"

#ifdef _DEV
#include "Resource/ResourceManager.h"
#endif

namespace
{
	class ThreadSceneContextScope
	{
	public:
		ThreadSceneContextScope(PhysicsSceneContext* context)
		{
			PhysicsManager::Instance().Set_threadSceneContext(context);
		}

		~ThreadSceneContextScope()
		{
			PhysicsManager::Instance().Set_threadSceneContext(nullptr);
		}

		ThreadSceneContextScope(const ThreadSceneContextScope&) = delete;

		ThreadSceneContextScope& operator=(const ThreadSceneContextScope&) = delete;
	};

	std::string GetExceptionMessage(const std::exception_ptr& exception)
	{
		if (!exception)
		{
			return {};
		}

		try
		{
			std::rethrow_exception(exception);
		}
		catch (const std::exception& e)
		{
			return e.what();
		}
		catch (...)
		{
			return "Unknown exception occurred while loading scene.";
		}
	}
}

SceneManager::~SceneManager()
{
	Finalize();
}

void SceneManager::Initialize(std::unique_ptr<Scene> initialScene)
{
	if (initialScene) initialScene->Init();
	currentScene = std::move(initialScene);
	loadProgress = 0.0f;
}

void SceneManager::Finalize()
{
	loadRequested.store(false, std::memory_order_release);

	{
		std::lock_guard<std::mutex> lock(loadMutex);
		pendingSceneFactory = {};
	}

	JoinLoadThread();

	std::unique_ptr<LoadedScene> sceneWaitingForDestruction;

	{
		std::lock_guard<std::mutex> lock(loadMutex);

		sceneWaitingForDestruction = std::move(loadedScene);

		loadException = nullptr;
		lastLoadError.clear();
	}

	loadFinished.store(false, std::memory_order_release);

	loading.store(false, std::memory_order_release);

	loadProgress = 0.0f;

	currentScene.reset();
	sceneWaitingForDestruction.reset();
}

void SceneManager::ApplyPendingChanges()
{
	PROFILE_FUNCTION();
	ApplyLoadedScene();

	BeginPendingLoad();

	UpdateLoadProgress();
}

void SceneManager::Update()
{
	PROFILE_FUNCTION();
	if (currentScene)
	{
		currentScene->Update();
	}
}

void SceneManager::Render()
{
	PROFILE_FUNCTION();
	if (currentScene)
	{
		currentScene->Render();
		currentScene->DrawAnimatorEditor();
	}
}

bool SceneManager::RequestLoadScene(SceneFactory sceneFactory)
{
	if (!sceneFactory)
	{
		return false;
	}

	if (loading.load(std::memory_order_acquire) || loadRequested.load(std::memory_order_acquire))
	{
		return false;
	}

	{
		std::lock_guard<std::mutex> lock(loadMutex);

		pendingSceneFactory = std::move(sceneFactory);
		lastLoadError.clear();
	}

	loadRequested.store(true, std::memory_order_release);

	return true;
}

void SceneManager::BeginPendingLoad()
{
	PROFILE_FUNCTION();
	if (!loadRequested.exchange(false, std::memory_order_acq_rel))
	{
		return;
	}

	SceneFactory sceneFactory;

	{
		std::lock_guard<std::mutex> lock(loadMutex);
		sceneFactory = std::move(pendingSceneFactory);
		pendingSceneFactory = {};
	}

	if (!sceneFactory)
	{
		return;
	}

	JoinLoadThread();

	{
		std::lock_guard<std::mutex> lock(loadMutex);

		loadedScene.reset();
		loadException = nullptr;
		lastLoadError.clear();
	}

	loadFinished.store(false, std::memory_order_release);

	loading.store(true, std::memory_order_release);

	loadProgress = 0.0f;

	if (currentScene) currentScene->CapturePreviewEnvironment();

	currentScene.reset();
	TimeScaleController::CancelAll();
	Game::Time::scale = 1.0f;
	Game::Time::paused = false;
	Game::Time::deltaTime = Game::Time::unscaledDeltaTime;
	// 削除されたシーンのBGM・SEをローディング画面や次シーンへ持ち越さない
	SoundSystem::Instance().SetPaused(false);
	SoundSystem::Instance().StopAll();
	SoundSystem::Instance().ClearCache();

	currentScene = std::make_unique<LoadingScene>();
	currentScene->Init();

	if (!StartLoadThread(std::move(sceneFactory)))
	{
		loading.store(false, std::memory_order_release);
	}
}

bool SceneManager::StartLoadThread(SceneFactory sceneFactory)
{
	try
	{
		loadThread = std::thread([this, sceneFactory = std::move(sceneFactory)]() mutable {
			std::unique_ptr<LoadedScene> result;
			std::exception_ptr exception;
			const char* loadPhase = "RefreshResources";

			try
			{
#if defined(_DEV)
				auto& resources = ResourceManager::Instance();
				if (!resources.RefreshResources())
				{
					std::string error = "Resource cache refresh failed";
					if (!resources.Get_errors().empty()) error += ": " + resources.Get_errors().back();
					Console::LogThrow(error);
				}
#endif
				loadPhase = "LoadSkyMap";
				Game::Graphics& graphics = Game::Graphics::Instance();

				const std::string skyMapName = graphics.Get_skyMapName();
				graphics.RefreshSkyMapList();
				if (!graphics.LoadSkyMap(skyMapName)) graphics.LoadSkyMap("Default");

				loadPhase = "CreateSceneContext";
				result = std::make_unique<LoadedScene>();

				result->physicsContext = PhysicsManager::Instance().CreateSceneContext();

				{
					ThreadSceneContextScope contextScope(result->physicsContext.get());

					loadPhase = "Scene constructor";
					result->scene = sceneFactory();
					loadPhase = "Scene::Init";
					if (result->scene) result->scene->Init();
				}

				if (!result->scene)
				{
					Console::LogThrow("シーンの作成に失敗しました");
				}
			}
			catch (...)
			{
				const std::string errorMessage =
					std::string("[SceneLoad] ") + loadPhase + ": " + GetExceptionMessage(std::current_exception());
				OutputDebugStringA((errorMessage + "\n").c_str());
				Console::Log(errorMessage);
				exception = std::make_exception_ptr(std::runtime_error(errorMessage));

				result.reset();
			}

			{
				std::lock_guard<std::mutex> lock(loadMutex);

				loadedScene = std::move(result);
				loadException = exception;
			}

			loadFinished.store(true, std::memory_order_release);
		});
	}
	catch (...)
	{
		const std::exception_ptr exception = std::current_exception();

		{
			std::lock_guard<std::mutex> lock(loadMutex);

			lastLoadError = GetExceptionMessage(exception);
		}

		loadFinished.store(false, std::memory_order_release);

		return false;
	}

	return true;
}

void SceneManager::UpdateLoadProgress()
{
	if (!loading.load(std::memory_order_acquire))
	{
		return;
	}

	const float target = 0.9f;
	const float interpolation = std::min(Game::Time::unscaledDeltaTime * 1.5f, 1.0f);

	loadProgress += (target - loadProgress) * interpolation;

	loadProgress = std::min(loadProgress, target);
}

std::string SceneManager::GetLastLoadError() const
{
	std::lock_guard<std::mutex> lock(loadMutex);

	return lastLoadError;
}

void SceneManager::ApplyLoadedScene()
{
	PROFILE_FUNCTION();
	if (!loadFinished.load(std::memory_order_acquire))
	{
		return;
	}

	JoinLoadThread();

	std::unique_ptr<LoadedScene> result;
	std::exception_ptr exception;

	{
		std::lock_guard<std::mutex> lock(loadMutex);

		result = std::move(loadedScene);
		exception = loadException;
		loadException = nullptr;
	}

	loadFinished.store(false, std::memory_order_release);

	loading.store(false, std::memory_order_release);

	if (exception)
	{
		const std::string errorMessage = GetExceptionMessage(exception);

		{
			std::lock_guard<std::mutex> lock(loadMutex);
			lastLoadError = errorMessage;
		}

		return;
	}

	if (!result || !result->scene || !result->physicsContext)
	{
		std::lock_guard<std::mutex> lock(loadMutex);

		lastLoadError = "Loaded scene data is incomplete.";

		return;
	}

	loadProgress = 1.0f;

	currentScene.reset();
	TimeScaleController::CancelAll();
	Game::Time::scale = 1.0f;
	Game::Time::paused = false;
	Game::Time::deltaTime = Game::Time::unscaledDeltaTime;
	SoundSystem::Instance().SetPaused(false);

	PhysicsManager::Instance().SetCurrentSceneContext(std::move(result->physicsContext));

	currentScene = std::move(result->scene);
	Game::Time::deltaTime = 0.0f;
	Game::Time::unscaledDeltaTime = 0.0f;

	// 読み込み画面や起動メニューに残ったフォーカスを、新しいゲーム画面へ戻す
	if (ImGui::GetCurrentContext()) ImGui::SetWindowFocus(nullptr);
	HWND window = Game::Graphics::Instance().Get_hWnd();
	if (window)
	{
		ShowWindow(window, SW_SHOW);
		SetForegroundWindow(window);
		SetActiveWindow(window);
		SetFocus(window);
	}
}

void SceneManager::JoinLoadThread()
{
	if (loadThread.joinable())
	{
		loadThread.join();
	}
}

SceneManager::ContextScope::ContextScope(Scene* scene, Stage* stage)
	: previousScene(contextScene), previousStage(contextStage)
{
	contextScene = scene;
	contextStage = stage;
}

SceneManager::ContextScope::~ContextScope()
{
	contextScene = previousScene;
	contextStage = previousStage;
}

Stage* SceneManager::GetCurrentStage()
{
	if (contextStage) return contextStage;

	auto* scene = GetCurrentScene();

	return scene ? scene->GetCurrentStage() : nullptr;
}
