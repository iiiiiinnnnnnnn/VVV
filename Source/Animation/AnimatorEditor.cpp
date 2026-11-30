// AnimatorEditor.cpp
#include "Animation/Animator.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <ImGuiToolKit/Drag.h>

#include <algorithm>
#include <filesystem>
#include <utility>

#include "Application/Tools/Dialog.h"
#include "Rendering/Core/Graphics.h"
#include "Gameplay/Scene/SceneManager.h"
#include "Gameplay/Actor/ActorManager.h"
#include "Rendering/Component/VMDLModelComponent.h"

#include <imgui_node_editor.h>

namespace ed = ax::NodeEditor;

const Animator* Animator::GetMonitoredAnimator() const
{
    const auto actor = previewVmdlOwner.lock();
    const auto* manager = ActorManager::GetActive();
    if (!actor || actor->IsPendingDestroy() || !manager || !manager->Contains(actor.get())) return nullptr;
    for (const auto* animator : actor->GetComponents<Animator>())
        if (animator->GetModel() == NowPreviewVMDLModel) return animator;
    return nullptr;
}

void Animator::DrawPreviewModelSelector()
{
    ActorManager* manager = ActorManager::GetActive();
    auto selectedOwner = previewVmdlOwner.lock();
    if (previewModelFromScene && (!selectedOwner || selectedOwner->IsPendingDestroy() ||
        !manager || !manager->Contains(selectedOwner.get())))
    {
        NowPreviewVMDLModel.reset();
        previewVmdlOwner.reset();
        selectedOwner.reset();
    }

    constexpr float comboWidth = 240.0f;
    ImGui::SameLine();
    const float available = ImGui::GetContentRegionAvail().x;
    const float width = std::max(1.0f, std::min(comboWidth, available * 0.5f));
    const float pathWidth = std::max(1.0f, available - width - ImGui::GetStyle().ItemSpacing.x);
    ImGui::BeginChild("AnimatorPath", ImVec2(pathWidth, ImGui::GetFrameHeight()), false,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::TextDisabled("%s", currentAnimatorPath.empty() ? "（未保存）" : currentAnimatorPath.c_str());
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", currentAnimatorPath.c_str());
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(width);
    const char* label = selectedOwner ? selectedOwner->GetName().c_str()
        : NowPreviewVMDLModel ? "選択中のVMDL" : "監視VMDLを選択";
    if (ImGui::BeginCombo("##PreviewVMDL", label))
    {
        if (ImGui::Selectable("（なし）", !NowPreviewVMDLModel))
        {
            NowPreviewVMDLModel.reset();
            previewVmdlOwner.reset();
            previewModelFromScene = false;
        }
        if (manager)
        {
            int modelIndex = 0;
            for (Actor* actor : manager->GetActors())
            {
                if (!actor || actor->IsPendingDestroy()) continue;
                for (auto* renderer : actor->GetComponents<VMDLModelComponent>())
                {
                    if (!renderer->GetModel()) continue;
                    ImGui::PushID(renderer);
                    const bool selected = selectedOwner.get() == actor &&
                        NowPreviewVMDLModel == renderer->GetSharedModel();
                    const std::string itemLabel = actor->GetName() + " [" + std::to_string(++modelIndex) + "]";
                    if (ImGui::Selectable(itemLabel.c_str(), selected))
                    {
                        NowPreviewVMDLModel = renderer->GetSharedModel();
                        previewVmdlOwner = actor->weak_from_this();
                        previewModelFromScene = true;
                        // 空の編集画面から選んだ場合は、対象の定義を開いて遷移グラフを表示する。
                        if (GetLastPath().empty() && parameters.empty() && triggers.empty() &&
                            std::all_of(layers.begin(), layers.end(), [](const AnimatorLayer& value) { return value.states.empty(); }))
                            if (const Animator* monitored = GetMonitoredAnimator())
                                if (Scene* scene = SceneManager::Instance().GetCurrentScene())
                                    scene->OpenAnimatorEditor(monitored->GetLastPath(), NowPreviewVMDLModel, actor->weak_from_this());
                    }
                    if (selected) ImGui::SetItemDefaultFocus();
                    ImGui::PopID();
                }
            }
        }
        ImGui::EndCombo();
    }
}

void Animator::DrawEditor(bool* pOpen)
    {
        if (!pOpen || !*pOpen) return;

        if (!GetLastPath().empty() && currentAnimatorPath.empty())
            currentAnimatorPath = GetLastPath();

        ImGui::SetNextWindowSize(ImVec2(1100, 700), ImGuiCond_FirstUseEver);

		if (!ImGui::Begin("アニメーター", pOpen,
            ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse))
        {
            ImGui::End();
            return;
        }

        // Toolbar
        if (ImGui::Button("開く"))
        {
			std::string path;
			if (Dialog::OpenFileName(path,
                "アニメーターファイル\0*.animator\0すべてのファイル\0*.*\0\0",
                "開く", "Resources/Animator",
                Game::Graphics::Instance().GetWindowHandle()) == DialogResult::OK)
            {
                if (Scene* scene = SceneManager::Instance().GetCurrentScene())
                    scene->OpenAnimatorEditor(path, NowPreviewVMDLModel);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("保存"))
        {
            if (currentAnimatorPath.empty())
            {
				std::string path;
				if (Dialog::SaveFileName(path,
                    "アニメーターファイル\0*.animator\0すべてのファイル\0*.*\0\0",
                    "保存", "animator", "Resources/Animator",
                    Game::Graphics::Instance().GetWindowHandle()) ==
                    DialogResult::OK)
                {
					currentAnimatorPath = path;
                    Save(currentAnimatorPath.c_str());
                }
            }
            else
            {
                Save(currentAnimatorPath.c_str());
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("名前を付けて保存"))
        {
			std::string path;
			const std::filesystem::path currentPath =
				currentAnimatorPath;
			const std::string currentFilename =
				currentPath.filename().string();
			path = currentFilename;
            const std::string initialDirectory =
                currentPath.has_parent_path()
                ? currentPath.parent_path().string()
                : std::string("Resources/Animator");
			if (Dialog::SaveFileName(path,
                "アニメーターファイル\0*.animator\0すべてのファイル\0*.*\0\0",
                "名前を付けて保存", "animator",
                initialDirectory.c_str(),
                Game::Graphics::Instance().GetWindowHandle()) ==
                DialogResult::OK)
            {
				currentAnimatorPath = path;
                Save(currentAnimatorPath.c_str());
            }
        }
        DrawPreviewModelSelector();
        ImGui::Separator();

        const int layerCount = (int)GetLayerCount();
        if (layerCount == 0)
        {
            ImGui::TextDisabled("レイヤーがありません。");
            if (ImGui::Button(ICON_FA_PLUS " レイヤーを追加"))
                AddLayer("基本レイヤー", Animator::BlendMode::Override, 1.0f, {});
            ImGui::End();
            return;
        }

        if (ImGui::BeginTabBar("レイヤー"))
        {
            for (int li = 0; li < layerCount; ++li)
            {
                Animator::AnimatorLayer& layer = GetLayer(li);
                const std::string tabLabel = layer.name + "##tab" + std::to_string(li);
                bool tabOpen = ImGui::BeginTabItem(tabLabel.c_str());
                if (tabOpen)
                {
                    currentEditorLayer = li;

                    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2, 1));
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.3f, 0.3f, 0.3f, 0.6f));

                    bool canLeft  = (li > 0);
                    bool canRight = (li < layerCount - 1);

                    if (!canLeft)  ImGui::BeginDisabled();
                    if (ImGui::ArrowButton("##LayerMoveLeft", ImGuiDir_Left))
                    {
                        SwapLayers(li, li - 1);
                        if (selectedTransition.layerIndex == li)       selectedTransition.layerIndex = li - 1;
                        else if (selectedTransition.layerIndex == li - 1) selectedTransition.layerIndex = li;
                        if (selectedState.layerIndex == li)       selectedState.layerIndex = li - 1;
                        else if (selectedState.layerIndex == li - 1) selectedState.layerIndex = li;
                    }
                    if (!canLeft)  ImGui::EndDisabled();

                    ImGui::SameLine();

                    if (!canRight) ImGui::BeginDisabled();
                    if (ImGui::ArrowButton("##LayerMoveRight", ImGuiDir_Right))
                    {
                        SwapLayers(li, li + 1);
                        if (selectedTransition.layerIndex == li)       selectedTransition.layerIndex = li + 1;
                        else if (selectedTransition.layerIndex == li + 1) selectedTransition.layerIndex = li;
                        if (selectedState.layerIndex == li)       selectedState.layerIndex = li + 1;
                        else if (selectedState.layerIndex == li + 1) selectedState.layerIndex = li;
                    }
                    if (!canRight) ImGui::EndDisabled();

                    ImGui::PopStyleColor();
                    ImGui::PopStyleVar();
                    ImGui::SameLine();
                    ImGui::TextDisabled("レイヤー %d（左ほど優先）", li);
                    ImGui::Separator();

                    DrawLayerEditor(layer, li);
                    ImGui::EndTabItem();
                }
            }

            if (ImGui::TabItemButton(ICON_FA_PLUS, ImGuiTabItemFlags_Trailing))
                AddLayer("新規レイヤー", Animator::BlendMode::Override, 1.0f, {});

            ImGui::EndTabBar();
        }

        ImGui::SetNextWindowSize(ImVec2(400, 500), ImGuiCond_Always);
        if (ImGui::BeginPopupModal("AddLayerModal", nullptr,
            ImGuiWindowFlags_NoResize))
        {
            ImGui::Text("レイヤー名:");
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputText("##layername", &addLayerName);

            ImGui::Spacing();
            ImGui::Text("ボーンマスク（未選択なら全ボーン）:");
            ImGui::Separator();

            const std::vector<VMDLModel::Node> emptyNodes;
            const auto& nodes = NowPreviewVMDLModel ? NowPreviewVMDLModel->GetNodes() : emptyNodes;
            ImGui::BeginChild("BoneList", ImVec2(0, 300), true);
            for (int ni = 0; ni < (int)nodes.size(); ++ni)
            {
                if (ni >= (int)maskSelection.size())
                    maskSelection.resize(ni + 1, false);
                ImGui::PushID(ni);
                bool bsel = maskSelection[ni];
                if (ImGui::Checkbox(nodes[ni].name.c_str(), &bsel))
                    maskSelection[ni] = bsel;
                ImGui::PopID();
            }
            ImGui::EndChild();

            ImGui::Spacing();
            if (ImGui::Button("追加", ImVec2(120, 0)))
            {
                Animator::AvatarMask mask;
                for (int ni = 0; ni < (int)maskSelection.size(); ++ni)
                    if (maskSelection[ni]) mask.nodes.push_back(ni);

                AddLayer(addLayerName,
                                   Animator::BlendMode::Override, 1.0f, mask);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("キャンセル", ImVec2(120, 0)))
                ImGui::CloseCurrentPopup();

            ImGui::EndPopup();
        }

        ImGui::End();
    }

