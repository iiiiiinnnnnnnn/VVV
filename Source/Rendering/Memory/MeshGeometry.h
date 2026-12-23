#pragma once

#include <memory>
#include <Dx11Kit/Dx11Kit.h>

struct MeshGeometry
{
	std::shared_ptr<Gpu::VertexBuffer> vertexBuffer;
	std::shared_ptr<Gpu::IndexBuffer> indexBuffer;
	size_t byteSize = 0;
};
