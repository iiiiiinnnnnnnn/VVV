#pragma once

#include "Application/Time/Clock.h"
#include "Rendering/Lighting/LightManager.h"
#include "EditorScene.h"
#include "VmdlComponents/VmdlComponentEditor.h"

class Camera;
class VMDLModel;
class Object;
class Actor;
class Animator;
class Rigidbody;
class MeshCollider;
class RenderTarget;
class DepthTarget;
class TrailRenderComponent;
class VMDLParticleEmitterComponent;
class SpringBone;
class SpringBoneCollider;
class SpringBoneCollider;
class MeshCache;

class VmdlEditorScene : public EditorScene
{
  public:
	VmdlEditorScene();
	VmdlEditorScene(std::filesystem::path filepath);
	~VmdlEditorScene() override;

  protected:
	SerialDocument* PrepareSerialDocument() override;
	void OnSerialDocumentChanged() override;
	void OnInit() override;
	void OnUninit() override;
	void OnUpdate() override;
	void ToggleDebugDisplay() override;
	void OnDrawGUI() override;
	bool OnRequestExit() override;

  private:
	friend bool VmdlRigidBodyEditor::DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
	friend bool VmdlColliderEditor::DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
	friend bool VmdlSpringEditor::DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
	friend bool VmdlSpringColliderEditor::DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
	friend bool VmdlTrailEditor::DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
	friend bool VmdlParticleEditor::DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
	friend bool VmdlSoundSourceEditor::DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
	friend bool VmdlPointLightEditor::DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
	friend bool VmdlCameraShakeEditor::DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);
	friend bool VmdlRadialBlurEditor::DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent);

	void HandleShortcuts();

	std::filesystem::path initialModelPath;

	enum class AttachedComponentType
	{
		None,
		RigidBody,
		Collider,
		Spring,
		SpringCollider,
		Trail,
		Particle,
		SoundSource,
		PointLight,
		CameraShake,
		RadialBlur,
	};

	// 画面描画
	void RenderPreview();
	void ResizePreviewTargets();
	Vector3 GetPreviewCameraOffset() const;
	void RotatePreviewCamera(float yawDelta, float pitchDelta, bool orbitModel);
	void DrawMenuBar();
	void DrawHierarchy();
	void DrawNodeTree(int nodeIndex);
	void DrawHierarchyComponent(
		int nodeIndex, AttachedComponentType type, int componentIndex, const char* label, const std::string& name);
	void ReparentAttachedComponents();

	// 階層選択と一括操作
	void SelectNode(int nodeIndex, bool toggleSelection);
	bool IsNodeSelected(int nodeIndex) const;
	// メッシュを単独選択またはCtrlによる複数選択へ反映する
	void SelectMesh(int meshIndex, bool toggleSelection);
	// 指定メッシュが複数選択に含まれているかを返す
	bool IsMeshSelected(int meshIndex) const;
	void AddAttachedComponentToSelectedNodes(AttachedComponentType type);
	void DuplicateSelectedAttachedComponent();
	void DeleteAttachedComponent(AttachedComponentType type, int index);
	void DeleteSelection();
	std::string MakeUniqueAttachedComponentName(AttachedComponentType type, const std::string& baseName) const;
	void DrawPreviewToolbar();
	void DrawViewport(const ImVec2& inputMin, const ImVec2& inputMax);
	void DrawProperty();
	void DrawTimeline();
	void DrawIkSettings();
	enum class IkGizmoTarget
	{
		None,
		Pole,
		RayStart,
		RaySync
	};
	bool DrawIkVector3(const char* label, Vector3& value, float speed, int legIndex, IkGizmoTarget target);
	void DrawMorphEditor();
	void DrawMaterialEditor();
	void DrawMaterialAnimationKeys();
	bool DrawSoundPathSelector(const char* label, std::string& soundPath);
	std::string SoundPathLabel(const std::string& soundPath) const;
	bool DrawEffectSelector(const char* label, std::string& effectName);
	std::string EffectLabel(const std::string& effectName) const;
	void DrawAttachedData(int nodeIndex);
	void DrawSelectedComponents();
	void DrawBatchComponentProperties();
	int GetComponentNodeIndex(int componentIndex) const;
	void DrawNodeContextMenu(int nodeIndex);
	const char* GetAnimationNameError(const std::string& name) const;
	void RenameSelectedAnimation(const std::string& name);
	void DrawAnimationCurves();
	void DrawAnimationEventEditor();

	// 階層検索
	bool MatchesHierarchySearch(const std::string& text) const;
	bool ComponentMatchesHierarchySearch(const char* typeNames, const std::string& name) const;
	bool NodeMatchesHierarchySearch(int nodeIndex) const;

	// レイアウト設定
	void LoadLayoutSettings();
	void SaveLayoutSettings();

	// プレビュー制御
	void ApplyAnimationPreview();
	void StartUnifiedPreview();
	void StopUnifiedPreview(bool rewind);
	void StartPresentationPreview();
	void PlayPresentationPreviewEvents(int animationIndex, float beginTime, float endTime);
	void PlaySoundSourcePreview(int sourceIndex);
	void PlayAnimationSoundPreview(int animationIndex, float beginTime, float endTime);
	bool ApplyFootIkPreview();
	void RebuildFootIkPreview();
	void LoadFootIkTestStage();
	void UpdateFootIkTestStage();
	void ResetAnimationControlPreview();
	void RebuildSpringPreview();
	bool UpdateSpringPreview();
	void RebuildTrailPreview();
	void UpdateTrailPreview(const RenderContext& rc);
	void RebuildParticlePreview();
	void UpdateParticlePreview(const RenderContext& rc);
	void UpdatePointLightPreview();
	void UpdateExternalMeshPreview();
	void MarkDirty();
	void UpdateModelFraming();
	std::string MakeUniqueMorphName(const std::string& baseName) const;
	static std::string MakeNodeLabel(int nodeIndex, const std::string& nodeName);

	// ファイル操作
	void OpenVmdl();
	void ImportGlb();
	void ReplaceGlbCache();
	void AppendAnimationGlb();
	// 選択メッシュをVMSHへ分離する
	void SeparateMeshToCache(int meshIndex);
	void SeparateMorphMeshes(int morphIndex);
	std::filesystem::path MakeMeshCachePath(int meshIndex, const std::string& morphName = {}) const;
	void RestoreExternalMesh(int meshIndex);
	bool ResolveExternalMeshPath(int meshIndex, std::filesystem::path& resolvedPath);
	void ResolveMissingExternalMeshes();
	void SaveVmdl();
	void SaveVmdlAs();
	void ExportGlb();
	void ResetLightingEnvironment();
	void ApplyVstgLighting();
	void LoadModel(const std::filesystem::path& filepath, const std::filesystem::path& importDestination = {});

	// 編集対象
	std::shared_ptr<VMDLModel> model;
	std::unordered_map<int, std::shared_ptr<MeshCache>> externalMeshPreviewCaches;
	std::filesystem::path documentPath;
	std::filesystem::path recentModelPath;
	std::unique_ptr<RenderTarget> previewLuminance, previewBloomWork, previewSsao;
	std::unique_ptr<RenderTarget> previewPostA, previewPostB;
	std::unique_ptr<DepthTarget> previewDepthTarget;
	std::unique_ptr<RenderTarget> previewSceneTarget;
	std::unique_ptr<RenderTarget> previewTarget;
	std::unique_ptr<Object> cameraOwner;
	Camera* editorCamera = nullptr;
	LightManager editorLights;
	bool usesCustomLighting = false;
	std::vector<std::shared_ptr<PointLight>> editorPointLights;

	// 選択状態
	int selectedNode = -1;
	std::vector<int> selectedNodes;
	int selectedMesh = -1;
	std::vector<int> selectedMeshes;
	AttachedComponentType selectedComponentType = AttachedComponentType::None;
	int selectedComponentIndex = -1;
	std::vector<int> selectedComponentIndices;
	bool focusSelectedComponent = false;
	AttachedComponentType pendingComponentParentType = AttachedComponentType::None;
	std::vector<int> pendingComponentParentIndices;
	int pendingComponentParentNode = -1;

	// 階層検索
	std::string hierarchySearch;
	std::string hierarchySearchUpper;

	// アニメーション選択
	int selectedAnimation = -1;
	std::string newAnimationName;
	float animationTime = 0.0f;
	float playbackSpeed = 1.0f;

	// カメラ状態
	float cameraYaw = 0.55f;
	float cameraPitch = 0.35f;
	float cameraDistance = 5.0f;
	float targetCameraDistance = 5.0f;
	float previewCameraMoveSpeed = 10.0f;
	Vector3 cameraFocusOffset = Vector3::Zero;
	Vector3 cameraOrbitPivot = Vector3(0.0f, 1.0f, 0.0f);
	Vector3 previewCameraEye = Vector3::Zero;
	Vector3 previewCameraFocus = Vector3::Zero;
	bool previewCameraViewInitialized = false;
	bool cameraReturningToFront = false;
	int gizmoOperation = 120;
	bool showSelectionGizmo = true;
	IkGizmoTarget ikGizmoTarget = IkGizmoTarget::None;
	int ikGizmoLeg = -1;
	bool viewportRotationDragging = false;
	bool viewportOrbitDragging = false;
	int selectedMorph = -1;
	int selectedMaterial = -1;
	int selectedColliderEventTarget = 0;
	int selectedTrailEventTarget = 0;
	int selectedParticleEventTarget = 0;
	int selectedMorphEventTarget = 0;
	bool restoreWindowPending = true;
	bool savedWindowPlacementValid = false;
	bool savedWindowMaximized = true;
	int savedWindowX = 100;
	int savedWindowY = 100;
	int savedWindowWidth = 1280;
	int savedWindowHeight = 720;
	Vector3 editorLightDirection = Vector3(-0.7f, -0.6f, 0.0f);

	// 編集状態
	bool dirty = false;
	bool unifiedPreviewActive = false;
	bool animationPlaying = false;
	bool animationSoundPreviewStarting = true;
	bool particlePreviewPlayPending = false;
	int manualParticlePreviewIndex = -1;
	Countdown cameraShakePreviewTimer{0.0f};
	float cameraShakePreviewDuration = 0.0f;
	float cameraShakePreviewIntensity = 0.0f;
	Countdown radialBlurPreviewTimer{0.0f};
	float radialBlurPreviewDuration = 0.0f;
	float radialBlurPreviewPower = 0.0f;
	float radialBlurPreviewAttackRate = 0.15f;
	bool animationLoop = true;
	bool draggingAnimationKey = false;
	bool scrubbingAnimationTime = false;
	bool paintingFootWeight = false;
	int paintingFootWeightIndex = -1;
	int paintingFootWeightLastSample = -1;
	bool positionTrackExpanded = true;
	bool rotationTrackExpanded = true;
	bool scaleTrackExpanded = true;
	int timelineEventContextKind = -1;
	int timelineEventContextTarget = -1;
	int timelineEventContextKey = -1;
	float timelineEventContextTime = 0.0f;
	struct TimelineKeyId
	{
		int kind = -1;
		int track = -1;
		int index = -1;
		bool operator==(const TimelineKeyId&) const = default;
	};
	std::vector<TimelineKeyId> timelineSelectedKeys;
	std::vector<float> timelineDragStartTimes;
	int timelineSelectionAnimation = -1;
	int timelineSelectionNode = -1;
	int timelineSelectionMesh = -1;
	bool timelineBoxSelecting = false;
	bool timelineBoxRemoving = false;
	bool timelineKeysDragging = false;
	Vector2 timelineDragStart = Vector2::Zero;
	TimelineKeyId timelineDetailKey;
	int timelineAddKind = -1;
	int timelineAddTarget = -1;
	float timelineAddTime = 0.0f;
	int selectedKeyTrack = -1;
	int selectedKeyIndex = -1;
	int draggingNumericTrack = -1;
	int draggingNumericComponent = -1;

	// 表示設定
	Color solidColor = Color(0.72f, 0.72f, 0.75f, 1.0f);
	bool showMesh = true;
	bool showDebugOverlays = true;
	bool showCollider = true;
	bool showSoundRange = false;
	bool showPointLight = true;
	bool showSpring = false;
	bool showSpringCollider = false;
	bool showTrail = true;
	bool showParticle = true;
	bool showBones = false;
	bool showIkPole = false;
	bool showSetScaleWindow = false;
	float setScaleValue = 1.0f;
	bool exiting = false;
	std::vector<uint8_t> previewColliderActive;
	std::vector<uint8_t> previewTrailActive;
	std::vector<uint8_t> previewParticleActive;

	// Springプレビュー
	std::unique_ptr<Object> springPreviewOwner;
	std::vector<SpringBone*> springPreviewComponents;
	std::vector<SpringBoneCollider*> springColliderPreviewComponents;
	std::vector<SpringBoneCollider*> springPreviewColliders;
	std::string springPreviewSignature;
	int springPreviewAnimation = -1;
	float springPreviewAnimationTime = 0.0f;

	// トレイルプレビュー
	std::unique_ptr<Object> trailPreviewOwner;
	std::vector<TrailRenderComponent*> trailPreviewComponents;
	std::string trailPreviewSignature;
	int trailPreviewAnimation = -1;
	float trailPreviewAnimationTime = 0.0f;

	// パーティクルプレビュー
	std::unique_ptr<Object> particlePreviewOwner;
	std::vector<VMDLParticleEmitterComponent*> particlePreviewComponents;
	int particlePreviewAnimation = -1;
	float particlePreviewAnimationTime = 0.0f;

	// Foot IKプレビュー
	std::shared_ptr<VMDLModel> footIkTestStageModel;
	std::unique_ptr<Actor> footIkTestStageActor;
	Rigidbody* footIkTestStageRigidbody = nullptr;
	MeshCollider* footIkTestStageCollider = nullptr;
	std::unique_ptr<Actor> footIkPreviewOwner;
	Animator* footIkPreviewAnimator = nullptr;
	std::string footIkPreviewSignature;
	Vector3 footIkTestStagePosition = Vector3::Zero;
	Vector3 footIkTestStageRotation = Vector3::Zero;
	float footIkTestStageSize = 1.0f;
	bool previewStageSelected = false;
	bool showFootIkTestStage = true;
	bool showFootIkDebug = true;
};
