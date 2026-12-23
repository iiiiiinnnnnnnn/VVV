#include "MeshCollider.h"
#include "Gameplay/Stage/Stage.h"
#include "Gameplay/Actor/Actor.h"

#include "Rendering/Core/RenderContext.h"
#include "Physics/RigidBody/Rigidbody.h"
#include "Rendering/Core/Graphics.h"
#include "IconsFontAwesome5.h"

Matrix MeshCollider::MakeLocalVertexTransform(const Matrix& nodeTransform) const
{
    auto* transformActor = dynamic_cast<Actor*>(owner);
    auto* transformStage = dynamic_cast<Stage*>(owner);
    Transform* transform = transformActor ? transformActor->Get_transform()
        : transformStage ? transformStage->Get_transform() : nullptr;
    Vector3 ownerScale = transform ? transform->scale : Vector3::One;
	return nodeTransform *
		Matrix::CreateScale(model->Get_modelScale()) *
		Matrix::CreateTranslation(model->Get_vmdlExtensionData().rootOffset) *
		Matrix::CreateScale(ownerScale * localScale);
}
bool MeshCollider::GetBounds(Vector3& center, Vector3& size) const
{
    if (!rigidbody) return false;

    if (!rigidbody->GetRigidActor()) return false;

    if (!model) return false;

    Vector3 minPosition(FLT_MAX, FLT_MAX, FLT_MAX);
    Vector3 maxPosition(-FLT_MAX, -FLT_MAX, -FLT_MAX);

    bool hasVertex = false;
    Matrix actorTransform = Conv::ToMatrix(rigidbody->GetRigidActor()->getGlobalPose());

    for (const VMDLModel::Mesh& mesh : model->Get_meshes())
    {
        if (!mesh.isDraw) continue;
        if (!mesh.node) continue;
        Matrix localVertexTransform = MakeLocalVertexTransform(mesh.node->globalTransform);
        for (const VMDLModel::Vertex& vertex : mesh.vertices)
        {
            Vector3 position = Vector3::Transform(vertex.position, localVertexTransform);
            position = Vector3::Transform(position, actorTransform);

            if (position.x < minPosition.x) minPosition.x = position.x;
            if (position.y < minPosition.y) minPosition.y = position.y;
            if (position.z < minPosition.z) minPosition.z = position.z;

            if (position.x > maxPosition.x) maxPosition.x = position.x;
            if (position.y > maxPosition.y) maxPosition.y = position.y;
            if (position.z > maxPosition.z) maxPosition.z = position.z;

            hasVertex = true;
        }
    }

    if (!hasVertex) return false;

    center = (minPosition + maxPosition) * 0.5f;
    size = maxPosition - minPosition;

    return true;
}
void MeshCollider::Render(const RenderContext& rc)
{
	if (!showDebug) return;

	if (!model || !rigidbody || !rigidbody->GetRigidActor()) return;

    Vector3 minPosition(FLT_MAX, FLT_MAX, FLT_MAX);
    Vector3 maxPosition(-FLT_MAX, -FLT_MAX, -FLT_MAX);

    bool hasVertex = false;

    for (const VMDLModel::Mesh& mesh : model->Get_meshes())
    {
        if (!mesh.isDraw) continue;
        if (!mesh.node) continue;
        Matrix localVertexTransform = MakeLocalVertexTransform(mesh.node->globalTransform);
        Matrix actorTransform = Conv::ToMatrix(rigidbody->GetRigidActor()->getGlobalPose());
        for (const VMDLModel::Vertex& vertex : mesh.vertices)
        {
            Vector3 position = Vector3::Transform(vertex.position, localVertexTransform);
            position = Vector3::Transform(position, actorTransform);

            if (position.x < minPosition.x) minPosition.x = position.x;
            if (position.y < minPosition.y) minPosition.y = position.y;
            if (position.z < minPosition.z) minPosition.z = position.z;

            if (position.x > maxPosition.x) maxPosition.x = position.x;
            if (position.y > maxPosition.y) maxPosition.y = position.y;
            if (position.z > maxPosition.z) maxPosition.z = position.z;

            hasVertex = true;
        }
    }

    if (!hasVertex) return;

    Game::Graphics::Instance().GetShapeRenderer()->DrawBox(
        (minPosition + maxPosition) * 0.5f,
        Vector3::Zero,
        (maxPosition - minPosition) * 0.5f,
        Color(0.0f, 1.0f, 1.0f, 1.0f));
}

