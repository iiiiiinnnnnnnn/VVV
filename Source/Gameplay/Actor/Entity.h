#pragma once

#include "Core/Foundation/Property.h"

#include "Application/Time/Clock.h"
#include "Gameplay/Stage/Stage.h"
#include "Actor.h"

class PhysicsComponent;

struct DamageData
{
	float damage = 0.0f;
	float knockBackPower = 0.0f;
	bool isForceDamage = false;
	bool specialAttack = false;

	PhysicsComponent* attackerCollider = nullptr;
	PhysicsComponent* targetCollider = nullptr;

	std::optional<Vector3> hitPosition;
	std::optional<Vector3> hitNormal;
};

class Entity : public Actor
{
public:
	Entity(std::string name = "", std::string tag = "", bool active = true, const Transform& transform = {},
		float life = 100.0f, float maxLife = 100.0f)
		: Actor(name, tag, active, transform), life(life), maxLife(maxLife)
	{
	}

	virtual void OnUpdate() override;
	virtual void OnHeal(float amount) {};

	virtual void TakeDamage(const DamageData& damageData);
	void Heal(float amount);

	virtual bool IsDead() const
	{
		return life <= 0.0f;
	}

	GETTER(life)
	GETTER(maxLife)

		void SetMaxLifeAndLife(float value)
	{
		Set_maxLife(value);
		Set_life(value);
	}

	GETTER(knockBackVelocity)
		void AddKnockBack(const Vector3& velocity)
	{
		knockBackVelocity += velocity;
	}

private:
	struct Cooldowns
	{
		float DamageCooldownDuration = 0.05f;
		Countdown damageCooldown{ 0.0f };

		void Update();
	} cooldowns;

public:
	GETTER_MUTABLE(cooldowns)

protected:

	virtual void DeathOfFall();

	virtual void OnDead(const DamageData& damageData)
	{
	}
	virtual void OnDamaged(const DamageData& damageData)
	{
	}

	Vector3 knockBackVelocity = Vector3::Zero;

	float life = 100.0f;
	float maxLife = 100.0f;
	float deathOfFallHeight = -50.0f;

public:
	SETTER(maxLife)
	SETTER_VALUE(life, std::clamp(value, 0.0f, maxLife))

private:
	// インスペクタ
	ImGui::bynder_text lifeText{this, "キャラクターの状態/ライフ", [this] { return std::format("{:.1f} / {:.1f}", life, maxLife); }};
	ImGui::bynder_text damageCooldownText{this, "キャラクターの状態/ダメージクールダウン", [this] { return static_cast<float>(cooldowns.damageCooldown.Get_remaining()); }, ImGui::FlagType::seconds};
	ImGui::bynder_text deadText{this, "キャラクターの状態/死亡", [this] { return IsDead(); }};
};