ed::PinId Animator::OutPin(int li, int si)
    {
		// NodeEditorのIDは種類ごとに範囲を分離する。レイヤーと状態番号を埋め込み、
		// UIから返されたIDだけで元のデータ位置を逆算できるようにする。
        return ed::PinId(100000 + li * 10000 + si * 2 + 0);
    }
ed::PinId Animator::InPin(int li, int si)
    {
        return ed::PinId(100000 + li * 10000 + si * 2 + 1);
    }
ed::NodeId Animator::NodeId(int li, int si)
    {
        return ed::NodeId(1 + li * 1000 + si);  // 1-based
    }
ed::LinkId Animator::LinkId(int li, int from, int ti)
    {
        constexpr int LinkBase = 500000;
        constexpr int LinkLayerStride = 2000000;
        constexpr int LinkFromStride = 1000;

        return ed::LinkId(
            LinkBase +
            li * LinkLayerStride +
            from * LinkFromStride +
            ti);
    }

    // -------------------------------------------------------------------
    // -------------------------------------------------------------------
void Animator::DrawLayerEditor(Animator::AnimatorLayer& layer, int li)
    {
		auto& io = ImGui::GetIO();
        suppressNodeEditorInteractions = false;

        ImGui::BeginChild("LeftPanel", ImVec2(editorLeftPanelWidth, 0), true);

        ImGui::PushID(li);
        if (selectedTransition.layerIndex == li)
            DrawTransitionDetail(layer);
        else if (selectedState.layerIndex == li)
            DrawStateDetail(layer, li);
        else
        {
            DrawLayerSettings(layer, li);
            ImGui::Separator();
            DrawParameterPanel();
        }
        ImGui::PopID();

        ImGui::EndChild();

        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.3f, 0.3f, 0.3f, 0.5f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.5f, 0.5f, 0.5f, 0.8f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.6f, 0.6f, 0.6f, 1.0f));
        ImGui::Button("##splitter", ImVec2(4.0f, -1.0f));
        ImGui::PopStyleColor(3);
        if (ImGui::IsItemActive())
        {
			editorLeftPanelWidth += io.MouseDelta.x;
            editorLeftPanelWidth = std::clamp(editorLeftPanelWidth, 150.0f, 500.0f);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        ImGui::SameLine();

        ed::SetCurrentEditor(editorContext);
        ed::Begin("NodeEditor", ImVec2(0, 0));
        editorCanvasMousePosition = ImGui::GetMousePos();
        if (deleteNodeId)
        {
            ed::DeleteNode(deleteNodeId);
            deleteNodeId = ed::NodeId();
        }
        if (deleteLinkId)
        {
            ed::DeleteLink(deleteLinkId);
            deleteLinkId = ed::LinkId();
        }
        DrawNodes(layer, li);
        DrawLinks(layer, li);
        if (!suppressNodeEditorInteractions)
        {
            HandleInteractions(layer, li);
        }
        ed::End();
        ed::SetCurrentEditor(nullptr);
    }

    // -------------------------------------------------------------------
    // -------------------------------------------------------------------
