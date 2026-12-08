#pragma once

#include "Stage.h"

class StageTitle : public Stage
{
  public:
	void OnAwake() override;

	bool ShouldLoadStageProp(const std::string& path) const override;
};
