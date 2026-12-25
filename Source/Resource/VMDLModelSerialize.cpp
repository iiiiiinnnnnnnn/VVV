#include <cereal/archives/binary.hpp>
#include <cereal/types/string.hpp>
#include <cereal/types/vector.hpp>
#include <cereal/types/utility.hpp>

#include "VMDLModel.h"

template <class Archive> void VMDLModel::Node::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(parentIndex), CEREAL_NVP(position), CEREAL_NVP(rotation), CEREAL_NVP(scale));
}

template <class Archive> void Material::serialize(Archive& archive)
{
	auto& baseTextureFileName = parameters.GetTexture("baseMap").fileName;
	auto& baseTextureDDS = parameters.GetTexture("baseMap").dds;
	auto& normalTextureFileName = parameters.GetTexture("normalMap").fileName;
	auto& normalTextureDDS = parameters.GetTexture("normalMap").dds;
	auto& emissiveTextureFileName = parameters.GetTexture("emissiveMap").fileName;
	auto& emissiveTextureDDS = parameters.GetTexture("emissiveMap").dds;
	auto& occlusionTextureFileName = parameters.GetTexture("occlusionMap").fileName;
	auto& occlusionTextureDDS = parameters.GetTexture("occlusionMap").dds;
	auto& metalnessRoughnessTextureFileName = parameters.GetTexture("metalnessRoughnessMap").fileName;
	auto& metalnessRoughnessTextureDDS = parameters.GetTexture("metalnessRoughnessMap").dds;
	// geometry と MeshCache のバイナリ配置は変えない
	auto& baseColor = parameters.Get<Color>("baseColor", Color(1, 1, 1, 1));
	auto& emissiveColor = parameters.Get<Color>("emissiveColor", Color(0, 0, 0, 1));
	auto& metalness = parameters.Get<float>("metalness", 0.0f);
	auto& roughness = parameters.Get<float>("roughness", 0.0f);
	auto& occlusionStrength = parameters.Get<float>("occlusionStrength", 0.0f);
	archive(CEREAL_NVP(name), CEREAL_NVP(baseTextureFileName), CEREAL_NVP(normalTextureFileName),
		CEREAL_NVP(emissiveTextureFileName), CEREAL_NVP(occlusionTextureFileName),
		CEREAL_NVP(metalnessRoughnessTextureFileName), CEREAL_NVP(baseTextureDDS), CEREAL_NVP(normalTextureDDS),
		CEREAL_NVP(emissiveTextureDDS), CEREAL_NVP(occlusionTextureDDS), CEREAL_NVP(metalnessRoughnessTextureDDS),
		CEREAL_NVP(baseColor), CEREAL_NVP(emissiveColor), CEREAL_NVP(metalness), CEREAL_NVP(roughness),
		CEREAL_NVP(occlusionStrength), CEREAL_NVP(alphaCutoff), CEREAL_NVP(alphaMode));
}

template <class Archive> void VMDLModel::VmdlMaterialData::serialize(Archive& archive)
{
	archive(CEREAL_NVP(shaderPath), CEREAL_NVP(assetPath));
	archive(CEREAL_NVP(name), CEREAL_NVP(parameters), CEREAL_NVP(alphaCutoff), CEREAL_NVP(alphaMode),
		CEREAL_NVP(metalnessTextureFileName), CEREAL_NVP(roughnessTextureFileName), CEREAL_NVP(metalnessTextureDDS),
		CEREAL_NVP(roughnessTextureDDS));
}

template <class Archive> void VMDLModel::Vertex::serialize(Archive& archive)
{
	archive(CEREAL_NVP(position), CEREAL_NVP(boneWeight), CEREAL_NVP(boneIndex), CEREAL_NVP(texcoord),
		CEREAL_NVP(normal), CEREAL_NVP(tangent));
}

template <class Archive> void VMDLModel::Bone::serialize(Archive& archive)
{
	archive(CEREAL_NVP(nodeIndex), CEREAL_NVP(offsetTransform));
}

template <class Archive> void VMDLModel::Mesh::serialize(Archive& archive)
{
	archive(
		CEREAL_NVP(vertices), CEREAL_NVP(indices), CEREAL_NVP(bones), CEREAL_NVP(nodeIndex), CEREAL_NVP(materialIndex));
}

