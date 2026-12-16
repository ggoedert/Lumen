//==============================================================================================================================================================================
/// \file
/// \brief     Editor Camera
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorCamera.h"

/// \cond
#include <algorithm>
#include <cmath>
/// \endcond

using namespace Lumen;

/// largest pitch, in degrees, short of straight up and straight down
static constexpr float cMaxPitch = 89.f;

/// EditorCamera::Impl class, the position and the direction
class EditorCamera::Impl
{
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class EditorCamera;

public:
    /// constructs the place of an editor camera
    explicit Impl(const Math::Vector3 &position) : mPosition(position) {}

private:
    /// position
    Math::Vector3 mPosition;

    /// angle about the y axis, in degrees
    float mYaw = 0.f;

    /// angle about the x axis, in degrees
    float mPitch = 0.f;
};

/// constructs an editor camera, above and behind the origin of the world, looking at it
EditorCamera::EditorCamera() : mImpl(Impl::MakeUniquePtr(Math::Vector3(0.f, 2.f, -10.f)))
{
    SetBackgroundColor(Math::Vector4(0.2f, 0.2f, 0.2f, 1.f));
    SetDirection(0.f, Math::ToDegrees(std::atan2(2.f, 10.f)));
}

/// destroys editor camera
EditorCamera::~EditorCamera() = default;

/// get the world matrix of the camera, from its position and direction
void EditorCamera::GetWorldMatrix(Math::Matrix44 &world) const
{
    // the matrices are for row vectors, the one on the left is applied first, the same as a transform without scale
    Math::Float44 rotation = Math::Matrix44::FromQuaternion(Math::Quaternion::FromYawPitchRoll(mImpl->mYaw, mImpl->mPitch, 0.f));
    Math::Float44 translation = Math::Matrix44::Translation(mImpl->mPosition);
    world = rotation * translation;
}

/// get the position
const Math::Vector3 &EditorCamera::GetPosition() const
{
    return mImpl->mPosition;
}

/// set the position
void EditorCamera::SetPosition(const Math::Vector3 &position)
{
    mImpl->mPosition = position;
}

/// get the direction
void EditorCamera::GetDirection(float &yaw, float &pitch) const
{
    yaw = mImpl->mYaw;
    pitch = mImpl->mPitch;
}

/// set the direction, the yaw is kept within a turn, the pitch short of straight up and straight down
void EditorCamera::SetDirection(float yaw, float pitch)
{
    mImpl->mYaw = std::fmod(yaw, 360.f);
    mImpl->mPitch = std::clamp(pitch, -cMaxPitch, cMaxPitch);
}

/// set the direction exactly, straight up and straight down included, for the views along an axis
void EditorCamera::SetAxisDirection(float yaw, float pitch)
{
    mImpl->mYaw = std::fmod(yaw, 360.f);
    mImpl->mPitch = std::clamp(pitch, -90.f, 90.f);
}

/// turn the camera, in degrees, to the right and down
void EditorCamera::Turn(float yaw, float pitch)
{
    SetDirection(mImpl->mYaw + yaw, mImpl->mPitch + pitch);
}

/// move the camera along its own axes: to its right, up and forward
void EditorCamera::Move(const Math::Vector3 &offset)
{
    // the rows of the world matrix are the three axes of the camera
    Math::Matrix44 world;
    GetWorldMatrix(world);
    mImpl->mPosition.x += world(0, 0) * offset.x + world(1, 0) * offset.y + world(2, 0) * offset.z;
    mImpl->mPosition.y += world(0, 1) * offset.x + world(1, 1) * offset.y + world(2, 1) * offset.z;
    mImpl->mPosition.z += world(0, 2) * offset.x + world(1, 2) * offset.y + world(2, 2) * offset.z;
}
#endif
