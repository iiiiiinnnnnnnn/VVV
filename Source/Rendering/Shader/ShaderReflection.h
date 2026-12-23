#pragma once

#include "Core/Foundation/Property.h"

#include <d3d11shader.h>
#include <span>
#include <optional>
#include <array>

#include "Rendering/Core/MaterialMap.h"

class ShaderReflection
{
public:
	struct Parameter
	{
		std::string name;
		std::string buffer;
		std::string typeName;

		uint32_t slot = 0;
		uint32_t offset = 0;
		uint32_t size = 0;
		uint32_t rows = 1;
		uint32_t columns = 1;
		
		D3D_SHADER_VARIABLE_TYPE scalarType = D3D_SVT_VOID;
		D3D_SHADER_VARIABLE_CLASS variableClass = D3D_SVC_SCALAR;
		std::optional<MaterialMap::Value> defaultValue;
		
		bool readOnly = false;
		bool texture = false;
		bool hidden = false;
		
		D3D_SRV_DIMENSION dimension = D3D_SRV_DIMENSION_UNKNOWN;

		bool Accepts(const MaterialMap::Value& value) const;

		std::optional<MaterialMap::Value> Read(std::span<const uint8_t> bytes) const;
		bool Write(std::span<uint8_t> bytes, const MaterialMap::Value& value) const;
	};

	struct ConstantBuffer
	{
		std::string name;
		
		uint32_t slot = 0;
		uint32_t size = 0;

		std::vector<Parameter> parameters;
		std::vector<uint8_t> initialData;

		bool readOnly = false;
	};

	struct Signature
	{
		std::string semantic;
		uint32_t index = 0;
		uint8_t mask = 0;
		uint8_t usedMask = 0;
		D3D_REGISTER_COMPONENT_TYPE type = D3D_REGISTER_COMPONENT_UNKNOWN;
		D3D_NAME systemValue = D3D_NAME_UNDEFINED;
	};

	GETTER(inputs)
	GETTER(outputs)
	bool AcceptsInputFrom(const ShaderReflection& previous) const;

	void Load(std::span<const uint8_t> bytecode, const std::vector<std::string>& readOnlyBuffers = {},
		const std::vector<std::string>& readOnlyResources = {}, const std::vector<std::string>& readOnlyParameters = {});

	GETTER(stage)
	GETTER(buffers)
	GETTER(resources)

private:
	static void AddType(ConstantBuffer& buffer, ID3D11ShaderReflectionType* type, const std::string& name, uint32_t offset, uint32_t size,
		std::span<const uint8_t> defaults, bool arrayElement = false);

	D3D11_SHADER_VERSION_TYPE stage = D3D11_SHVER_PIXEL_SHADER;
	std::vector<ConstantBuffer> buffers;
	std::vector<Parameter> resources;
	std::vector<Signature> inputs, outputs;
};

struct ShaderProgram
{
	std::string path;
	std::string domain;
	std::string parameterNamespace;
	std::string vertexPath;
	std::string geometryPath;
	std::string geometryCondition;
	std::string pipelineError;
	std::string parameterProvider;

	std::unordered_map<std::string, std::string> resourceAliases;
	std::unordered_map<std::string, std::string> textureFlags;

	std::shared_ptr<ShaderProgram> vertex;
	std::shared_ptr<ShaderProgram> geometry;

	ShaderReflection reflection;
	MaterialMap defaults;

	void InitializeGPU(ID3D11Device* device, std::span<const uint8_t> bytecode);

	void CreateInputLayout(ID3D11Device* device, const std::string& layout);

	void Bind(ID3D11DeviceContext* context, const MaterialMap& parameters, const MaterialMap& overrides);
	void Unbind(ID3D11DeviceContext* context) const;

	bool IsDrawable() const;

	std::array<const ShaderProgram*, 3> GetStages() const
	{
		return {vertex.get(), geometry.get(), this};
	}

	std::vector<const ShaderReflection::Parameter*> Get_parameters() const;

private:
	struct BufferState
	{
		Microsoft::WRL::ComPtr<ID3D11Buffer> buffer;
		std::vector<uint8_t> uploaded;
	};

	void BindStage(ID3D11DeviceContext* context, const MaterialMap& parameters, const MaterialMap& overrides,
		const ShaderProgram& pipeline);
	void UnbindStage(ID3D11DeviceContext* context) const;

	Microsoft::WRL::ComPtr<ID3D11VertexShader> vertexShader;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShader;
	Microsoft::WRL::ComPtr<ID3D11GeometryShader> geometryShader;
	Microsoft::WRL::ComPtr<ID3D11InputLayout> inputLayout;

	std::string inputLayoutName;
	std::vector<uint8_t> bytecode;
	std::vector<BufferState> buffers;
};
