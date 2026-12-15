#pragma once


class Widget;

class RectTransform {
public:
    Vector2 position;
    float angle;
    Vector2 size;
    Vector2 scale = Vector2::One;
    Vector2 anchor; // 0.0=left/top, 0.5=center, 1.0=right/bottom

    Widget* owner = nullptr;

    RectTransform(const Vector2& position = Vector2::Zero, float angle = 0, const Vector2& size = Vector2(100, 100), const Vector2 anchor = Vector2::Zero);

    Matrix GetMatrix() const;

	static RectTransform FromPosition(const Vector2& position);
	static RectTransform FromAngle(const float angle);
	static RectTransform FromSize(const Vector2& size);
	static RectTransform FromSize(float size);

	void SetPosition(const Vector2& value) { position = value; }
	void SetAngle(float value) { angle = value; }
	void SetSize(const Vector2& value) { size = value; }
	void SetScale(const Vector2& value) { scale = value; }
	void SetAnchor(const Vector2& value) { anchor = value; }
};
