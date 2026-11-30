#pragma once
#include <functional>
#include <imgui.h>
#include <imgui_stdlib.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

#include <imgui_node_editor.h>

#include "Resource/VMDLModel.h"
#include "Core/Object/Component.h"

#define ANIM(name) model->GetAnimationIndex(name)

class Actor;

class Animator : public Component
{
public:

    Animator(Object* owner, std::shared_ptr<VMDLModel> model, bool unscaledTime = false);
    ~Animator() override;
    void Update() override;
    void DrawGUI() override;
	const char* GetDebugName() const override { return ICON_FA_FILM " アニメーター"; }
    int GetUpdateOrder() const override { return 100; }
    void _print() const;

    // =========================================================
    // =========================================================
    using ParamValue = std::variant<float, int, bool>;

    enum class ConditionMode
    {
        Greater, Less, Equals, NotEquals,
        IsTrue, IsFalse, Trigger,
    };

    enum class BlendMode
    {
        Override,
        Additive,
    };

    struct Condition
    {
        std::string   paramName;
        ConditionMode mode = ConditionMode::IsTrue;
        ParamValue    threshold = 0.0f;
    };

    struct Transition
    {
        int                    toStateIndex = -1;
        std::vector<Condition> conditions;
        std::vector<int>       excludedFromStateIndices;
        float                  exitTime = 1.0f;
        float                  transitionDuration = 0.1f;
        bool                   hasExitTime = false;
        bool                   isAny = true;
        float                  sourceProgressMin = 0.0f;
        float                  sourceProgressMax = 1.0f;
        int                    priority = 0;
        bool                   canInterrupt = false;
    };

    struct State
    {
        struct Callback
        {
            std::string label;
            float enterTimePer;
            float exitTimePer;
            std::function<void(const State& state)> onEnter;
            std::function<void(const State& state)> onExit;
            bool entering = false;
            bool useSeconds = false;
            std::function<void(const State& state)> onStay;
        };

        std::string             name;
        int                     animationIndex = -1;
        float                   speed = 1.0f;
        bool                    loop = true;
        // Normalized positions in the original clip, also used by transitions and callbacks.
        float                   playbackStart = 0.0f;
        float                   playbackEnd = 1.0f;
        bool                    blockAnyStateTransitions = false;
        bool                    hasEditorPosition = false;
        float                   editorPosX = 0.0f;
        float                   editorPosY = 0.0f;
        std::vector<Transition> transitions;
        std::vector<Callback> callbacks;
        void AddCallback(const std::string& label, float enterPer, float exitPer)
        {
            callbacks.push_back({label, enterPer, exitPer});
        }
    };

    struct AvatarMask
    {
        std::vector<int> nodes;
        bool Contains(int nodeIndex) const
        {
            if (nodes.empty()) return true;
            for (int n : nodes) if (n == nodeIndex) return true;
            return false;
        }
    };

    struct AnimatorLayer
    {
        std::string  name;
        float        weight = 1.0f;
        BlendMode    blendMode = BlendMode::Override;
        AvatarMask   mask;

        std::vector<State> states;
        int   defaultStateIndex = 0;
        int   currentStateIndex = -1;
        int   nextStateIndex = -1;
        float currentTime = 0.0f;
        float nextTime = 0.0f;
        float blendTime = 0.0f;
        float blendDuration = 0.0f;
        bool  isTransitioning = false;

        std::vector<Transition> anyStateTransitions;
        bool  hasAnyStateEditorPosition = false;
        float anyStateEditorPosX = 0.0f;
        float anyStateEditorPosY = 0.0f;

        State* GetState(const std::string& name)
        {
            for (auto& s : states)
                if (s.name == name) return &s;
            return nullptr;
        }
    };

    void OpenEditor();

    int GetLayerCount() const { return (int)layers.size(); }