void Animator::DrawNodes(Animator::AnimatorLayer& layer, int li)
    {
        const Animator* monitoredAnimator = GetMonitoredAnimator();
        const AnimatorLayer* monitoredLayer = nullptr;
        if (monitoredAnimator)
            for (const auto& candidate : monitoredAnimator->layers)
                if (candidate.name == layer.name)
                {
                    monitoredLayer = &candidate;
                    break;
                }
        const State* monitoredCurrent = monitoredLayer && monitoredLayer->currentStateIndex >= 0 &&
            monitoredLayer->currentStateIndex < static_cast<int>(monitoredLayer->states.size())
            ? &monitoredLayer->states[monitoredLayer->currentStateIndex] : nullptr;
        const State* monitoredNext = monitoredLayer && monitoredLayer->isTransitioning &&
            monitoredLayer->nextStateIndex >= 0 && monitoredLayer->nextStateIndex < static_cast<int>(monitoredLayer->states.size())
            ? &monitoredLayer->states[monitoredLayer->nextStateIndex] : nullptr;
        if (pendingNodePlacement && pendingNodeStateIndex >= 0 &&
            pendingNodeStateIndex < (int)layer.states.size())
        {
            ax::NodeEditor::NodeId nid = NodeId(li, pendingNodeStateIndex);
            editorPositionSet[(int)nid.Get()] = true;
            ed::SetNodePosition(nid, pendingNodePosition);
            layer.states[pendingNodeStateIndex].hasEditorPosition = true;
            layer.states[pendingNodeStateIndex].editorPosX = pendingNodePosition.x;
            layer.states[pendingNodeStateIndex].editorPosY = pendingNodePosition.y;
            pendingNodePlacement = false;
            pendingNodeStateIndex = -1;
        }

        {
            ax::NodeEditor::NodeId nid = NodeId(li, ANY_STATE_INDEX);
            int nidInt = (int)nid.Get();
            if (editorPositionSet.find(nidInt) == editorPositionSet.end())
            {
                editorPositionSet[nidInt] = true;
                if (layer.hasAnyStateEditorPosition)
                {
                    ax::NodeEditor::SetNodePosition(nid,
                                                    ImVec2(layer.anyStateEditorPosX, layer.anyStateEditorPosY));
                }
                else
                {
                    ax::NodeEditor::SetNodePosition(nid, ImVec2(60.0f, 100.0f));
                    layer.hasAnyStateEditorPosition = true;
                    layer.anyStateEditorPosX = 60.0f;
                    layer.anyStateEditorPosY = 100.0f;
                }
            }

            ax::NodeEditor::PushStyleColor(ax::NodeEditor::StyleColor_NodeBorder,
                                           ImVec4(0.8f, 0.4f, 0.1f, 1.0f));

            ax::NodeEditor::BeginNode(nid);
            ImGui::PushID(li * 10000 + ANY_STATE_INDEX);

            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.7f, 0.3f, 1.0f));
            ImGui::TextUnformatted("AnyState");
            ImGui::PopStyleColor();

            ax::NodeEditor::BeginPin(OutPin(li, ANY_STATE_INDEX), ax::NodeEditor::PinKind::Output);
            ImGui::PushID((int)OutPin(li, ANY_STATE_INDEX).Get());
            ImGui::TextUnformatted("A");
            ImGui::PopID();
            ax::NodeEditor::EndPin();

            ImGui::PopID();
            ax::NodeEditor::EndNode();

            ax::NodeEditor::PopStyleColor();

            if (ed::IsNodeSelected(nid) && !ImGui::IsMouseDragging(0))
            {
                selectedState = {};
                selectedTransition = {};
            }

            ImVec2 anyPos = ed::GetNodePosition(nid);
            layer.hasAnyStateEditorPosition = true;
            layer.anyStateEditorPosX = anyPos.x;
            layer.anyStateEditorPosY = anyPos.y;
        }

        for (int si = 0; si < (int)layer.states.size(); ++si)
        {
            Animator::State& state = layer.states[si];
            ax::NodeEditor::NodeId nid = NodeId(li, si);

            int nidInt = (int)nid.Get();
            if (editorPositionSet.find(nidInt) == editorPositionSet.end())
            {
                editorPositionSet[nidInt] = true;
                if (state.hasEditorPosition)
                {
                    ax::NodeEditor::SetNodePosition(nid, ImVec2(state.editorPosX, state.editorPosY));
                }
                else
                {
                    const ImVec2 defaultPos(200.0f + si * 180.0f, 100.0f + (si % 3) * 130.0f);
                    ax::NodeEditor::SetNodePosition(nid, defaultPos);
                    state.hasEditorPosition = true;
                    state.editorPosX = defaultPos.x;
                    state.editorPosY = defaultPos.y;
                }
            }

            const bool isCurrent = monitoredCurrent && monitoredCurrent->name == state.name;
            const bool isNext = monitoredNext && monitoredNext->name == state.name;

            if (isCurrent)
            {
                ed::PushStyleColor(ed::StyleColor_NodeBg, ImVec4(0.06f, 0.28f, 0.10f, 0.96f));
                ed::PushStyleColor(ed::StyleColor_NodeBorder, ImVec4(0.2f, 0.85f, 0.3f, 1.0f));
                ed::PushStyleVar(ed::StyleVar_NodeBorderWidth, 5.0f);
            }
            else if (isNext)
            {
                ed::PushStyleColor(ed::StyleColor_NodeBorder, ImVec4(0.9f, 0.7f, 0.1f, 1.0f));
            }

            ax::NodeEditor::BeginNode(nid);

            ImGui::PushID(li * 10000 + si);

            ImGui::TextUnformatted(state.name.c_str());
            if (isCurrent)
                ImGui::TextColored(ImVec4(0.25f, 1.0f, 0.35f, 1.0f), ">> 再生中 <<");

            const std::vector<VMDLModel::Animation> emptyAnimations;
            const auto& animations = NowPreviewVMDLModel ? NowPreviewVMDLModel->GetAnimations() : emptyAnimations;
            const std::string animationName = state.animationIndex >= 0 &&
                state.animationIndex < static_cast<int>(animations.size())
                ? animations[state.animationIndex].name : "（なし）";
            ImGui::TextDisabled("%s", animationName.c_str());

            if (isCurrent)
            {
                const float length = monitoredAnimator->GetStateLength(*monitoredCurrent);
                if (length > 0.0f)
                {
                    const float progress = std::clamp(
                        monitoredLayer->currentTime / length,
                        0.0f,
                        1.0f);
                    const std::string progressId =
                        "##pb" + std::to_string(li) + "_" + std::to_string(si);
                    ImGui::ProgressBar(
                        progress,
                        ImVec2(160.0f, 5.0f),
                        progressId.c_str());
                }
            }

            ax::NodeEditor::BeginPin(InPin(li, si), ax::NodeEditor::PinKind::Input);
            ImGui::PushID((int)InPin(li, si).Get());
            ImGui::TextUnformatted(">");
            ImGui::PopID();
            ax::NodeEditor::EndPin();

            ImGui::SameLine(140.0f);

            ax::NodeEditor::BeginPin(OutPin(li, si), ax::NodeEditor::PinKind::Output);
            ImGui::PushID((int)OutPin(li, si).Get());
            ImGui::TextUnformatted("o");
            ImGui::PopID();
            ax::NodeEditor::EndPin();

            ImGui::PopID();
            ax::NodeEditor::EndNode();

            if (isCurrent)
            {
                ed::PopStyleVar();
                ed::PopStyleColor(2);
            }
            else if (isNext)
            {
                ed::PopStyleColor();
            }

            if (ed::IsNodeSelected(nid) && !ImGui::IsMouseDragging(0))
            {
                selectedState = { li, si };
                selectedTransition = {};
            }

            ImVec2 pos = ed::GetNodePosition(nid);
            state.hasEditorPosition = true;
            state.editorPosX = pos.x;
            state.editorPosY = pos.y;
        }
    }

    // -------------------------------------------------------------------
    // -------------------------------------------------------------------
void Animator::DrawLinks(Animator::AnimatorLayer& layer, int li)
    {
        for (int si = 0; si < (int)layer.states.size(); ++si)
        {
            const Animator::State& state = layer.states[si];
            for (int ti = 0; ti < (int)state.transitions.size(); ++ti)
            {
                const Animator::Transition& tr = state.transitions[ti];
                if (tr.toStateIndex < 0 ||
                    tr.toStateIndex >= (int)layer.states.size()) continue;

                bool isSelected =
                    (selectedTransition.layerIndex == li &&
                     selectedTransition.fromStateIndex == si &&
                     selectedTransition.transIndex == ti);

                ImVec4 col = isSelected
                    ? ImVec4(1.0f, 0.8f, 0.0f, 1.0f)
                    : ImVec4(0.7f, 0.7f, 0.7f, 1.0f);

                ed::Link(LinkId(li, si, ti),
                         OutPin(li, si),
                         InPin(li, tr.toStateIndex),
                         col, 2.0f);
            }
        }

        for (int ti = 0; ti < (int)layer.anyStateTransitions.size(); ++ti)
        {
            const Animator::Transition& tr = layer.anyStateTransitions[ti];
            if (tr.toStateIndex < 0 ||
                tr.toStateIndex >= (int)layer.states.size()) continue;

            bool isSelected =
                (selectedTransition.layerIndex == li &&
                 selectedTransition.fromStateIndex == ANY_STATE_INDEX &&
                 selectedTransition.transIndex == ti);

            ImVec4 col = isSelected
                ? ImVec4(1.0f, 0.8f, 0.0f, 1.0f)
                : ImVec4(0.9f, 0.6f, 0.3f, 1.0f);

            ed::Link(LinkId(li, ANY_STATE_INDEX, ti),
                     OutPin(li, ANY_STATE_INDEX),
                     InPin(li, tr.toStateIndex),
                     col, 2.0f);
        }
    }

    // -------------------------------------------------------------------
    // -------------------------------------------------------------------
