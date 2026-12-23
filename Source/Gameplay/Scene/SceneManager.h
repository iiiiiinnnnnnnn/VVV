#pragma once

#include "Core/Foundation/Property.h"

#include <exception>
#include <thread>
#include <tuple>

#include "Scene.h"
#include "Physics/Core/PhysicsManager.h"

class SceneManager
{
  public:
	static SceneManager& Instance()
	{
		static SceneManager instance;
		return instance;
	}

	class ContextScope
	{
	  public:
		ContextScope(Scene* scene, Stage* stage);
		~ContextScope();

		ContextScope(const ContextScope&) = delete;
		ContextScope& operator=(const ContextScope&) = delete;

	  private:
		Scene* previousScene;
		Stage* previousStage;
	};

	void Initialize(std::unique_ptr<Scene> initialScene);
	void Finalize();
	void ApplyPendingChanges();
	void Update();
	void Render();

	template <typename T, typename... Args> bool LoadScene(Args&&... args)
	{
		// Scene基底でなければエラー
		static_assert(std::is_base_of_v<Scene, T>, "T must inherit from Scene.");

		auto arguments = std::make_tuple(std::forward<Args>(args)...);

		return RequestLoadScene([arguments = std::move(arguments)]() mutable -> std::unique_ptr<Scene> {
			return std::apply(
				[](auto&&... values) -> std::unique_ptr<Scene> {
					return std::make_unique<T>(std::forward<decltype(values)>(values)...);
				},
				std::move(arguments));
		});
	}

	template <typename T> bool LoadSceneAsync()
	{
		return LoadScene<T>();
	}

	bool IsLoading() const
	{
		return loading.load(std::memory_order_acquire);
	}

	GETTER(loadProgress)

	Scene* GetCurrentScene()
	{
		return contextScene ? contextScene : currentScene.get();
	}

	const Scene* GetCurrentScene() const
	{
		return contextScene ? contextScene : currentScene.get();
	}

	Stage* GetCurrentStage();

	CameraController* GetActiveCameraController() const
	{
		const auto* scene = GetCurrentScene();

		return scene ? scene->GetActiveCameraController() : nullptr;
	}

	std::string GetLastLoadError() const;

  private:
	using SceneFactory = std::function<std::unique_ptr<Scene>()>;

	SceneManager() = default;
	~SceneManager();

	SceneManager(const SceneManager&) = delete;
	SceneManager& operator=(const SceneManager&) = delete;

	struct LoadedScene
	{
		std::unique_ptr<PhysicsSceneContext> physicsContext;
		std::unique_ptr<Scene> scene;
	};

	bool RequestLoadScene(SceneFactory sceneFactory);
	void BeginPendingLoad();
	bool StartLoadThread(SceneFactory sceneFactory);
	void UpdateLoadProgress();
	void ApplyLoadedScene();
	void JoinLoadThread();

	inline static thread_local Scene* contextScene = nullptr;
	inline static thread_local Stage* contextStage = nullptr;

	std::unique_ptr<Scene> currentScene;

	SceneFactory pendingSceneFactory;
	std::atomic_bool loadRequested = false;

	std::thread loadThread;
	std::atomic_bool loading = false;
	std::atomic_bool loadFinished = false;

	float loadProgress = 0.0f;

	mutable std::mutex loadMutex;
	std::unique_ptr<LoadedScene> loadedScene;
	std::exception_ptr loadException;
	std::string lastLoadError;
};