template <class Archive> void VMDLModel::VectorKeyframe::serialize(Archive& archive)
{
	archive(CEREAL_NVP(seconds), CEREAL_NVP(value));
}

template <class Archive> void VMDLModel::QuaternionKeyframe::serialize(Archive& archive)
{
	archive(CEREAL_NVP(seconds), CEREAL_NVP(value));
}

template <class Archive> void VMDLModel::FootIKRange::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(footIndex), CEREAL_NVP(startRatio), CEREAL_NVP(endRatio), CEREAL_NVP(weight),
		CEREAL_NVP(fadeInRatio), CEREAL_NVP(fadeOutRatio));
}

template <class Archive> void VMDLModel::NodeAnim::serialize(Archive& archive)
{
	archive(CEREAL_NVP(positionKeyframes), CEREAL_NVP(rotationKeyframes), CEREAL_NVP(scaleKeyframes));
}

template <class Archive> void VMDLModel::Animation::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(secondsLength), CEREAL_NVP(nodeAnims), CEREAL_NVP(footIKRanges));
}

template <class Archive> void VMDLModel::VmdlRigidBody::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(nodeIndex), CEREAL_NVP(offsetPosition), CEREAL_NVP(offsetRotation),
		CEREAL_NVP(mass), CEREAL_NVP(kinematic));

	archive(CEREAL_NVP(transform));
}

template <class Archive> void VMDLModel::VmdlCollider::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(layer), CEREAL_NVP(nodeIndex), CEREAL_NVP(shape), CEREAL_NVP(center),
		CEREAL_NVP(rotation), CEREAL_NVP(size), CEREAL_NVP(trigger));

	archive(CEREAL_NVP(transform));
}

template <class Archive> void VMDLModel::VmdlSpring::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(nodeIndex), CEREAL_NVP(offsetPosition), CEREAL_NVP(offsetRotation),
		CEREAL_NVP(stiffness), CEREAL_NVP(drag));

	archive(CEREAL_NVP(transform), CEREAL_NVP(maxAngleDegrees), CEREAL_NVP(minAnglesDegrees),
			CEREAL_NVP(maxAnglesDegrees));
}

template <class Archive> void VMDLModel::VmdlSpringCollider::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(nodeIndex), CEREAL_NVP(offsetPosition), CEREAL_NVP(radius));

	archive(CEREAL_NVP(transform));
}

template <class Archive> void VMDLModel::VmdlMorph::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(meshVisibility), CEREAL_NVP(applyOnInitialize));
}

template <class Archive> void VMDLModel::VmdlTrail::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(nodeIndex), CEREAL_NVP(rootOffset), CEREAL_NVP(tipOffset), CEREAL_NVP(color),
		CEREAL_NVP(tipRatio), CEREAL_NVP(lifeTime), CEREAL_NVP(maxPoints), CEREAL_NVP(offsetAngle));

	archive(CEREAL_NVP(transform));
}

template <class Archive> void VMDLModel::VmdlExtensionData::serialize(Archive& archive)
{
	archive(CEREAL_NVP(rootOffset), CEREAL_NVP(rigidBodies), CEREAL_NVP(colliders), CEREAL_NVP(springs),
		CEREAL_NVP(springColliders), CEREAL_NVP(morphs));
}

template <class Archive> void VMDLModel::VmdlIKLeg::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(root), CEREAL_NVP(mid), CEREAL_NVP(tip), CEREAL_NVP(contact));
}

template <class Archive> void VMDLModel::VmdlIKSettings::serialize(Archive& archive)
{
	archive(CEREAL_NVP(type), CEREAL_NVP(centerNode), CEREAL_NVP(legs));
}

template <class Archive> void VMDLModel::VmdlIKPole::serialize(Archive& archive)
{
	archive(CEREAL_NVP(custom), CEREAL_NVP(position));
}

template <class Archive> void VMDLModel::VmdlIKRaySettings::serialize(Archive& archive)
{
	archive(CEREAL_NVP(custom), CEREAL_NVP(startOffset), CEREAL_NVP(length));

	archive(CEREAL_NVP(syncOffset));
}

template <class Archive> void VMDLModel::VmdlComponentTransform::serialize(Archive& archive)
{
	archive(CEREAL_NVP(position), CEREAL_NVP(rotation), CEREAL_NVP(scale));
}