void Animator::HandleInteractions(Animator::AnimatorLayer& layer, int li)
    {
        if (ed::BeginCreate())
        {
			// 出力Pinと入力Pinから状態番号を復元し、同じ組み合わせの重複遷移は作らない。
			// AnyStateだけは通常状態と別配列へ格納する。
            ed::PinId startPin, endPin;
            if (ed::QueryNewLink(&startPin, &endPin))
            {
                if (startPin && endPin && startPin != endPin)
                {
                    int fromSi = DecodeOutPin(li, startPin);
                    int toSi = DecodeInPin(li, endPin);

                    if (fromSi >= 0 && toSi >= 0 && fromSi != toSi)
                    {
                        bool exists = false;
                        if (fromSi == ANY_STATE_INDEX)
                        {
                            for (const auto& t : layer.anyStateTransitions)
                                if (t.toStateIndex == toSi) { exists = true; break; }

                            if (!exists && ed::AcceptNewItem(ImVec4(0.2f, 0.8f, 0.2f, 1), 2.0f))
                            {
                                AddAnyStateTransition(li, toSi,
                                                                0.1f, false, 1.0f, 0, false);
                                selectedTransition = { li, ANY_STATE_INDEX,
                                    (int)layer.anyStateTransitions.size() - 1 };
                            }
                        }
                        else
                        {
                            for (const auto& t : layer.states[fromSi].transitions)
                                if (t.toStateIndex == toSi) { exists = true; break; }

                            if (!exists && ed::AcceptNewItem(ImVec4(0.2f, 0.8f, 0.2f, 1.0f), 2.0f))
                            {
                                AddTransition(li, fromSi, toSi,
                                                        0.1f, false, 1.0f, 0, false);
                                selectedTransition = { li, fromSi,
                                    (int)layer.states[fromSi].transitions.size() - 1 };
                            }
                        }
                    }
                    else
                    {
                        ed::RejectNewItem(ImVec4(1, 0, 0, 1), 2.0f);
                    }
                }
            }
        }
        ed::EndCreate();

        if (ed::BeginDelete())
        {
            ed::LinkId delLink;
            while (ed::QueryDeletedLink(&delLink))
            {
                if (ed::AcceptDeletedItem())
                {
                    int dli, dfrom, dti;
                    DecodeLinkId(delLink, dli, dfrom, dti);
                    if (dli == li)
                    {
                        if (dfrom == ANY_STATE_INDEX)
                        {
                            if (dti < (int)layer.anyStateTransitions.size())
                            {
                                layer.anyStateTransitions.erase(
                                    layer.anyStateTransitions.begin() + dti);
                                if (selectedTransition.layerIndex == li &&
                                    selectedTransition.fromStateIndex == dfrom &&
                                    selectedTransition.transIndex == dti)
                                    selectedTransition = {};
                            }
                        }
                        else if (dfrom < (int)layer.states.size() &&
                                 dti < (int)layer.states[dfrom].transitions.size())
                        {
                            layer.states[dfrom].transitions.erase(
                                layer.states[dfrom].transitions.begin() + dti);
                            if (selectedTransition.layerIndex == li &&
                                selectedTransition.fromStateIndex == dfrom &&
                                selectedTransition.transIndex == dti)
                                selectedTransition = {};
                        }
                    }
                }
            }

            ed::NodeId delNode;
            while (ed::QueryDeletedNode(&delNode))
            {
                if (ed::AcceptDeletedItem())
                {
                    int nv = (int)delNode.Get() - 1 - li * 1000;
                    if (nv >= 0 && nv < (int)layer.states.size())
                    {
						// 状態を消すと後続インデックスが一つずれるため、参照する全遷移と
						// currentStateIndexを同じ規則で補正する。
                        layer.states.erase(layer.states.begin() + nv);
                        const auto remapTransition = [nv](Animator::Transition& transition) {
                            if (transition.toStateIndex > nv) --transition.toStateIndex;
                            auto& excluded = transition.excludedFromStateIndices;
                            excluded.erase(std::remove(excluded.begin(), excluded.end(), nv), excluded.end());
                            for (int& index : excluded)
                                if (index > nv) --index;
                        };
                        for (auto& s : layer.states)
                        {
                            s.transitions.erase(
                                std::remove_if(s.transitions.begin(), s.transitions.end(),
                                [nv](const Animator::Transition& t) {
                                return t.toStateIndex == nv;
                            }),
                                s.transitions.end());
                            for (auto& t : s.transitions) remapTransition(t);
                        }
                        layer.anyStateTransitions.erase(
                            std::remove_if(layer.anyStateTransitions.begin(), layer.anyStateTransitions.end(),
                            [nv](const Animator::Transition& t) {
                            return t.toStateIndex == nv;
                        }),
                            layer.anyStateTransitions.end());
                        for (auto& t : layer.anyStateTransitions) remapTransition(t);

                        if (layer.currentStateIndex == nv) layer.currentStateIndex = 0;
                        else if (layer.currentStateIndex > nv) --layer.currentStateIndex;
                        editorPositionSet.clear();
                        selectedTransition = {};
                    }
                }
            }
        }
        ed::EndDelete();

        bool openContextMenu = false;
        ed::NodeId contextNodeId;

        if (ed::ShowBackgroundContextMenu())
        {
            openContextMenu = true;
            editorContextMenuPosition = editorCanvasMousePosition;
        }

        ed::Suspend();
        if (openContextMenu) ImGui::OpenPopup("BackgroundContextMenu");

        if (ImGui::BeginPopup("BackgroundContextMenu"))
        {
            if (ImGui::MenuItem(ICON_FA_PLUS " ステートを追加"))
            {
                pendingNodePlacement = true;
                pendingNodeStateIndex = AddState(li, "新規ステート", 0, true, 1.0f);
                pendingNodePosition = editorContextMenuPosition;
            }
            ImGui::EndPopup();
        }

        ed::Resume();

        if (ed::IsBackgroundClicked())
        {
            selectedTransition = {};
            selectedState = {};
        }

        ed::LinkId clickedLink = ed::GetDoubleClickedLink();
        if (clickedLink ||
            (ImGui::IsMouseClicked(0) &&
            ed::GetHoveredLink().Get() != 0 &&
            (clickedLink = ed::GetHoveredLink(), true)))
        {
            int dli, dfrom, dti;
            DecodeLinkId(clickedLink, dli, dfrom, dti);
            if (dli == li)
                selectedTransition = { li, dfrom, dti };
        }
    }

    // -------------------------------------------------------------------
    // -------------------------------------------------------------------
