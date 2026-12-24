#pragma once

#include <string>
#include <vector>
#include <array>
#include <optional>
#include <utility>
#include <type_traits>
#include <Windows.h>

#include <imgui.h>
#include <imgui_stdlib.h>
#include <SimpleMath.h>
#include <DirectXCollision.h>

namespace ImBynder
{
    // 表示の仕方 型に合わないものは無視
    enum class FlagType
    {
        standard,   // そのまま(boolはチェックボックス)
        onoff,      // bool: ON/OFF
        yesno,      // bool: はい/いいえ
        _1_percent, // X%   floatは0~1を100倍して表示
        _2_percent, // X.X%
        seconds,    // 秒(細かい値用)
        degrees,    // 度
        _1_seconds, // X秒
        _2_seconds, // X.X秒
        _1_degrees, // X度
        _2_degrees, // X.X度
    };
}

namespace ImBynder::Draw
{
    using namespace DirectX;
    using namespace DirectX::SimpleMath;

    template<class T>
    struct IsSequence : std::false_type {};

    template<class T, class Allocator>
    struct IsSequence<std::vector<T, Allocator>> : std::true_type {};

    template<class T, std::size_t N>
    struct IsSequence<std::array<T, N>> : std::true_type {};

    template<class T>
    struct IsOptional : std::false_type {};

    template<class T>
    struct IsOptional<std::optional<T>> : std::true_type {};

    // 列挙型の選択肢を特殊化によって定義する
    template<class T>
    struct EnumItems
    {
        inline static constexpr std::array<
            std::pair<T, const char*>, 0> values{};
    };

    // 独自クラスの描画処理を追加するための拡張先
    template<class T>
    struct Custom
    {
        static bool Draw(const char* name, T& value)
        {
            ImGui::Text("%s (Unsupported type)", name);
            return false;
        }
    };

    template<class T>
    bool Draw(const char* name, T& value);

    // ImGuiが要求する整数型へ変換してから編集する
    template<class ImType, class T>
    bool DrawIntegerAs(
        const char* name,
        ImGuiDataType type,
        T& value)
    {
        ImType temp = static_cast<ImType>(value);

        if (ImGui::DragScalar(name, type, &temp, 1.0f))
        {
            value = static_cast<T>(temp);
            return true;
        }
        return false;
    }

    template<class T>
    bool DrawInteger(const char* name, T& value)
    {
        if constexpr (std::is_signed_v<T>)
        {
            if constexpr (sizeof(T) == 1)
            {
                return DrawIntegerAs<ImS8>(
                    name, ImGuiDataType_S8, value);
            }
            else if constexpr (sizeof(T) == 2)
            {
                return DrawIntegerAs<ImS16>(
                    name, ImGuiDataType_S16, value);
            }
            else if constexpr (sizeof(T) == 4)
            {
                return DrawIntegerAs<ImS32>(
                    name, ImGuiDataType_S32, value);
            }
            else if constexpr (sizeof(T) == 8)
            {
                return DrawIntegerAs<ImS64>(
                    name, ImGuiDataType_S64, value);
            }
        }
        else
        {
            if constexpr (sizeof(T) == 1)
            {
                return DrawIntegerAs<ImU8>(
                    name, ImGuiDataType_U8, value);
            }
            else if constexpr (sizeof(T) == 2)
            {
                return DrawIntegerAs<ImU16>(
                    name, ImGuiDataType_U16, value);
            }
            else if constexpr (sizeof(T) == 4)
            {
                return DrawIntegerAs<ImU32>(
                    name, ImGuiDataType_U32, value);
            }
            else if constexpr (sizeof(T) == 8)
            {
                return DrawIntegerAs<ImU64>(
                    name, ImGuiDataType_U64, value);
            }
        }
        return false;
    }

