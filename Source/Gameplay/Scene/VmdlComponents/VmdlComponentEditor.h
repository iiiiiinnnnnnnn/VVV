#pragma once

#include <format>

#include "Resource/VMDLModel.h"

class VmdlEditorScene;

namespace VmdlComponentEditor
{
inline constexpr float ItemWidth = 240.0f;
std::string MakeMeshLabel(const VMDLModel& model, int meshIndex);

template <typename T> int Count(const T& values)
{
	return static_cast<int>(values.size());
}
template <typename T, size_t Size> constexpr int Count(const T (&)[Size])
{
	return static_cast<int>(Size);
}
bool DrawTransform(VMDLModel& model, VMDLModel::VmdlComponentTransform& transform);
void DrawDistanceMode(bool& attenuate);
} // namespace VmdlComponentEditor

namespace VmdlRigidBodyEditor
{
bool DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
}

namespace VmdlColliderEditor
{
bool DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
}

namespace VmdlSpringEditor
{
bool DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
}

namespace VmdlSpringColliderEditor
{
bool DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
}

namespace VmdlTrailEditor
{
bool DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
}

namespace VmdlParticleEditor
{
bool DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
}

namespace VmdlSoundSourceEditor
{
bool DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
}

namespace VmdlPointLightEditor
{
bool DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
}

namespace VmdlCameraShakeEditor
{
bool DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
}

namespace VmdlRadialBlurEditor
{
bool DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
}