void Animator::DrawParameterPanel()
    {
        ImGui::TextColored(ImVec4(0.6f, 0.9f, 0.6f, 1.0f), "パラメーター");

        static std::string newParamName;
        static int  newParamType = 0; // 0=Float 1=Int 2=Bool 3=Trigger
        const char* typeLabels[] = { "Float", "Int", "Bool", "Trigger" };

        ImGui::SetNextItemWidth(130.0f);
        ImGui::InputText("##newname", &newParamName);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(100.0f);
        ImGui::Combo("##newtype", &newParamType, typeLabels, 4);
        ImGui::SameLine();
        if (ImGui::Button(ICON_FA_PLUS) && !newParamName.empty())
        {
            switch (newParamType)
            {
                case 0: AddFloat(newParamName);   break;
                case 1: AddInt(newParamName);     break;
                case 2: AddBool(newParamName);    break;
                case 3: AddTrigger(newParamName); break;
            }
            newParamName.clear();
        }

        ImGui::Separator();

        const auto& params   = GetParameters();
        const auto& triggers = GetTriggers();

        std::string toDelete;

        for (const auto& [name, val] : params)
        {
            ImGui::PushID(name.c_str());

            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.6f, 0.1f, 0.1f, 1.0f));
            if (ImGui::Button(ICON_FA_TIMES)) toDelete = name;
            ImGui::PopStyleColor();
            ImGui::SameLine();

            if (std::holds_alternative<float>(val))
            {
                float v = std::get<float>(val);
                ImGui::SetNextItemWidth(80.0f);
                if (ImGui::DragFloat("##v", &v, 0.01f))
                    SetFloat(name, v);
                ImGui::SameLine();
                ImGui::TextUnformatted(name.c_str());
            }
            else if (std::holds_alternative<int>(val))
            {
                int v = std::get<int>(val);
                ImGui::SetNextItemWidth(80.0f);
                if (ImGui::DragInt("##v", &v))
                    SetInt(name, v);
                ImGui::SameLine();
                ImGui::TextUnformatted(name.c_str());
            }
            else if (std::holds_alternative<bool>(val))
            {
                bool v = std::get<bool>(val);
                if (ImGui::Checkbox("##v", &v))
                    SetBool(name, v);
                ImGui::SameLine();
                ImGui::TextUnformatted(name.c_str());
            }
            ImGui::PopID();
        }

        if (!toDelete.empty())
            GetParameters_Mutable().erase(toDelete);

        std::string toDeleteTrigger;

        for (const auto& [name, fired] : triggers)
        {
            ImGui::PushID(("trigger_" + name).c_str());

            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.6f, 0.1f, 0.1f, 1.0f));
            if (ImGui::Button(ICON_FA_TIMES)) toDeleteTrigger = name;
            ImGui::PopStyleColor();
            ImGui::SameLine();

            ImGui::PushStyleColor(ImGuiCol_Button,
                                  fired ? ImVec4(0.8f, 0.3f, 0.1f, 1.0f)
                                  : ImVec4(0.3f, 0.3f, 0.3f, 1.0f));
            if (ImGui::Button(name.c_str(), ImVec2(160, 0)))
                SetTrigger(name);
            ImGui::PopStyleColor();

            ImGui::PopID();
        }

        if (!toDeleteTrigger.empty())
            GetTriggers_Mutable().erase(toDeleteTrigger);
    }

    // -------------------------------------------------------------------
    // -------------------------------------------------------------------
void Animator::DrawLayerSettings(Animator::AnimatorLayer& layer, int li)
    {
        ImGui::TextColored(ImVec4(0.8f, 0.6f, 1.0f, 1.0f), "レイヤー設定");

        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputText("##layername", &layer.name);

        ImGui::TextDisabled("ウェイト");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::DragFloat("##weight", &layer.weight, 0.01f, 0.0f, 1.0f, "%.2f");

        ImGui::TextDisabled("ブレンドモード");
        const char* blendModes[] = { "Override", "Additive" };
        int blendMode = static_cast<int>(layer.blendMode);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##blendmode", &blendMode, blendModes, 2))
            layer.blendMode = static_cast<Animator::BlendMode>(blendMode);

        ImGui::Spacing();
        ImGui::TextDisabled("ボーンマスク");
        const std::vector<VMDLModel::Node> emptyNodes;
        const auto& nodes = NowPreviewVMDLModel ? NowPreviewVMDLModel->GetNodes() : emptyNodes;
        ImGui::BeginChild("BoneMask", ImVec2(0, 120), true);
        for (int ni = 0; ni < (int)nodes.size(); ++ni)
        {
            ImGui::PushID(ni);
            bool inMask = layer.mask.Contains(ni) && !layer.mask.nodes.empty();
            if (ImGui::Checkbox(nodes[ni].name.c_str(), &inMask))
            {
                if (inMask)
                {
                    if (std::find(layer.mask.nodes.begin(), layer.mask.nodes.end(), ni)
                        == layer.mask.nodes.end())
                    {
                        layer.mask.nodes.push_back(ni);
                    }
                }
                else
                {
                    layer.mask.nodes.erase(
                        std::remove(layer.mask.nodes.begin(), layer.mask.nodes.end(), ni),
                        layer.mask.nodes.end());
                }
            }
            ImGui::PopID();
        }
        ImGui::EndChild();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextColored(ImVec4(0.9f, 0.6f, 0.3f, 1), "トランジション優先");

        int anyMoveFrom = -1;
        int anyMoveTo = -1;
        int anyDeleteIndex = -1;
        const ImGuiTableFlags anyTransitionTableFlags =
            ImGuiTableFlags_SizingStretchProp |
            ImGuiTableFlags_NoSavedSettings |
            ImGuiTableFlags_BordersInnerV;

        if (ImGui::BeginTable(
            "AnyStateTransitionsTable",
            3,
            anyTransitionTableFlags))
        {
            const float rowHeight = ImGui::GetFrameHeight();

            ImGui::TableSetupColumn("トランジション",
                ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableSetupColumn("##AnyStateMove", ImGuiTableColumnFlags_WidthFixed,
				rowHeight * 2.0f + ImGui::GetStyle().ItemSpacing.x);
            ImGui::TableSetupColumn(
                "##AnyStateDelete",
                ImGuiTableColumnFlags_WidthFixed,
                rowHeight);

            for (int ti = 0;
                 ti < static_cast<int>(layer.anyStateTransitions.size());
                 ++ti)
            {
                const Animator::Transition& transition =
                    layer.anyStateTransitions[ti];

                const std::string& toName =
                    transition.toStateIndex >= 0 &&
                    transition.toStateIndex < static_cast<int>(layer.states.size())
                    ? layer.states[transition.toStateIndex].name
                    : "???";

                ImGui::PushID(1000 + ti);
                ImGui::TableNextRow(ImGuiTableRowFlags_None, rowHeight);

                ImGui::TableSetColumnIndex(0);

                const bool isSelected =
                    selectedTransition.layerIndex == li &&
                    selectedTransition.fromStateIndex == ANY_STATE_INDEX &&
                    selectedTransition.transIndex == ti;

                const std::string label =
                    std::to_string(ti + 1) + ". -> " + toName;

                const ImVec2 itemPos = ImGui::GetCursorScreenPos();
                const float itemWidth = std::max(ImGui::GetContentRegionAvail().x, 1.0f);
                ImGui::InvisibleButton(
                    "##AnyStateTransitionSelect",
                    ImVec2(itemWidth, rowHeight));

                const bool isHovered = ImGui::IsItemHovered();
                if (ImGui::IsItemClicked())
                {
                    selectedTransition = { li, ANY_STATE_INDEX, ti };
                    selectedState = {};
                }

                ImDrawList* drawList = ImGui::GetWindowDrawList();
                if (isSelected || isHovered)
                {
                    const ImU32 bgColor = ImGui::GetColorU32(
                        isSelected ? ImGuiCol_Header : ImGuiCol_HeaderHovered);
                    drawList->AddRectFilled(
                        itemPos,
                        ImVec2(itemPos.x + itemWidth, itemPos.y + rowHeight),
                        bgColor);
                }

                const ImU32 textColor = ImGui::GetColorU32(
                    isSelected
                        ? ImVec4(1.0f, 0.8f, 0.2f, 1.0f)
                        : ImGui::GetStyleColorVec4(ImGuiCol_Text));
                const float textY =
                    itemPos.y + (rowHeight - ImGui::GetTextLineHeight()) * 0.5f;

                drawList->PushClipRect(
                    itemPos,
                    ImVec2(itemPos.x + itemWidth, itemPos.y + rowHeight),
                    true);
                drawList->AddText(
                    ImVec2(itemPos.x + 4.0f, textY),
                    textColor,
                    label.c_str());
                drawList->PopClipRect();

                ImGui::TableSetColumnIndex(2);
                ImGui::PushStyleColor(
                    ImGuiCol_Button,
                    ImVec4(0.55f, 0.15f, 0.15f, 1.0f));
                ImGui::PushStyleColor(
                    ImGuiCol_ButtonHovered,
                    ImVec4(0.75f, 0.20f, 0.20f, 1.0f));

                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2.0f, 2.0f));
				if (ImGui::Button(ICON_FA_TIMES, ImVec2(rowHeight, rowHeight)))
				{
					anyDeleteIndex = ti;
					suppressNodeEditorInteractions = true;
				}
				ImGui::PopStyleVar();

                ImGui::PopStyleColor(2);
				ImGui::TableSetColumnIndex(1);
				ImGui::BeginDisabled(ti == 0);
				if (ImGui::ArrowButton("##MoveUp", ImGuiDir_Up))
				{
					anyMoveFrom = ti;
					anyMoveTo = ti - 1;
				}
				ImGui::EndDisabled();
				ImGui::SameLine();
				ImGui::BeginDisabled(ti + 1 == static_cast<int>(layer.anyStateTransitions.size()));
				if (ImGui::ArrowButton("##MoveDown", ImGuiDir_Down))
				{
					anyMoveFrom = ti;
					anyMoveTo = ti + 1;
				}
				ImGui::EndDisabled();
                ImGui::PopID();
            }

            ImGui::EndTable();
        }

        if (anyDeleteIndex >= 0 &&
            anyDeleteIndex < static_cast<int>(layer.anyStateTransitions.size()))
        {
            layer.anyStateTransitions.erase(
                layer.anyStateTransitions.begin() + anyDeleteIndex);

            if (selectedTransition.layerIndex == li &&
                selectedTransition.fromStateIndex == ANY_STATE_INDEX)
            {
                if (selectedTransition.transIndex == anyDeleteIndex)
                {
                    selectedTransition = {};
                }
                else if (selectedTransition.transIndex > anyDeleteIndex)
                {
                    --selectedTransition.transIndex;
                }
            }

            for (int i = 0;
                 i < static_cast<int>(layer.anyStateTransitions.size());
                 ++i)
            {
                layer.anyStateTransitions[i].priority =
                    static_cast<int>(layer.anyStateTransitions.size()) - 1 - i;
            }

            anyMoveFrom = -1;
            anyMoveTo = -1;
        }

        if (anyMoveFrom >= 0 &&
            anyMoveTo >= 0 &&
            anyMoveFrom != anyMoveTo &&
            anyMoveFrom < static_cast<int>(layer.anyStateTransitions.size()) &&
            anyMoveTo < static_cast<int>(layer.anyStateTransitions.size()))
        {
            Animator::Transition moved =
                layer.anyStateTransitions[anyMoveFrom];

            layer.anyStateTransitions.erase(
                layer.anyStateTransitions.begin() + anyMoveFrom);

            int insertAt = anyMoveTo;
            if (insertAt > static_cast<int>(layer.anyStateTransitions.size()))
            {
                insertAt = static_cast<int>(layer.anyStateTransitions.size());
            }

            layer.anyStateTransitions.insert(
                layer.anyStateTransitions.begin() + insertAt,
                moved);

            for (int i = 0;
                 i < static_cast<int>(layer.anyStateTransitions.size());
                 ++i)
            {
                layer.anyStateTransitions[i].priority =
                    static_cast<int>(layer.anyStateTransitions.size()) - 1 - i;
            }

            if (selectedTransition.layerIndex == li &&
                selectedTransition.fromStateIndex == ANY_STATE_INDEX)
            {
                const int selectedIndex = selectedTransition.transIndex;

                if (selectedIndex == anyMoveFrom)
                {
                    selectedTransition.transIndex = insertAt;
                }
                else if (anyMoveFrom < anyMoveTo &&
                         selectedIndex > anyMoveFrom &&
                         selectedIndex <= anyMoveTo)
                {
                    selectedTransition.transIndex = selectedIndex - 1;
                }
                else if (anyMoveFrom > anyMoveTo &&
                         selectedIndex >= anyMoveTo &&
                         selectedIndex < anyMoveFrom)
                {
                    selectedTransition.transIndex = selectedIndex + 1;
                }
            }
        }

        if (GetLayerCount() > 1)
        {
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.7f, 0.2f, 0.2f, 1.0f));
            if (ImGui::Button("レイヤーを削除", ImVec2(-1, 0)))
                RemoveLayer(li);
            ImGui::PopStyleColor();
        }
    }

    // -------------------------------------------------------------------
    // -------------------------------------------------------------------