    const std::unordered_map<std::string, ParamValue>& GetParameters() const { return parameters; }
    const std::unordered_map<std::string, bool>&       GetTriggers()   const { return triggers; }
    std::unordered_map<std::string, ParamValue>& GetParameters_Mutable() { return parameters; }
    std::unordered_map<std::string, bool>&       GetTriggers_Mutable()   { return triggers; }

    std::shared_ptr<VMDLModel> GetModel() const { return model; }

    float GetStateLength(const State& state) const;
    float GetStateStartTime(const State& state) const;
    float GetStateEndTime(const State& state) const;
    std::string GetStateAnimationName(const State& state) const;

    // =========================================================
    // =========================================================
    int  AddLayer(const std::string& name,
                  BlendMode blendMode = BlendMode::Override,
                  float weight = 1.0f,
                  AvatarMask mask = {});

    void SetLayerWeight(int layerIndex, float weight);
    void SetLayerMask(int layerIndex, AvatarMask mask);
    AnimatorLayer& GetLayer(int layerIndex) { return layers[layerIndex]; }
    const AnimatorLayer& GetLayer(int layerIndex) const { return layers[layerIndex]; }
    void RemoveLayer(int layerIndex);
    void SwapLayers(int a, int b);
    void DuplicateLayer(int layerIndex);

    // =========================================================
    // =========================================================
    int  AddState(int layerIndex, const std::string& name,
                  int animationIndex, bool loop = true, float speed = 1.0f);

    int  AddTransition(int layerIndex, int fromState, int toState,
                       float transitionDuration = 0.1f,
                       bool hasExitTime = false, float exitTime = 1.0f,
                       int priority = 0, bool canInterrupt = false);

    void AddCondition(int layerIndex, int fromState, int transitionIndex,
                      const std::string& paramName, ConditionMode mode,
                      ParamValue threshold = 0.0f);

    void SetDefaultState(int layerIndex, int stateIndex);

    // =========================================================
    // =========================================================
    int  AddAnyStateTransition(int layerIndex, int toState,
                               float transitionDuration = 0.1f,
                               bool hasExitTime = false, float exitTime = 1.0f,
                               int priority = 0, bool canInterrupt = false);

    void AddAnyStateCondition(int layerIndex, int transitionIndex,
                              const std::string& paramName, ConditionMode mode,
                              ParamValue threshold = 0.0f);

    const std::vector<Transition>& GetAnyStateTransitions(int layerIndex) const
    {
        return layers[layerIndex].anyStateTransitions;
    }
    std::vector<Transition>& GetAnyStateTransitions_Mutable(int layerIndex)
    {
        return layers[layerIndex].anyStateTransitions;
    }

    bool HasState(const std::string& name, int layerIndex = 0) const;
    // 現在の状態、または遷移先が指定した名前かを判定する。
    bool IsStateActive(const std::string& name, int layerIndex = 0) const;
    const std::string& GetCurrentStateName(int layerIndex = 0) const;
    const std::string& GetNextStateName(int layerIndex = 0) const;
    bool IsTransitioning(int layerIndex = 0) const;
    int  GetCurrentStateIndex(int layerIndex = 0) const { return layers[layerIndex].currentStateIndex; }
    int  GetCurrentAnimationIndex(int layerIndex = 0) const;
    float GetCurrentAnimationTime(int layerIndex = 0) const;
    // 元アニメーション全体に対する現在の進行率。再生範囲の開始位置を0にはしない。
    float GetCurrentAnimationProgress(int layerIndex = 0) const;
    // 指定進行率までの残り秒数。ステートの再生終了位置と再生速度を考慮する。
    float GetCurrentAnimationRemainingTime(float endProgress = 1.0f, int layerIndex = 0) const;
    // 現在の遷移先（遷移中でなければ現在状態）のコールバック区間内で、終了までの残り秒数を返す。
    float GetCallbackRemainingTime(const std::string& label, int layerIndex = 0) const;
    // 名前に指定文字列を含む状態群を抜けるまでの残り秒数。無条件の終了遷移とブレンドを含む。
    float GetMatchingAnimationRemainingTime(const std::string& namePart, int layerIndex = 0) const;
    void SetCurrentAnimationTime(float time, int layerIndex = 0);
    void SetCurrentAnimationSpeed(float speed, int layerIndex = 0);
    // ステートに保存した速度を変更せず、実行時の再生倍率を設定する。
    void SetPlaybackSpeedScale(float scale);
    // 現在と遷移先の指定状態を指定秒で止める。解除時は停止中の速度を1に戻す。
    void SetStateTimeHold(const std::string& name, float time, bool enabled, int layerIndex = 0);
    bool GetAnimationControlState(int& animationIndex, float& time,
        int& nextAnimationIndex, float& nextTime, int layerIndex = 0) const;

