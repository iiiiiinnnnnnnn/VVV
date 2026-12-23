#pragma once

template<typename T>
T* Object::GetComponent() const
{
	for (auto& component : components)
	{
		if (auto* result = dynamic_cast<T*>(component.get())) return result;
	}

	return nullptr;
}

template<typename T>
std::vector<T*> Object::GetComponents() const
{
	std::vector<T*> results;
	for (const auto& component : components)
	{
		if (auto* value = dynamic_cast<T*>(component.get())) results.push_back(value);
	}
	return results;
}
