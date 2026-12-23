#pragma once

#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include "Core/Foundation/Property.h"

#include "Core/Object/Object.h"
#include "Core/Object/Transform.h"

class PhysicsComponent;
class ActorHitstopComponent;

class Actor : public Object, public std::enable_shared_from_this<Actor>
{
  public:
	Actor(std::string name = "", std::string tag = "", bool active = true, const Transform& transform = {});
	~Actor() override;

	static void Register(std::shared_ptr<Actor> object);

	template <typename T = Actor, typename... Args> static std::shared_ptr<T> Create(Args&&... args)
	{
		static_assert(std::is_base_of_v<Actor, T>, "TはActorを継承してください");

		auto object = std::make_shared<T>(std::forward<Args>(args)...);
		Register(object);

		return object;
	}

	template <typename T = Actor> static T* Find()
	{
		static_assert(std::is_base_of_v<Actor, T>, "TはActorを継承してください");

		for (Actor* actor : GetSearchTargets())
			if (auto* result = dynamic_cast<T*>(actor)) return result;

		return nullptr;
	}

	template <typename T = Actor> static std::vector<T*> FindAll()
	{
		static_assert(std::is_base_of_v<Actor, T>, "TはActorを継承してください");

		if constexpr (std::is_same_v<T, Actor>) return GetSearchTargets();
		else
		{
			std::vector<T*> result;
			for (Actor* actor : GetSearchTargets())
				if (auto* typed = dynamic_cast<T*>(actor)) result.push_back(typed);

			return result;
		}
	}

	static Actor* FindByTag(const std::string& tag);
	static std::vector<Actor*> FindAllByTag(const std::string& tag);
	static Actor* FindByName(const std::string& name);
	static std::vector<Actor*> FindAllByName(const std::string& name);
	static bool IsRegistered(const Actor* actor);

	void Awake() override;
	void Uninit();
	void Destroy(float delay = 0.0f) override;

	void Update() override;
	void DrawGUI() override;
	void DrawGUI(bool selected);

	Transform* Get_transform()
	{
		return &transform;
	}
	const Transform* Get_transform() const
	{
		return &transform;
	}

	virtual void OnCollisionEnter(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
	{
	}
	virtual void OnCollisionStay(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
	{
	}
	virtual void OnCollisionExit(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
	{
	}
	virtual void OnTriggerEnter(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
	{
	}
	virtual void OnTriggerStay(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
	{
	}
	virtual void OnTriggerExit(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
	{
	}

	float GetDistanceTo(Actor* other) const
	{
		return Vector3::Distance(transform.position, other->transform.position);
	}

	GETTER(spawnTag)
	Transform transform;

  protected:
	virtual void OnUninit()
	{
	}

  private:
	ActorHitstopComponent* hitstop = nullptr;
	std::string spawnTag;

	bool hitstopThisFrame = false;
	bool initialized = false;
	bool uninitialized = false;

	bool IsUpdateSuspended() const override;

  public:
	SETTER(spawnTag)

  private:
	static std::vector<Actor*> GetSearchTargets();
};