void Animator::DrawStateDetail(Animator::AnimatorLayer& layer, int li)
    {
        int si = selectedState.stateIndex;
        if (si < 0 || si >= (int)layer.states.size()) return;

        Animator::State& state = layer.states[si];

        ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "ステート");
        ImGui::Separator();

        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputText("##statename", &state.name);

        ImGui::Spacing();

        const std::vector<VMDLModel::Animation> emptyAnimations;
        const auto& animations = NowPreviewVMDLModel ? NowPreviewVMDLModel->GetAnimations() : emptyAnimations;
        const char* currentAnimationName =
            (state.animationIndex >= 0 &&
             state.animationIndex < static_cast<int>(animations.size()))
            ? animations[state.animationIndex].name.c_str()
            : "（なし）";

        ImGui::Text("アニメーション");
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##anim", currentAnimationName))
        {
            for (int animationIndex = 0;
                 animationIndex < static_cast<int>(animations.size());
                 ++animationIndex)
            {
                const bool selected =
                    state.animationIndex == animationIndex;
                if (ImGui::Selectable(
                    animations[animationIndex].name.c_str(),
                    selected))
                {
                    state.animationIndex = animationIndex;
                }
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        ImGui::Spacing();
        if (!NowPreviewVMDLModel)
        {
            ImGui::TextDisabled("モデル未選択のため、クリップ番号で編集します。");
            if (ImGui::InputInt("クリップ番号", &state.animationIndex))
                state.animationIndex = std::max(state.animationIndex, -1);
        }
        ImGuiToolKit::DragSpeedFloat("再生速度", &state.speed, 0.01f, 0.0f, 10.0f, "%.2f");
        ImGui::TextDisabled("再生区間（0〜1）");
        ImGui::SetNextItemWidth(100.0f);
        if (ImGui::DragFloat("開始##playbackStart", &state.playbackStart, 0.001f,
            0.0f, 1.0f, "%.3f", ImGuiSliderFlags_AlwaysClamp))
			state.playbackEnd = std::max(state.playbackEnd, state.playbackStart);
		ImGui::SetNextItemWidth(100.0f);
        ImGui::DragFloat("終了##playbackEnd", &state.playbackEnd, 0.001f,
            state.playbackStart, 1.0f, "%.3f", ImGuiSliderFlags_AlwaysClamp);

        ImGui::Checkbox("ループ", &state.loop);
        ImGui::Checkbox("AnyStateからのトランジションを禁止", &state.blockAnyStateTransitions);

        ImGui::Spacing();
        bool isDefault = (layer.defaultStateIndex == si);
        if (isDefault)
            ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.0f), "* デフォルトステート");
        else
            if (ImGui::Button("デフォルトステートに設定"))
                SetDefaultState(li, si);

        if (!state.transitions.empty())
        {
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::TextColored(ImVec4(1, 0.8f, 0.2f, 1), "トランジションの順番（上から下）");

            int dragFrom = -1, dragTo = -1;
            for (int ti = 0; ti < (int)state.transitions.size(); ++ti)
            {
                const Animator::Transition& tr = state.transitions[ti];
                const std::string& toName =
                    (tr.toStateIndex >= 0 && tr.toStateIndex < (int)layer.states.size())
                    ? layer.states[tr.toStateIndex].name : "???";

                ImGui::PushID(ti);

                ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0, 0, 0, 0));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1, 1, 1, 0.1f));
                ImGui::Button("::##hdl");
                ImGui::PopStyleColor(2);
                if (ImGui::BeginDragDropSource(0))
                {
                    ImGui::SetDragDropPayload("TRANS_REORDER", &ti, sizeof(int));
                    ImGui::Text("-> %s", toName.c_str());
                    ImGui::EndDragDropSource();
                }
                ImGui::SameLine();

                bool isSelected = (selectedTransition.layerIndex == li &&
                                   selectedTransition.fromStateIndex == si &&
                                   selectedTransition.transIndex == ti);
                if (isSelected)
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.8f, 0.2f, 1));

                const std::string label =
                    std::to_string(ti + 1) + ". -> " + toName;
                ImGui::Selectable(
                    label.c_str(), isSelected, ImGuiSelectableFlags_None, ImVec2(0, 0));

                if (isSelected)
                    ImGui::PopStyleColor();

                if (ImGui::IsItemClicked())
                {
                    selectedTransition = { li, si, ti };
                    selectedState = {};
                }

                if (ImGui::BeginDragDropTarget())
                {
                    if (const ImGuiPayload* payload =
                        ImGui::AcceptDragDropPayload("TRANS_REORDER"))
                    {
                        dragFrom = *(const int*)payload->Data;
                        dragTo = ti;
                    }
                    ImGui::EndDragDropTarget();
                }

                ImGui::PopID();
            }

            if (dragFrom >= 0 && dragTo >= 0 && dragFrom != dragTo)
            {
				// 配列順を遷移評価順として使う。並べ替え後にpriorityを振り直し、
				// 選択中の要素が同じ遷移を指し続けるようインデックスも追従させる。
                int selectedTi = (selectedTransition.layerIndex == li &&
                                  selectedTransition.fromStateIndex == si)
                    ? selectedTransition.transIndex : -1;

                Animator::Transition moved = state.transitions[dragFrom];
                state.transitions.erase(state.transitions.begin() + dragFrom);
                int insertAt = (dragTo > dragFrom) ? dragTo : dragTo;
                state.transitions.insert(state.transitions.begin() + insertAt, moved);

                for (int i = 0; i < (int)state.transitions.size(); ++i)
                    state.transitions[i].priority = (int)state.transitions.size() - 1 - i;

                if (selectedTi >= 0)
                {
                    if (selectedTi == dragFrom)
                        selectedTransition.transIndex = insertAt;
                    else if (dragFrom < dragTo && selectedTi > dragFrom && selectedTi <= dragTo)
                        selectedTransition.transIndex = selectedTi - 1;
                    else if (dragFrom > dragTo && selectedTi >= dragTo && selectedTi < dragFrom)
                        selectedTransition.transIndex = selectedTi + 1;
                }
            }
        }

        // ---- Callbacks ----
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "コールバック");

        auto& callbacks = state.callbacks;
        int removeIdx = -1;

        for (int ci = 0; ci < (int)callbacks.size(); ++ci)
        {
            auto& cb = callbacks[ci];
            ImGui::PushID(ci);

            ImGui::SetNextItemWidth(120.0f);
            if (ImGui::InputText("ラベル##cblabel", &cb.label)) BindCallbacks();

            ImGui::SameLine();

            ImGui::Checkbox("秒単位", &cb.useSeconds);
            ImGui::SameLine();
            float range[2] = { cb.enterTimePer, cb.exitTimePer };
            ImGui::SetNextItemWidth(150.0f);
            if (ImGui::DragFloat2("範囲##cbrange", range, 0.01f, 0.0f, cb.useSeconds ? 0.0f : 1.0f, "%.2f"))
            {
                cb.enterTimePer = range[0];
                cb.exitTimePer  = std::max(range[1], range[0] + 0.01f);
            }

            ImGui::SameLine();

            if (ImGui::Button(ICON_FA_TIMES))
                removeIdx = ci;

            ImGui::Indent();
            ImGui::TextDisabled("onEnter: %s", cb.onEnter ? "登録済み" : "（なし）");
            ImGui::SameLine();
            ImGui::TextDisabled("onExit: %s",  cb.onExit  ? "登録済み" : "（なし）");
            ImGui::SameLine();
            ImGui::TextDisabled("onStay: %s", cb.onStay ? "登録済み" : "（なし）");
            ImGui::Unindent();

            ImGui::PopID();
        }

        if (removeIdx >= 0)
            callbacks.erase(callbacks.begin() + removeIdx);

        if (ImGui::Button(ICON_FA_PLUS " コールバックを追加"))
            state.callbacks.push_back({ "(unnamed)", 0.0f, 1.0f, nullptr, nullptr });
    }

    // -------------------------------------------------------------------
    // -------------------------------------------------------------------