MeshCollider::MeshCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, std::shared_ptr<VMDLModel> model, PxMaterial* material)
    : PhysicsComponent(owner, layerId), rigidbody(rigidbody), model(std::move(model)), useConvex(false), quantizedCount(32), material(material)
{
}

MeshCollider::MeshCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, std::shared_ptr<VMDLModel> model, const Vector3& localScale, PxMaterial* material)
    : PhysicsComponent(owner, layerId), rigidbody(rigidbody), model(std::move(model)), localScale(localScale), useConvex(false), quantizedCount(32), material(material)
{
}
MeshCollider::MeshCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, std::shared_ptr<VMDLModel> model, bool useConvex, unsigned int quantizedCount, PxMaterial* material)
    : PhysicsComponent(owner, layerId), rigidbody(rigidbody), model(std::move(model)), useConvex(useConvex), quantizedCount(quantizedCount), material(material)
{
}

MeshCollider::MeshCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, std::shared_ptr<VMDLModel> model, const Vector3& localScale, bool useConvex, unsigned int quantizedCount, PxMaterial* material)
    : PhysicsComponent(owner, layerId), rigidbody(rigidbody), model(std::move(model)), localScale(localScale), useConvex(useConvex), quantizedCount(quantizedCount), material(material)
{
}
void MeshCollider::OnAwake()
{
    if (!material) material = PhysicsManager::Instance().Get_gDefaultMaterial();
    if (rigidbody) rigidbody->Awake();
    UpdateShape();
}

void MeshCollider::Update()
{
    if (!collisionEnabled || !model) return;

    auto* transformActor = dynamic_cast<Actor*>(owner);
    auto* transformStage = dynamic_cast<Stage*>(owner);
    Transform* transform = transformActor ? transformActor->Get_transform()
        : transformStage ? transformStage->Get_transform() : nullptr;
    const Vector3 ownerScale = transform ? transform->scale : Vector3::One;
    if ((ownerScale - appliedOwnerScale).LengthSquared() > 0.000001f ||
        fabsf(model->Get_modelScale() - appliedModelScale) > 0.000001f) UpdateShape();
}

void MeshCollider::SetLocalScale(const Vector3& scale)
{
    if ((localScale - scale).LengthSquared() < 0.000001f) return;

    localScale = scale;
    if (collisionEnabled) UpdateShape();
}

void MeshCollider::SetCollisionEnabled(bool enabled)
{
    if (collisionEnabled == enabled) return;

    collisionEnabled = enabled;
    Set_active(enabled);

    if (collisionEnabled)
        UpdateShape();
    else
        DetachShapes();
}

void MeshCollider::SetSimulationIgnoredLayers(PxU32 mask)
{
    if (simulationIgnoredLayers == mask) return;

    simulationIgnoredLayers = mask;
    if (collisionEnabled) UpdateShape();
}

void MeshCollider::SetTrigger(bool trigger)
{
	if (isTrigger == trigger) return;

	isTrigger = trigger;
	if (collisionEnabled) UpdateShape();
}

void MeshCollider::DetachShapes()
{
    if (!rigidbody) return;

    PxRigidActor* rigidActor = rigidbody->GetRigidActor();
    if (!rigidActor) return;

    PxU32 shapeCount = rigidActor->getNbShapes();
    std::vector<PxShape*> shapes(shapeCount);
    rigidActor->getShapes(shapes.data(), shapeCount);
    for (PxShape* shape : shapes)
    {
        if (shape->userData == this) rigidActor->detachShape(*shape);
    }
}

