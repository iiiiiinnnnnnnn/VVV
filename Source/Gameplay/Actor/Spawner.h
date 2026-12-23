#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"
#include "Core/Object/Transform.h"

class Actor;

class Spawner : public Component
{
  public:
	using Factory = std::function<std::shared_ptr<Actor>(const Transform&)>;

	Spawner(Object* owner, std::string entityName = {});
	~Spawner() override;

	// 召喚
	Actor* Summon();
	Actor* Summon(const Transform& transform);
	void ClearSummonedActors();

	// 召喚位置
	GETTER(summonTransform)

	// 生成処理
	GETTER(factory)

	// 生成対象
	GETTER(entityName)
	GETTER(spawnTag)
	bool EqualSpawnTag(const std::string& tag) const
	{
		return tag == spawnTag;
	}

	void DrawGUI() override;
	const char* GetDebugName() const override
	{
		return ICON_FA_MAP_MARKED_ALT " 出現管理";
	}

  private:
	// 召喚設定
	const std::string entityName;
	std::string spawnTag;
	Factory factory = {};
	Transform summonTransform = {};

	// 生成状態
	std::vector<std::weak_ptr<Actor>> summonedActors;

  public:
	SETTER(summonTransform)
	SETTER(spawnTag)
	SETTER_VALUE(factory, std::move(value))
};