void Animator::DrawTransitionDetail(Animator::AnimatorLayer& layer)
    {
        int si = selectedTransition.fromStateIndex;
        int ti = selectedTransition.transIndex;
        if (si == ANY_STATE_INDEX)
        {
            if (ti < 0 || ti >= (int)layer.anyStateTransitions.size()) return;
        }
        else
        {
            if (si < 0 || si >= (int)layer.states.size()) return;
            if (ti < 0 || ti >= (int)layer.states[si].transitions.size()) return;
        }

        Animator::Transition& tr = (si == ANY_STATE_INDEX)
            ? layer.anyStateTransitions[ti]
            : layer.states[si].transitions[ti];

        const std::string& fromName = (si == ANY_STATE_INDEX) ? "AnyState" : layer.states[si].name;
        const std::string& toName =
            (tr.toStateIndex >= 0 && tr.toStateIndex < (int)layer.states.size())
            ? layer.states[tr.toStateIndex].name : "???";

        ImGui::TextColored(ImVec4(1, 0.8f, 0.2f, 1), "トランジション");
        ImGui::Text("%s -> %s", fromName.c_str(), toName.c_str());

        ImGui::Separator();

		ImGui::SetNextItemWidth(100.0f);
        ImGuiToolKit::DragDelayFloat("トランジション時間", &tr.transitionDuration, 0.01f, 0.0f, 5.0f);
        ImGui::Checkbox("ExitTimeを使用", &tr.hasExitTime);
		if (tr.hasExitTime)
		{
			ImGui::SetNextItemWidth(100.0f);
			ImGui::DragFloat("Exit Time", &tr.exitTime, 0.01f, 0.0f, 1.0f);
		}
        ImGui::Checkbox("再生進行度を問わない", &tr.isAny);
        if (!tr.isAny)
        {
			ImGui::SetNextItemWidth(100.0f);
			ImGui::DragFloat("開始進行度", &tr.sourceProgressMin, 0.01f, 0.0f, 1.0f, "%.2f");
			ImGui::SetNextItemWidth(100.0f);
            ImGui::DragFloat("終了進行度",   &tr.sourceProgressMax, 0.01f, 0.0f, 1.0f, "%.2f");
            if (tr.sourceProgressMin > tr.sourceProgressMax) tr.sourceProgressMax = tr.sourceProgressMin;
        }
        ImGui::TextDisabled("優先度: %d（トランジション一覧で並べ替え）", tr.priority);
        ImGui::Checkbox("トランジション中の割り込みを許可", &tr.canInterrupt);

        if (si == ANY_STATE_INDEX)
        {
            ImGui::Separator();
            ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.4f, 1.0f), "トランジションを禁止する元のステート");
            ImGui::BeginChild("ExcludedAnyStateSources", ImVec2(0, 120), true);
            for (int st = 0; st < (int)layer.states.size(); ++st)
            {
                const std::string& stName = layer.states[st].name;
                bool excluded = (std::find(tr.excludedFromStateIndices.begin(),
                                 tr.excludedFromStateIndices.end(), st) != tr.excludedFromStateIndices.end());
                if (ImGui::Checkbox(stName.c_str(), &excluded))
                {
                    if (excluded)
                    {
                        if (std::find(tr.excludedFromStateIndices.begin(),
                            tr.excludedFromStateIndices.end(), st) == tr.excludedFromStateIndices.end())
                        {
                            tr.excludedFromStateIndices.push_back(st);
                        }
                    }
                    else
                    {
                        tr.excludedFromStateIndices.erase(
                            std::remove(tr.excludedFromStateIndices.begin(),
                            tr.excludedFromStateIndices.end(), st),
                            tr.excludedFromStateIndices.end());
                    }
                }
            }
            ImGui::EndChild();
        }

        ImGui::Separator();
        ImGui::TextColored(ImVec4(0.8f, 0.8f, 1, 1), "条件");

        const auto& params = GetParameters();
        const auto& triggers = GetTriggers();

        for (int ci = 0; ci < (int)tr.conditions.size(); ++ci)
        {
            Animator::Condition& c = tr.conditions[ci];
            ImGui::PushID(ci);

            ImGui::SetNextItemWidth(100.0f);
            if (ImGui::BeginCombo("##param", c.paramName.c_str()))
            {
                for (const auto& [n, v] : params)
                    if (ImGui::Selectable(n.c_str(), c.paramName == n))
                    {
                        c.paramName = n;
                        if (std::holds_alternative<bool>(v))
                            c.mode = Animator::ConditionMode::IsTrue;
                        else
                            c.mode = Animator::ConditionMode::Greater;
                    }
                for (const auto& [n, v] : triggers)
                    if (ImGui::Selectable(n.c_str(), c.paramName == n))
                    {
                        c.paramName = n;
                        c.mode = Animator::ConditionMode::Trigger;
                    }
                ImGui::EndCombo();
            }
            ImGui::SameLine();

            {
                auto pit = params.find(c.paramName);
                bool isTrigger = (triggers.find(c.paramName) != triggers.end());
                bool isBool = (pit != params.end() && std::holds_alternative<bool>(pit->second));
                bool isNumeric = (pit != params.end() && !isBool);

                struct ModeEntry { const char* label; Animator::ConditionMode mode; };
                std::vector<ModeEntry> validModes;
                if (isNumeric)
                {
                    validModes = {
                        {">",  Animator::ConditionMode::Greater},
                        {"<",  Animator::ConditionMode::Less},
                        {"==", Animator::ConditionMode::Equals},
                        {"!=", Animator::ConditionMode::NotEquals},
                    };
                }
                else if (isBool)
                {
                    validModes = {
                        {"True",  Animator::ConditionMode::IsTrue},
                        {"False", Animator::ConditionMode::IsFalse},
                    };
                }
                else if (isTrigger)
                {
                    validModes = { {"Trigger", Animator::ConditionMode::Trigger} };
                }

                int modeIdx = 0;
                for (int m = 0; m < (int)validModes.size(); ++m)
                    if (validModes[m].mode == c.mode) { modeIdx = m; break; }

                std::vector<const char*> modeLabels;
                for (const auto& e : validModes) modeLabels.push_back(e.label);

                ImGui::SetNextItemWidth(100.0f);
                if (!modeLabels.empty() &&
                    ImGui::Combo("##mode", &modeIdx, modeLabels.data(), (int)modeLabels.size()))
                {
                    c.mode = validModes[modeIdx].mode;
                }
            }

            auto pit2 = params.find(c.paramName);
            bool isBoolParam = (pit2 != params.end() && std::holds_alternative<bool>(pit2->second));
            bool isTriggerParam = (triggers.find(c.paramName) != triggers.end());

            if (!isBoolParam && !isTriggerParam &&
                (c.mode == Animator::ConditionMode::Greater ||
                c.mode == Animator::ConditionMode::Less ||
                c.mode == Animator::ConditionMode::Equals ||
                c.mode == Animator::ConditionMode::NotEquals))
            {
                ImGui::SameLine();
                ImGui::SetNextItemWidth(60.0f);

                auto pit = params.find(c.paramName);
                if (pit != params.end() && std::holds_alternative<float>(pit->second))
                {
                    float thr = std::holds_alternative<float>(c.threshold)
                        ? std::get<float>(c.threshold) : 0.0f;
                    if (ImGui::DragFloat("##thr", &thr, 0.01f))
                        c.threshold = thr;
                }
                else
                {
                    int thr = std::holds_alternative<int>(c.threshold)
                        ? std::get<int>(c.threshold) : 0;
                    if (ImGui::DragInt("##thr", &thr))
                        c.threshold = thr;
                }
            }

            ImGui::SameLine();
            ImGui::BeginDisabled(ci == 0);
            if (ImGui::ArrowButton("##MoveUp", ImGuiDir_Up))
                std::swap(tr.conditions[ci], tr.conditions[ci - 1]);
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(ci + 1 == static_cast<int>(tr.conditions.size()));
            if (ImGui::ArrowButton("##MoveDown", ImGuiDir_Down))
                std::swap(tr.conditions[ci], tr.conditions[ci + 1]);
            ImGui::EndDisabled();
            ImGui::SameLine();
            const float buttonSize = ImGui::GetFrameHeight();
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2.0f, 2.0f));
            if (ImGui::Button(ICON_FA_TIMES, ImVec2(buttonSize, buttonSize)))
            {
                tr.conditions.erase(tr.conditions.begin() + ci);
                --ci;
            }
            ImGui::PopStyleVar();

            ImGui::PopID();
        }

        if (ImGui::Button(ICON_FA_PLUS " 条件を追加"))
        {
            Animator::Condition newC;
            if (!params.empty())
            {
                newC.paramName = params.begin()->first;
                const auto& val = params.begin()->second;

                if (std::holds_alternative<float>(val))
                {
                    newC.mode = Animator::ConditionMode::Greater;
                    newC.threshold = 0.0f;
                }
                else if (std::holds_alternative<int>(val))
                {
                    newC.mode = Animator::ConditionMode::Greater;
                    newC.threshold = 0;
                }
                else if (std::holds_alternative<bool>(val))
                {
                    newC.mode = Animator::ConditionMode::IsTrue;
                }
            }
            else if (!triggers.empty())
            {
                newC.paramName = triggers.begin()->first;
                newC.mode = Animator::ConditionMode::Trigger;
            }
            tr.conditions.push_back(newC);
        }

		ImGui::Separator();

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.65f, 0.18f, 0.18f, 1.0f));
		if (ImGui::Button("トランジションを削除", ImVec2(-1.0f, 0.0f)))
		{
			suppressNodeEditorInteractions = true;

			if (si == ANY_STATE_INDEX)
			{
				layer.anyStateTransitions.erase(
					layer.anyStateTransitions.begin() + ti);
			}
			else
			{
				layer.states[si].transitions.erase(
					layer.states[si].transitions.begin() + ti);
			}

			selectedTransition = {};
			ImGui::PopStyleColor();
			return;
		}
		ImGui::PopStyleColor();
    }

    // -------------------------------------------------------------------
    // -------------------------------------------------------------------
int Animator::DecodeOutPin(int li, ed::PinId pin)
    {
        int v = (int)pin.Get() - 100000 - li * 10000;
        if (v < 0) return -1;
        return (v % 2 == 0) ? v / 2 : -1;
    }
int Animator::DecodeInPin(int li, ed::PinId pin)
    {
        int v = (int)pin.Get() - 100000 - li * 10000;
        if (v < 0) return -1;
        return (v % 2 == 1) ? v / 2 : -1;
    }
void Animator::DecodeLinkId(ed::LinkId id, int& li, int& from, int& ti)
    {
        constexpr int LinkBase = 500000;
        constexpr int LinkLayerStride = 2000000;
        constexpr int LinkFromStride = 1000;

        int value = static_cast<int>(id.Get()) - LinkBase;
        li = value / LinkLayerStride;
        value %= LinkLayerStride;
        from = value / LinkFromStride;
        ti = value % LinkFromStride;
    }