void MeshCollider::UpdateShape()
{
    if (!collisionEnabled || !rigidbody || !model) return;

    PxRigidActor* rigidActor = rigidbody->GetRigidActor();
    if (!rigidActor) return;

    auto* transformActor = dynamic_cast<Actor*>(owner);
    auto* transformStage = dynamic_cast<Stage*>(owner);
    Transform* transform = transformActor ? transformActor->Get_transform()
        : transformStage ? transformStage->Get_transform() : nullptr;
    appliedOwnerScale = transform ? transform->scale : Vector3::One;
    appliedModelScale = model->Get_modelScale();

    PxPhysics* physics = PhysicsManager::Instance().Get_gPhysics();
    PxCookingParams* cookingParams = PhysicsManager::Instance().Get_gCookingParams();

    DetachShapes();

    for (const VMDLModel::Mesh& mesh : model->Get_meshes())
    {
        if (!mesh.isDraw) continue;
        std::vector<PxVec3> vertices;
        Matrix nodeTransform = mesh.node ? mesh.node->globalTransform : Matrix::Identity;
        Matrix localVertexTransform = MakeLocalVertexTransform(nodeTransform);
        for (const VMDLModel::Vertex& v : mesh.vertices)
        {
            Vector3 pos = Vector3::Transform(v.position, localVertexTransform);
            vertices.push_back(PxVec3(pos.x, pos.y, pos.z));
        }

        PxShape* shape = nullptr;

        if (useConvex)
        {
            if (vertices.size() < 4)
            {
                Console::Log("MeshCollider: 頂点数が4未満の凸メッシュをスキップしました\n");
                continue;
            }

            PxConvexMeshDesc convexDesc;
            convexDesc.points.count  = (PxU32)vertices.size();
            convexDesc.points.stride = sizeof(PxVec3);
            convexDesc.points.data   = vertices.data();
            convexDesc.flags         = PxConvexFlag::eCOMPUTE_CONVEX | PxConvexFlag::eQUANTIZE_INPUT;
            convexDesc.quantizedCount = quantizedCount;

            PxDefaultMemoryOutputStream writeBuffer;

            const bool cooked = PxCookConvexMesh(*cookingParams, convexDesc, writeBuffer);
            if (!cooked || writeBuffer.getSize() == 0)
            {
                Console::Log("MeshCollider: PhysXクッキングに失敗したため凸メッシュをスキップしました\n");
                continue;
            }

            PxDefaultMemoryInputData readBuffer(writeBuffer.getData(), writeBuffer.getSize());
            PxConvexMesh* convexMesh = physics->createConvexMesh(readBuffer);
            if (convexMesh == nullptr)
            {
                Console::Log("MeshCollider: 凸メッシュの作成に失敗したため凸メッシュをスキップしました\n");
                continue;
            }

            shape = physics->createShape(PxConvexMeshGeometry(convexMesh), *material);
            convexMesh->release();
        }
        else
        {
            PxTriangleMeshDesc meshDesc;
            meshDesc.points.count     = (PxU32)vertices.size();
            meshDesc.points.stride    = sizeof(PxVec3);
            meshDesc.points.data      = vertices.data();
            meshDesc.triangles.count  = (PxU32)(mesh.indices.size() / 3);
            meshDesc.triangles.stride = 3 * sizeof(PxU32);
            meshDesc.triangles.data   = mesh.indices.data();

            PxDefaultMemoryOutputStream writeBuffer;

            const bool cooked = PxCookTriangleMesh(*cookingParams, meshDesc, writeBuffer);
            if (!cooked || writeBuffer.getSize() == 0)
            {
                Console::Log("MeshCollider: PhysXクッキングに失敗したため三角形メッシュをスキップしました\n");
                continue;
            }

            PxDefaultMemoryInputData readBuffer(writeBuffer.getData(), writeBuffer.getSize());
            PxTriangleMesh* triangleMesh = physics->createTriangleMesh(readBuffer);
            if (triangleMesh == nullptr)
            {
                Console::Log("MeshCollider: 三角形メッシュの作成に失敗したため三角形メッシュをスキップしました\n");
                continue;
            }

            shape = physics->createShape(PxTriangleMeshGeometry(triangleMesh), *material);
            triangleMesh->release();
        }

        if (shape == nullptr)
        {
            Console::Log("MeshCollider: 形状の作成に失敗したためメッシュをスキップしました\n");
            continue;
        }

        shape->userData = this;
		shape->setFlag(PxShapeFlag::eSIMULATION_SHAPE, !isTrigger);
		shape->setFlag(PxShapeFlag::eTRIGGER_SHAPE, isTrigger);

        PhysicsManager::SetLayerToShape(shape, layerId);
        PxFilterData filter = shape->getSimulationFilterData();
        filter.word2 = simulationIgnoredLayers;
        shape->setSimulationFilterData(filter);
        rigidActor->attachShape(*shape);

        shape->release();
    }

    if (auto* dynamic = rigidActor->is<PxRigidDynamic>())
        if (useConvex && !isTrigger && dynamic->getNbShapes())
            PxRigidBodyExt::updateMassAndInertia(*dynamic, 1.0f);
}

void MeshCollider::DrawGUI()
{
    if (useConvex)
    {
        ImGui::Text("ConvexMesh");
        ImGui::Text("Quantized Count: %u", quantizedCount);
    }
    else
    {
        ImGui::Text("TriangleMesh");
    }
}