template <class Archive> void VMDLModel::VmdlComponentTransformData::serialize(Archive& archive)
{
	archive(CEREAL_NVP(rigidBodies), CEREAL_NVP(colliders), CEREAL_NVP(springs), CEREAL_NVP(springColliders),
		CEREAL_NVP(trails), CEREAL_NVP(particles), CEREAL_NVP(sounds), CEREAL_NVP(cameraShakes),
		CEREAL_NVP(radialBlurs));
}

template <class Archive> void VMDLModel::ExternalMeshGroup::serialize(Archive& archive)
{
	archive(CEREAL_NVP(path), CEREAL_NVP(meshIndices), CEREAL_NVP(initialVisibility));

	archive(CEREAL_NVP(meshKeys), CEREAL_NVP(cacheMeshIndices));
}

template <class Archive> void VMDLModel::VmdlMultiLegIKSettings::serialize(Archive& archive)
{
	archive(CEREAL_NVP(bodyHeightOffset), CEREAL_NVP(contactOffset), CEREAL_NVP(maxUpCorrection),
		CEREAL_NVP(maxDownCorrection));

	archive(CEREAL_NVP(interpolationEasing));
}

template <class Archive> void VMDLModel::VmdlFootWeightTrack::serialize(Archive& archive)
{
	archive(CEREAL_NVP(animationName), CEREAL_NVP(sampleRate), CEREAL_NVP(weights));
}

template <class Archive> void VMDLModel::VmdlAnimationEditorData::serialize(Archive& archive)
{
	archive(CEREAL_NVP(footWeightTracks));

	archive(CEREAL_NVP(ikContactOffsetTracks));
}

template <class Archive> void VMDLModel::VmdlBoolKeyframe::serialize(Archive& archive)
{
	archive(CEREAL_NVP(seconds), CEREAL_NVP(value));
}

template <class Archive> void VMDLModel::VmdlColliderAnimationTrack::serialize(Archive& archive)
{
	archive(CEREAL_NVP(animationName), CEREAL_NVP(colliderIndex), CEREAL_NVP(keys));
}

template <class Archive> void VMDLModel::VmdlMorphKeyframe::serialize(Archive& archive)
{
	archive(CEREAL_NVP(seconds), CEREAL_NVP(morphIndex));
}

template <class Archive> void VMDLModel::VmdlMorphAnimationTrack::serialize(Archive& archive)
{
	archive(CEREAL_NVP(animationName), CEREAL_NVP(keys));
}

template <class Archive> void VMDLModel::VmdlTrailAnimationTrack::serialize(Archive& archive)
{
	archive(CEREAL_NVP(animationName), CEREAL_NVP(trailIndex), CEREAL_NVP(keys));
}

template <class Archive> void VMDLModel::VmdlTrailData::serialize(Archive& archive)
{
	archive(CEREAL_NVP(trails), CEREAL_NVP(initialActive), CEREAL_NVP(tracks));
}

template <class Archive> void VMDLModel::VmdlParticleEmitter::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(nodeIndex), CEREAL_NVP(texturePath), CEREAL_NVP(columns), CEREAL_NVP(rows),
		CEREAL_NVP(frame), CEREAL_NVP(animated), CEREAL_NVP(animationSpeed), CEREAL_NVP(capacity), CEREAL_NVP(offset),
		CEREAL_NVP(spawnExtents), CEREAL_NVP(velocityMin), CEREAL_NVP(velocityMax), CEREAL_NVP(acceleration),
		CEREAL_NVP(emissionRate), CEREAL_NVP(burstCount), CEREAL_NVP(lifetimeMin), CEREAL_NVP(lifetimeMax),
		CEREAL_NVP(sizeMin), CEREAL_NVP(sizeMax), CEREAL_NVP(color), CEREAL_NVP(fadeInDuration),
		CEREAL_NVP(fadeOutDuration), CEREAL_NVP(localVelocity), CEREAL_NVP(additive));

	archive(CEREAL_NVP(transform), CEREAL_NVP(effectName), CEREAL_NVP(modelDerived), CEREAL_NVP(billboard),
			CEREAL_NVP(rendererType), CEREAL_NVP(parentEmitterIndex), CEREAL_NVP(ribbonRootOffset),
			CEREAL_NVP(ribbonTipOffset), CEREAL_NVP(ribbonLifetime), CEREAL_NVP(ribbonMaxPoints),
			CEREAL_NVP(ribbonTipRatio), CEREAL_NVP(ribbonSampleInterval), CEREAL_NVP(ribbonEndColor));
}