    // =========================================================
    // =========================================================
    void AddFloat(const std::string& name, float defaultValue = 0.0f);
    void AddInt(const std::string& name, int defaultValue = 0);
    void AddBool(const std::string& name, bool defaultValue = false);
    void AddTrigger(const std::string& name);

    void SetFloat(const std::string& name, float value);
    void SetInt(const std::string& name, int value);
    void SetBool(const std::string& name, bool value);
    void SetTrigger(const std::string& name);
    void ResetTriggers();

    float GetFloat(const std::string& name) const { return parameters.find(name) != parameters.end() ? std::get<float>(parameters.at(name)) : 0.0f; }
    int   GetInt(const std::string& name)   const { return parameters.find(name) != parameters.end() ? std::get<int>(parameters.at(name)) : 0; }
    bool  GetBool(const std::string& name)  const { return parameters.find(name) != parameters.end() ? std::get<bool>(parameters.at(name)) : false; }

    // =========================================================
    // =========================================================
    void Play(int layerIndex, int animationIndex, bool loop = true);
    void Stop(int layerIndex);
    // 初期状態の設定を変更せず、指定状態へ即座に切り替えて先頭から再生する。
    bool PlayState(const std::string& name, int layerIndex = 0);

    // Resources/Animatorと拡張子は省略できる（例：Aracore）。
    bool Save(const std::string& path);
    void Load(const std::string& path);
    const std::string& GetLastPath() const { return m_lastPath; }

    void ClearAll()
    {
        layers.clear();
        parameters.clear();
        triggers.clear();
        nodePoses.clear();
        nextNodePoses.clear();
    }

    // 回転をActorへ渡さない場合はfalseにし、胴体の傾きをアニメーションに残す。
    void SetRootMotion(const std::string& rootNodeName, bool extractRotation = true);

    Vector3 GetRootMotionVec() const { return rootMotionVec; }
    Quaternion GetRootMotionRot() const { return rootMotionRot; }

