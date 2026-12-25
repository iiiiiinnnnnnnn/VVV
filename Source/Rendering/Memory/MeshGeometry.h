#pragma once

struct MeshGeometry
{
	std::shared_ptr<Gpu::VertexBuffer> vertexBuffer;
	std::shared_ptr<Gpu::IndexBuffer> indexBuffer;
};