template <class Archive> void VMDLModel::VmdlParticleAnimationTrack::serialize(Archive& archive)
{
	archive(CEREAL_NVP(animationName), CEREAL_NVP(emitterIndex), CEREAL_NVP(keys));
}

template <class Archive> void VMDLModel::VmdlParticleData::serialize(Archive& archive)
{
	archive(CEREAL_NVP(emitters), CEREAL_NVP(initialActive), CEREAL_NVP(tracks));
}

template <class Archive> void VMDLModel::VmdlAnimationControlData::serialize(Archive& archive)
{
	archive(CEREAL_NVP(colliderInitialActive), CEREAL_NVP(colliderTracks), CEREAL_NVP(morphTracks));
}

template <class Archive> void VMDLModel::VmdlSoundSource::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(nodeIndex), CEREAL_NVP(spatial), CEREAL_NVP(volume), CEREAL_NVP(minDistance),
		CEREAL_NVP(maxDistance), CEREAL_NVP(lowPassHz), CEREAL_NVP(farLowPassHz), CEREAL_NVP(reverbMix));

	archive(CEREAL_NVP(transform), CEREAL_NVP(soundPath), CEREAL_NVP(variant), CEREAL_NVP(pitchMin),
			CEREAL_NVP(pitchMax));
}

template <class Archive> void VMDLModel::VmdlSoundSourceBinding::serialize(Archive& archive)
{
	archive(CEREAL_NVP(soundPath), CEREAL_NVP(variant), CEREAL_NVP(pitchMin), CEREAL_NVP(pitchMax));
}

template <class Archive> void VMDLModel::VmdlSoundKeyframe::serialize(Archive& archive)
{
	archive(CEREAL_NVP(seconds), CEREAL_NVP(sourceIndex), CEREAL_NVP(variant), CEREAL_NVP(volume), CEREAL_NVP(pitchMin),
		CEREAL_NVP(pitchMax));
}

template <class Archive> void VMDLModel::VmdlSoundAnimationTrack::serialize(Archive& archive)
{
	archive(CEREAL_NVP(animationName), CEREAL_NVP(keys));
}

template <class Archive> void VMDLModel::VmdlSoundData::serialize(Archive& archive)
{
	archive(CEREAL_NVP(sources), CEREAL_NVP(tracks));
}

template <class Archive> void VMDLModel::VmdlPointLight::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(nodeIndex), CEREAL_NVP(color), CEREAL_NVP(intensity), CEREAL_NVP(range),
		CEREAL_NVP(active), CEREAL_NVP(transform));
}

template <class Archive> void VMDLModel::VmdlLightData::serialize(Archive& archive)
{
	archive(CEREAL_NVP(pointLights));
}

template void VMDLModel::Node::serialize<cereal::BinaryInputArchive>(cereal::BinaryInputArchive&);
template void VMDLModel::Node::serialize<cereal::BinaryOutputArchive>(cereal::BinaryOutputArchive&);
template void Material::serialize<cereal::BinaryInputArchive>(cereal::BinaryInputArchive&);
template void Material::serialize<cereal::BinaryOutputArchive>(cereal::BinaryOutputArchive&);
template void VMDLModel::Vertex::serialize<cereal::BinaryInputArchive>(cereal::BinaryInputArchive&);
template void VMDLModel::Vertex::serialize<cereal::BinaryOutputArchive>(cereal::BinaryOutputArchive&);
template void VMDLModel::Bone::serialize<cereal::BinaryInputArchive>(cereal::BinaryInputArchive&);
template void VMDLModel::Bone::serialize<cereal::BinaryOutputArchive>(cereal::BinaryOutputArchive&);
template void VMDLModel::Mesh::serialize<cereal::BinaryInputArchive>(cereal::BinaryInputArchive&);
template void VMDLModel::Mesh::serialize<cereal::BinaryOutputArchive>(cereal::BinaryOutputArchive&);
template void VMDLModel::VectorKeyframe::serialize<cereal::BinaryInputArchive>(cereal::BinaryInputArchive&);
template void VMDLModel::VectorKeyframe::serialize<cereal::BinaryOutputArchive>(cereal::BinaryOutputArchive&);
template void VMDLModel::QuaternionKeyframe::serialize<cereal::BinaryInputArchive>(cereal::BinaryInputArchive&);
template void VMDLModel::QuaternionKeyframe::serialize<cereal::BinaryOutputArchive>(cereal::BinaryOutputArchive&);
template void VMDLModel::FootIKRange::serialize<cereal::BinaryInputArchive>(cereal::BinaryInputArchive&);
template void VMDLModel::FootIKRange::serialize<cereal::BinaryOutputArchive>(cereal::BinaryOutputArchive&);
template void VMDLModel::NodeAnim::serialize<cereal::BinaryInputArchive>(cereal::BinaryInputArchive&);
template void VMDLModel::NodeAnim::serialize<cereal::BinaryOutputArchive>(cereal::BinaryOutputArchive&);
template void VMDLModel::Animation::serialize<cereal::BinaryInputArchive>(cereal::BinaryInputArchive&);
template void VMDLModel::Animation::serialize<cereal::BinaryOutputArchive>(cereal::BinaryOutputArchive&);