    void BindCallbacks();
    void AddCallbackFunc(const std::string& label, std::function<void(const Animator::State&)> enter, std::function<void(const Animator::State&)> exit,
        std::function<void(const Animator::State&)> stay = {})
    {
        g_AnimCallbackRegistry[label] = {enter, exit, stay};
    }

private:
    bool Serialize(const std::string& path) const;
    void Deserialize(const std::string& path);
    friend class Scene;
    void OpenEditorWindow();
    void DrawEditor(bool* open);
    void DrawLayerEditor(AnimatorLayer& layer, int layerIndex);
    void DrawNodes(AnimatorLayer& layer, int layerIndex);
    void DrawLinks(AnimatorLayer& layer, int layerIndex);
    void HandleInteractions(AnimatorLayer& layer, int layerIndex);
    void DrawParameterPanel();
    void DrawLayerSettings(AnimatorLayer& layer, int layerIndex);
    void DrawStateDetail(AnimatorLayer& layer, int layerIndex);
    void DrawTransitionDetail(AnimatorLayer& layer);
    static ax::NodeEditor::PinId OutPin(int layerIndex, int stateIndex);
    static ax::NodeEditor::PinId InPin(int layerIndex, int stateIndex);
    static ax::NodeEditor::NodeId NodeId(int layerIndex, int stateIndex);
    static ax::NodeEditor::LinkId LinkId(int layerIndex, int fromState, int transitionIndex);
    static int DecodeOutPin(int layerIndex, ax::NodeEditor::PinId pin);
    static int DecodeInPin(int layerIndex, ax::NodeEditor::PinId pin);
    static void DecodeLinkId(ax::NodeEditor::LinkId id, int& layerIndex, int& fromState, int& transitionIndex);
    bool EvaluateCondition(const Condition& c) const;
    bool EvaluateTransition(const Transition& t) const;
    bool EvaluateTransition(const Transition& t, float normalizedTime) const;
	bool HasActiveTriggerCondition(const Transition& transition) const;
    void EvaluateCallbacks(State& state, float currentTime, float animLength);
    void UpdateLayer(AnimatorLayer& layer, std::vector<VMDLModel::NodePose>& finalPoses);
    void EvaluateStayCallbacks(AnimatorLayer& layer);
    void StartTransition(AnimatorLayer& layer, const Transition& transition);
    std::shared_ptr<VMDLModel> model;
    std::shared_ptr<VMDLModel> NowPreviewVMDLModel;
    std::weak_ptr<Actor> previewVmdlOwner;
    bool previewModelFromScene = false;
    void DrawPreviewModelSelector();
    const Animator* GetMonitoredAnimator() const;
    bool unscaledTime = false;
    float playbackSpeedScale = 1.0f;

    std::vector<AnimatorLayer> layers;

    std::unordered_map<std::string, ParamValue> parameters;
    std::unordered_map<std::string, bool>       triggers;

    std::vector<VMDLModel::NodePose> nodePoses;
    std::vector<VMDLModel::NodePose> nextNodePoses;

    std::string m_lastPath;
    ax::NodeEditor::EditorContext* editorContext = nullptr;
    bool editorOpen = false;
    int currentEditorLayer = 0;
    std::string currentAnimatorPath;
    static constexpr int ANY_STATE_INDEX = 999;
    struct SelectedTransition
    {
        int layerIndex = -1;
        int fromStateIndex = -1;
        int transIndex = -1;
    };
    SelectedTransition selectedTransition;
    struct SelectedState { int layerIndex = -1; int stateIndex = -1; };
    SelectedState selectedState;
    std::unordered_map<int, bool> editorPositionSet;
    ImVec2 editorContextMenuPosition = {0.0f, 0.0f};
    ImVec2 editorCanvasMousePosition = {0.0f, 0.0f};
    bool pendingNodePlacement = false;
    int pendingNodeStateIndex = -1;
    ImVec2 pendingNodePosition = {0.0f, 0.0f};
    ax::NodeEditor::NodeId deleteNodeId;
    ax::NodeEditor::LinkId deleteLinkId;
    bool suppressNodeEditorInteractions = false;
    float editorLeftPanelWidth = 400.0f;
    bool addLayerPopupOpen = false;
    std::string addLayerName = "新規レイヤー";
    std::vector<bool> maskSelection;
    int contextLayerIndex = -1;

    struct CallbackFunctions { std::function<void(const State&)> enter, exit, stay; };
    std::unordered_map<std::string, CallbackFunctions> g_AnimCallbackRegistry;

    // root motion

    bool useRootMotion = false;
    bool extractRootRotation = true;
    std::string rootNodeName = "";
    int rootNodeIndex = -1;
    VMDLModel::NodePose rootMotionBasePose;

    Vector3 rootMotionVec = Vector3::Zero;
    Quaternion rootMotionRot = Quaternion::Identity;

    VMDLModel::NodePose SampleNodePose(int animIndex, float time, int nodeIdx);
};
