// AnimatorSerialization.cpp
#include "Core/Foundation/Logger.h"
#include "Animator.h"

#include <algorithm>
#include <fstream>
#include <variant>
#include <stdexcept>

#include "Core/Foundation/Json.h"

bool Animator::Serialize(const std::string& path) const
    {
        if (!model) return false;
        json root;
        root["animationMode"] = "VMDLModel";

        // Parameters
        json jParams = json::array();
        for (const auto& kv : GetParameters())
        {
            json p;
            p["name"] = kv.first;
            if (std::holds_alternative<float>(kv.second))
            {
                p["type"] = "float";
                p["value"] = std::get<float>(kv.second);
            }
            else if (std::holds_alternative<int>(kv.second))
            {
                p["type"] = "int";
                p["value"] = std::get<int>(kv.second);
            }
            else if (std::holds_alternative<bool>(kv.second))
            {
                p["type"] = "bool";
                p["value"] = std::get<bool>(kv.second);
            }
            jParams.push_back(p);
        }

        // Triggers
        json jTriggers = json::array();
        for (const auto& kv : GetTriggers())
            jTriggers.push_back(kv.first);

        root["parameters"] = jParams;
        root["triggers"]   = jTriggers;

        // Layers
        json jLayers = json::array();
        for (int li = 0; li < GetLayerCount(); ++li)
        {
            const Animator::AnimatorLayer& layer =
                GetLayer(li);

            json jLayer;
            jLayer["name"]      = layer.name;
            jLayer["weight"]    = layer.weight;
            jLayer["blendMode"] = (int)layer.blendMode;
            jLayer["mask"]      = layer.mask.nodes;
            jLayer["defaultState"] = layer.defaultStateIndex;
            jLayer["hasAnyStateEditorPosition"] = layer.hasAnyStateEditorPosition;
            jLayer["anyStateEditorPosX"] = layer.anyStateEditorPosX;
            jLayer["anyStateEditorPosY"] = layer.anyStateEditorPosY;

            // States
            json jStates = json::array();
            for (const auto& state : layer.states)
            {
                json jState;
                jState["name"]           = state.name;
                if (state.animationIndex < 0 ||
                    state.animationIndex >= static_cast<int>(model->GetAnimations().size())) return false;
                jState["animationName"] = model->GetAnimations()[state.animationIndex].name;
                jState["speed"]          = state.speed;
                jState["loop"]           = state.loop;
                jState["playbackStart"] = state.playbackStart;
                jState["playbackEnd"] = state.playbackEnd;
                jState["blockAnyStateTransitions"] = state.blockAnyStateTransitions;
                jState["hasEditorPosition"] = state.hasEditorPosition;
                jState["editorPosX"] = state.editorPosX;
                jState["editorPosY"] = state.editorPosY;

                // Transitions
                json jTrans = json::array();
                for (const auto& tr : state.transitions)
                {
                    json jTr;
                    jTr["toStateIndex"]       = tr.toStateIndex;
                    jTr["excludedFromStateIndices"] = tr.excludedFromStateIndices;
                    jTr["exitTime"]           = tr.exitTime;
                    jTr["transitionDuration"] = tr.transitionDuration;
                    jTr["hasExitTime"]        = tr.hasExitTime;
                    jTr["isAny"]              = tr.isAny;
                    jTr["sourceProgressMin"] = tr.sourceProgressMin;
                    jTr["sourceProgressMax"] = tr.sourceProgressMax;
                    jTr["priority"]           = tr.priority;
                    jTr["canInterrupt"]       = tr.canInterrupt;

                    json jConds = json::array();
                    for (const auto& c : tr.conditions)
                    {
                        json jC;
                        jC["paramName"] = c.paramName;
                        jC["mode"]      = (int)c.mode;
                        if (std::holds_alternative<float>(c.threshold))
                            jC["threshold"] = std::get<float>(c.threshold);
                        else if (std::holds_alternative<int>(c.threshold))
                            jC["threshold"] = std::get<int>(c.threshold);
                        else
                            jC["threshold"] = std::get<bool>(c.threshold);
                        jConds.push_back(jC);
                    }
                    jTr["conditions"] = jConds;
                    jTrans.push_back(jTr);
                }
                jState["transitions"] = jTrans;

                json jCallbacks = json::array();
				// 実行関数そのものは保存できないため、再バインドに必要なラベルと発火区間だけ保存する。
                for (const auto& cb : state.callbacks)
                {
                    json jCb;
                    jCb["label"]        = cb.label;
                    jCb["enterTimePer"] = cb.enterTimePer;
                    jCb["exitTimePer"]  = cb.exitTimePer;
                    jCb["useSeconds"] = cb.useSeconds;
                    jCallbacks.push_back(jCb);
                }
                jState["callbacks"] = jCallbacks;

                jStates.push_back(jState);
            }
            jLayer["states"] = jStates;

            json jAnyTrans = json::array();
            for (const auto& tr : layer.anyStateTransitions)
            {
                json jTr;
                jTr["toStateIndex"]       = tr.toStateIndex;
                jTr["excludedFromStateIndices"] = tr.excludedFromStateIndices;
                jTr["exitTime"]           = tr.exitTime;
                jTr["transitionDuration"] = tr.transitionDuration;
                jTr["hasExitTime"]        = tr.hasExitTime;
                jTr["isAny"]              = tr.isAny;
                jTr["sourceProgressMin"] = tr.sourceProgressMin;
                jTr["sourceProgressMax"] = tr.sourceProgressMax;
                jTr["priority"]           = tr.priority;
                jTr["canInterrupt"]       = tr.canInterrupt;

                json jConds = json::array();
                for (const auto& c : tr.conditions)
                {
                    json jC;
                    jC["paramName"] = c.paramName;
                    jC["mode"]      = (int)c.mode;
                    if (std::holds_alternative<float>(c.threshold))
                        jC["threshold"] = std::get<float>(c.threshold);
                    else if (std::holds_alternative<int>(c.threshold))
                        jC["threshold"] = std::get<int>(c.threshold);
                    else
                        jC["threshold"] = std::get<bool>(c.threshold);
                    jConds.push_back(jC);
                }
                jTr["conditions"] = jConds;
                jAnyTrans.push_back(jTr);
            }
            jLayer["anyStateTransitions"] = jAnyTrans;

            jLayers.push_back(jLayer);
        }
        root["layers"] = jLayers;

        std::ofstream ofs(path);
        if (!ofs) return false;
        ofs << root.dump(4);
        ofs.close();
        return static_cast<bool>(ofs);
    }

    // -------------------------------------------------------
    // -------------------------------------------------------