template <class Archive> void VMDLModel::VmdlCameraShake::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(nodeIndex), CEREAL_NVP(range), CEREAL_NVP(distanceAttenuation),
		CEREAL_NVP(duration), CEREAL_NVP(intensity), CEREAL_NVP(transform));
}

template <class Archive> void VMDLModel::VmdlRadialBlur::serialize(Archive& archive)
{
	archive(CEREAL_NVP(name), CEREAL_NVP(nodeIndex), CEREAL_NVP(range), CEREAL_NVP(distanceAttenuation),
		CEREAL_NVP(duration), CEREAL_NVP(power), CEREAL_NVP(attackRate), CEREAL_NVP(transform));
}

template <class Archive> void VMDLModel::VmdlPresentationKeyframe::serialize(Archive& archive)
{
	archive(CEREAL_NVP(seconds), CEREAL_NVP(componentIndex));
}

template <class Archive> void VMDLModel::VmdlPresentationAnimationTrack::serialize(Archive& archive)
{
	archive(CEREAL_NVP(animationName), CEREAL_NVP(keys));
}

template <class Archive> void VMDLModel::VmdlPresentationData::serialize(Archive& archive)
{
	archive(
		CEREAL_NVP(cameraShakes), CEREAL_NVP(radialBlurs), CEREAL_NVP(cameraShakeTracks), CEREAL_NVP(radialBlurTracks));
}

template void VMDLModel::Node::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlComponentTransform::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlComponentTransformData::serialize<SerialData>(SerialData&);

template void Material::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlMaterialData::serialize<SerialData>(SerialData&);

template void VMDLModel::Vertex::serialize<SerialData>(SerialData&);

template void VMDLModel::Bone::serialize<SerialData>(SerialData&);

template void VMDLModel::Mesh::serialize<SerialData>(SerialData&);

template void VMDLModel::VectorKeyframe::serialize<SerialData>(SerialData&);

template void VMDLModel::QuaternionKeyframe::serialize<SerialData>(SerialData&);

template void VMDLModel::FootIKRange::serialize<SerialData>(SerialData&);

template void VMDLModel::NodeAnim::serialize<SerialData>(SerialData&);

template void VMDLModel::Animation::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlRigidBody::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlCollider::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlSpring::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlSpringCollider::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlMorph::serialize<SerialData>(SerialData&);

template void VMDLModel::ExternalMeshGroup::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlTrail::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlExtensionData::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlIKLeg::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlIKSettings::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlIKPole::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlIKRaySettings::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlMultiLegIKSettings::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlFootWeightTrack::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlAnimationEditorData::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlBoolKeyframe::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlColliderAnimationTrack::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlMorphKeyframe::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlMorphAnimationTrack::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlTrailAnimationTrack::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlTrailData::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlParticleEmitter::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlParticleAnimationTrack::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlParticleData::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlAnimationControlData::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlSoundSource::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlSoundSourceBinding::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlSoundKeyframe::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlSoundAnimationTrack::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlSoundData::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlPointLight::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlLightData::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlCameraShake::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlRadialBlur::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlPresentationKeyframe::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlPresentationAnimationTrack::serialize<SerialData>(SerialData&);

template void VMDLModel::VmdlPresentationData::serialize<SerialData>(SerialData&);