    // bool, float, intをFlagTypeに合わせて描画 speedが0なら自動
    template<class T>
    bool DrawFlag(const char* name, T& value, FlagType type, float speed = 0.0f,
        float min = 0.0f, float max = 0.0f, ImGuiSliderFlags sliderFlags = 0)
    {
        const bool percent = type == FlagType::_1_percent || type == FlagType::_2_percent;

        if constexpr (std::is_same_v<T, bool>)
        {
            if (type != FlagType::onoff && type != FlagType::yesno) return ImGui::Checkbox(name, &value);

            // 並びはfalse, trueの順
            static const char* const onOff[] = { "OFF", "ON" };
            static const char* const yesNo[] = { "いいえ", "はい" };

            int index = value ? 1 : 0;
            if (!ImGui::Combo(name, &index, type == FlagType::onoff ? onOff : yesNo, 2)) return false;

            value = index == 1;
            return true;
        }
        else if constexpr (std::is_same_v<T, float>)
        {
            const float scale = percent ? 100.0f : 1.0f;
            const char* format = "%.3f";
            if (type == FlagType::_1_percent) format = "%.0f%%";
            if (type == FlagType::_2_percent) format = "%.1f%%";
            if (type == FlagType::seconds) format = "%.3f 秒";
            if (type == FlagType::degrees) format = "%.1f 度";
            if (type == FlagType::_1_seconds) format = "%.0f 秒";
            if (type == FlagType::_2_seconds) format = "%.1f 秒";
            if (type == FlagType::_1_degrees) format = "%.0f 度";
            if (type == FlagType::_2_degrees) format = "%.1f 度";

            if (speed <= 0.0f) speed = percent ? 0.01f : 0.1f;

            float shown = value * scale;
            if (!ImGui::DragFloat(name, &shown, speed * scale, min * scale, max * scale, format, sliderFlags))
                return false;

            value = shown / scale;
            return true;
        }
        else
        {
            static_assert(std::is_same_v<T, int>);

            const char* format = "%d";
            if (percent) format = "%d%%";
            if (type == FlagType::seconds || type == FlagType::_1_seconds || type == FlagType::_2_seconds) format = "%d 秒";
            if (type == FlagType::degrees || type == FlagType::_1_degrees || type == FlagType::_2_degrees) format = "%d 度";

            return ImGui::DragInt(name, &value, 1.0f, static_cast<int>(min),
                static_cast<int>(max < 1.0e9f ? max : 1.0e9f), format, sliderFlags);
        }
    }

    inline bool DrawVector2(
        const char* name,
        float& x,
        float& y)
    {
        float values[2] = { x, y };

        if (ImGui::DragFloat2(name, values, 0.1f))
        {
            x = values[0];
            y = values[1];
            return true;
        }
        return false;
    }

    inline bool DrawVector3(
        const char* name,
        float& x,
        float& y,
        float& z)
    {
        float values[3] = { x, y, z };

        if (ImGui::DragFloat3(name, values, 0.1f))
        {
            x = values[0];
            y = values[1];
            z = values[2];
            return true;
        }
        return false;
    }

    inline bool DrawVector4(
        const char* name,
        float& x,
        float& y,
        float& z,
        float& w)
    {
        float values[4] = { x, y, z, w };

        if (ImGui::DragFloat4(name, values, 0.1f))
        {
            x = values[0];
            y = values[1];
            z = values[2];
            w = values[3];
            return true;
        }
        return false;
    }

    inline bool DrawColor(const char* name, Color& value)
    {
        float color[4] =
        {
            value.x,
            value.y,
            value.z,
            value.w
        };

        if (ImGui::ColorEdit4(name, color))
        {
            value.x = color[0];
            value.y = color[1];
            value.z = color[2];
            value.w = color[3];
            return true;
        }
        return false;
    }

    // ImGuiはUTF-8を使用するためwstringを変換する
    inline std::string ToUtf8(const std::wstring& value)
    {
        int size = WideCharToMultiByte(
            CP_UTF8, 0, value.c_str(), -1,
            nullptr, 0, nullptr, nullptr);

        if (size == 0)
        {
            return {};
        }

        std::string result(size, '\0');

        WideCharToMultiByte(
            CP_UTF8, 0, value.c_str(), -1,
            result.data(), size, nullptr, nullptr);

        result.pop_back();

        return result;
    }