void Animator::Deserialize(const std::string& path)
    {
        std::ifstream ifs(path);
		if (!ifs)
		{
			Log(("Animator file open failed: " + path + "\n").c_str());
			return;
		}

        json root;
		try
		{
			root = json::parse(ifs);
		}
		catch (const std::exception& exception)
		{
			const std::string message =
				"Animator parse failed: " + path + " (" + exception.what() + ")\n";
			Log(message.c_str());
			return;
		}

		const std::string expectedMode = "VMDLModel";
		const std::string fileMode = root.value("animationMode", expectedMode);
		if (fileMode != expectedMode)
        {
			const std::string message = "Animator mode mismatch: " + path + "\n";
			Log(message.c_str());
            return;
        }

		// 既存データと混ざるとインデックス参照が壊れるため、読み込み前に全状態を破棄する。
        ClearAll();

        for (const auto& p : root["parameters"])
        {
            std::string name = p["name"];
            std::string type = p["type"];
            if (type == "float")      AddFloat(name, p["value"].get<float>());
            else if (type == "int")   AddInt(name, p["value"].get<int>());
            else if (type == "bool")  AddBool(name, p["value"].get<bool>());
        }

        for (const auto& t : root["triggers"])
            AddTrigger(t.get<std::string>());

        for (const auto& jLayer : root["layers"])
        {
            Animator::AvatarMask mask;
            mask.nodes = jLayer.value("mask", std::vector<int>{});

            int li = AddLayer(
                jLayer["name"].get<std::string>(),
                (Animator::BlendMode)jLayer["blendMode"].get<int>(),
                jLayer["weight"].get<float>(),
                mask);
            GetLayer(li).hasAnyStateEditorPosition = jLayer.value("hasAnyStateEditorPosition", false);
            GetLayer(li).anyStateEditorPosX = jLayer.value("anyStateEditorPosX", 0.0f);
            GetLayer(li).anyStateEditorPosY = jLayer.value("anyStateEditorPosY", 0.0f);

            for (const auto& jState : jLayer["states"])
            {
                if (!model) throw std::runtime_error("Animator model is not set.");
                const std::string animationName = jState.at("animationName").get<std::string>();
                const int animationIndex = model->GetAnimationIndex(animationName.c_str());
                if (animationIndex < 0)
                    throw std::runtime_error("Animator animation not found: " + animationName);
                const int si = AddState(
                    li,
                    jState["name"].get<std::string>(),
                    animationIndex,
                    jState["loop"].get<bool>(),
                    jState["speed"].get<float>());

                GetLayer(li).states[si].blockAnyStateTransitions =
                    jState.value("blockAnyStateTransitions", false);
                GetLayer(li).states[si].hasEditorPosition =
                    jState.value("hasEditorPosition", false);
                GetLayer(li).states[si].editorPosX =
                    jState.value("editorPosX", 0.0f);
                GetLayer(li).states[si].editorPosY =
                    jState.value("editorPosY", 0.0f);

                auto& stateRef = GetLayer(li).states[si];
                stateRef.playbackStart = std::clamp(jState.value("playbackStart", 0.0f), 0.0f, 1.0f);
                stateRef.playbackEnd = std::clamp(jState.value("playbackEnd", 1.0f), stateRef.playbackStart, 1.0f);
                for (const auto& jTr : jState["transitions"])
                {
                    Animator::Transition tr;
                    tr.toStateIndex       = jTr["toStateIndex"].get<int>();
                    tr.excludedFromStateIndices =
                        jTr.value("excludedFromStateIndices", std::vector<int>{});
                    tr.transitionDuration = jTr["transitionDuration"].get<float>();
                    tr.hasExitTime        = jTr["hasExitTime"].get<bool>();
                    tr.isAny              = jTr.value("isAny", true);
                    tr.sourceProgressMin = jTr.contains("sourceProgressMin") ? jTr["sourceProgressMin"].get<float>() : jTr.value("sourceProgressThreshold", 0.0f);
                    tr.sourceProgressMax = jTr.value("sourceProgressMax", 1.0f);
                    tr.exitTime           = jTr["exitTime"].get<float>();
                    tr.priority           = jTr["priority"].get<int>();
                    tr.canInterrupt       = jTr["canInterrupt"].get<bool>();

                    for (const auto& jC : jTr["conditions"])
                    {
                        Animator::Condition c;
                        c.paramName = jC["paramName"].get<std::string>();
                        c.mode      = (Animator::ConditionMode)jC["mode"].get<int>();

                        if (jC["threshold"].is_number_float())
                            c.threshold = jC["threshold"].get<float>();
                        else if (jC["threshold"].is_number_integer())
                            c.threshold = jC["threshold"].get<int>();
                        else
                            c.threshold = jC["threshold"].get<bool>();

                        tr.conditions.push_back(c);
                    }
                    stateRef.transitions.push_back(tr);
                }
                std::sort(stateRef.transitions.begin(), stateRef.transitions.end(),
                          [](const Animator::Transition& a, const Animator::Transition& b)
                { return a.priority > b.priority; });

                if (jState.contains("callbacks"))
                {
					// ここでは識別情報だけ復元する。onEnter/onExit/onStayは読み込み後にBindCallbacksで設定する。
                    for (const auto& jCb : jState["callbacks"])
                    {
                        stateRef.AddCallback(
                            jCb["label"].get<std::string>(),
                            jCb["enterTimePer"].get<float>(),
                            jCb["exitTimePer"].get<float>());
                        stateRef.callbacks.back().useSeconds = jCb.value("useSeconds", false);
                    }
                }
            }

            int defState = jLayer["defaultState"].get<int>();
            if (defState >= 0)
                SetDefaultState(li, defState);

            if (jLayer.contains("anyStateTransitions"))
            {
                auto& anyTrans = GetAnyStateTransitions_Mutable(li);
                for (const auto& jTr : jLayer["anyStateTransitions"])
                {
                    Animator::Transition tr;
                    tr.toStateIndex       = jTr["toStateIndex"].get<int>();
                    tr.excludedFromStateIndices =
                        jTr.value("excludedFromStateIndices", std::vector<int>{});
                    tr.transitionDuration = jTr["transitionDuration"].get<float>();
                    tr.hasExitTime        = jTr["hasExitTime"].get<bool>();
                    tr.isAny              = jTr.value("isAny", true);
                    tr.sourceProgressMin = jTr.contains("sourceProgressMin") ? jTr["sourceProgressMin"].get<float>() : jTr.value("sourceProgressThreshold", 0.0f);
                    tr.sourceProgressMax = jTr.value("sourceProgressMax", 1.0f);
                    tr.exitTime           = jTr["exitTime"].get<float>();
                    tr.priority           = jTr["priority"].get<int>();
                    tr.canInterrupt       = jTr["canInterrupt"].get<bool>();

                    for (const auto& jC : jTr["conditions"])
                    {
                        Animator::Condition c;
                        c.paramName = jC["paramName"].get<std::string>();
                        c.mode      = (Animator::ConditionMode)jC["mode"].get<int>();

                        if (jC["threshold"].is_number_float())
                            c.threshold = jC["threshold"].get<float>();
                        else if (jC["threshold"].is_number_integer())
                            c.threshold = jC["threshold"].get<int>();
                        else
                            c.threshold = jC["threshold"].get<bool>();

                        tr.conditions.push_back(c);
                    }
                    anyTrans.push_back(tr);
                }
                std::sort(anyTrans.begin(), anyTrans.end(),
                          [](const Animator::Transition& a, const Animator::Transition& b)
                { return a.priority > b.priority; });
            }
        }
    }