    inline bool DrawWString(
        const char* name,
        std::wstring& value)
    {
        std::string text = ToUtf8(value);

        if (ImGui::InputText(name, &text))
        {
            int size = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS,
                text.c_str(), -1, nullptr, 0);

            if (size == 0)
            {
                return false;
            }

            std::wstring result(size, L'\0');

            MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS,
                text.c_str(), -1, result.data(), size);

            result.pop_back();

            value = std::move(result);
            return true;
        }
        return false;
    }

    template<class T>
    bool DrawEnum(const char* name, T& value)
    {
        const auto& items = EnumItems<T>::values;

        if (items.empty())
        {
            using Underlying = std::underlying_type_t<T>;

            std::string number = std::to_string(
                static_cast<Underlying>(value));

            ImGui::Text("%s: %s", name, number.c_str());

            return false;
        }

        bool changed = false;

        const char* preview = "Unknown";

        for (const auto& item : items)
        {
            if (value == item.first)
            {
                preview = item.second;
                break;
            }
        }

        if (ImGui::BeginCombo(name, preview))
        {
            for (const auto& item : items)
            {
                bool selected = value == item.first;

                if (ImGui::Selectable(item.second, selected))
                {
                    if (!selected)
                    {
                        value = item.first;
                        changed = true;
                    }
                }

                if (selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }

            ImGui::EndCombo();
        }

        return changed;
    }

    // 登録された型から描画方法を自動判別する
    template<class T>
    bool Draw(const char* name, T& value)
    {
		bool changed =false;

        if constexpr (std::is_same_v<T, bool>)
        {
            changed |=ImGui::Checkbox(name, &value);
        }
        else if constexpr (std::is_integral_v<T>)
        {
            changed |=DrawInteger(name, value);
        }
        else if constexpr (std::is_same_v<T, float>)
        {
            changed |=ImGui::DragFloat(name, &value, 0.1f);
        }
        else if constexpr (std::is_floating_point_v<T>)
        {
            double temp = static_cast<double>(value);

            if (ImGui::DragScalar(
                name, ImGuiDataType_Double, &temp, 0.1f))
            {
                value = static_cast<T>(temp);
                changed |=true;
            }
        }
        else if constexpr (std::is_same_v<T, std::string>)
        {
            changed =ImGui::InputText(name, &value);
        }
        else if constexpr (std::is_same_v<T, std::wstring>)
        {
            changed |=DrawWString(name, value);
        }
        else if constexpr (std::is_same_v<T, Color>)
        {
            changed |=DrawColor(name, value);
        }
        else if constexpr (
            std::is_base_of_v<XMFLOAT2, T> ||
            std::is_same_v<T, ImVec2>)
        {
            changed |=DrawVector2(name, value.x, value.y);
        }
        else if constexpr (std::is_base_of_v<XMFLOAT3, T>)
        {
            changed |=DrawVector3(name, value.x, value.y, value.z);
        }
        else if constexpr (
            std::is_base_of_v<XMFLOAT4, T> ||
            std::is_same_v<T, ImVec4>)
        {
            changed |=DrawVector4(
                name,
                value.x,
                value.y,
                value.z,
                value.w);
        }
        else if constexpr (std::is_base_of_v<XMFLOAT4X4, T>)
        {
            if (ImGui::TreeNodeEx(name, ImGuiTreeNodeFlags_FramePadding))
            {
                for (int row = 0; row < 4; ++row)
                {
                    std::string label =
                        "Row " + std::to_string(row);

                    changed |=ImGui::DragFloat4(
                        label.c_str(),
                        value.m[row],
                        0.01f);
                }

                ImGui::TreePop();
            }
        }
        else if constexpr (std::is_same_v<T, Ray>)
        {
            if (ImGui::TreeNodeEx(name, ImGuiTreeNodeFlags_FramePadding))
            {
                changed |= Draw("Position", value.position);
                changed |= Draw("Direction", value.direction);

                ImGui::TreePop();
            }
        }
        else if constexpr (std::is_same_v<T, Viewport>)
        {
            if (ImGui::TreeNodeEx(name, ImGuiTreeNodeFlags_FramePadding))
            {
                changed |= Draw("X", value.x);
                changed |= Draw("Y", value.y);
                changed |= Draw("Width", value.width);
                changed |=  Draw("Height", value.height);
                changed |=  Draw("MinDepth", value.minDepth);
                changed |= Draw("MaxDepth", value.maxDepth);

                ImGui::TreePop();
            }
        }
        else if constexpr (std::is_same_v<T, BoundingBox>)
        {
            if (ImGui::TreeNodeEx(name, ImGuiTreeNodeFlags_FramePadding))
            {
                changed |= Draw("Center", value.Center);
                changed |= Draw("Extents", value.Extents);

                ImGui::TreePop();
            }
        }
        else if constexpr (std::is_same_v<T, BoundingSphere>)
        {
            if (ImGui::TreeNodeEx(name, ImGuiTreeNodeFlags_FramePadding))
            {
                changed |=  Draw("Center", value.Center);
                changed |= Draw("Radius", value.Radius);

                ImGui::TreePop();
            }
        }
        else if constexpr (
            std::is_same_v<T, BoundingOrientedBox>)
        {
            if (ImGui::TreeNodeEx(name, ImGuiTreeNodeFlags_FramePadding))
            {
                changed |= Draw("Center", value.Center);
                changed |= Draw("Extents", value.Extents);
                changed |= Draw("Orientation", value.Orientation);

                ImGui::TreePop();
            }
        }
        else if constexpr (
            std::is_same_v<T, BoundingFrustum>)
        {
            if (ImGui::TreeNodeEx(name, ImGuiTreeNodeFlags_FramePadding))
            {
                changed |=  Draw("Origin", value.Origin);
                changed |= Draw("Orientation", value.Orientation);

                changed |= Draw("RightSlope", value.RightSlope);
                changed |= Draw("LeftSlope", value.LeftSlope);
                changed |= Draw("TopSlope", value.TopSlope);
                changed |= Draw("BottomSlope", value.BottomSlope);

                changed |= Draw("Near", value.Near);
                changed |= Draw("Far", value.Far);

                ImGui::TreePop();
            }
        }
        else if constexpr (std::is_enum_v<T>)
        {
            changed |= DrawEnum(name, value);
        }
        else if constexpr (IsSequence<T>::value)
        {
            if (ImGui::TreeNodeEx(name, ImGuiTreeNodeFlags_FramePadding))
            {
                ImGui::Text("Size: %zu", value.size());

                for (std::size_t i = 0; i < value.size(); ++i)
                {
                    std::string label =
                        "[" + std::to_string(i) + "]";

                    // vector<bool>は通常のbool参照を返さない
                    if constexpr (
                        std::is_same_v<typename T::value_type, bool>)
                    {
                        bool temp = value[i];

                        if (ImGui::Checkbox(label.c_str(), &temp))
                        {
                            value[i] = temp;
                            changed |= true;
                        }
                    }
                    else
                    {
                        changed |= Draw(label.c_str(), value[i]);
                    }
                }

                ImGui::TreePop();
            }
        }
        else if constexpr (IsOptional<T>::value)
        {
            if (ImGui::TreeNodeEx(name, ImGuiTreeNodeFlags_FramePadding))
            {
                using ValueType = typename T::value_type;

                if constexpr (
                    std::is_default_constructible_v<ValueType>)
                {
                    bool enabled = value.has_value();

                    if (ImGui::Checkbox("Enabled", &enabled))
                    {
                        if (enabled)
                        {
                            value.emplace();
                        }
                        else
                        {
                            value.reset();
                        }
                        changed |= true;
                    }
                }

                if (value.has_value())
                {
                    changed |= Draw("Value", value.value());
                }

                ImGui::TreePop();
            }
        }
        else
        {
            changed |= Custom<T>::Draw(name, value);
        }

        return changed;
    }
}