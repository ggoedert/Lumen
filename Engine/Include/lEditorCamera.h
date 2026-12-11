//==============================================================================================================================================================================
/// \file
/// \brief     Editor Camera interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lCameraBase.h"

/// Lumen namespace
namespace Lumen
{
    /// EditorCamera class, camera of an editor Scene panel, not an entity component (so not in the hierarchy, scene file or game build); the panel moves and turns it
    class EditorCamera : public CameraBase
    {
        CLASS_NO_COPY_MOVE(EditorCamera);

    public:
        /// constructs an editor camera, above and behind the origin of the world, looking at it
        explicit EditorCamera();

        /// destroys editor camera
        ~EditorCamera() override = default;

        /// get the world matrix of the camera, from its position and direction
        void GetWorldMatrix(Math::Matrix44 &world) const override;

        /// get the position
        [[nodiscard]] const Math::Vector3 &GetPosition() const;

        /// set the position
        void SetPosition(const Math::Vector3 &position);

        /// get the direction, the angles in degrees about the y axis (yaw, to the right) and the x axis (pitch, down)
        void GetDirection(float &yaw, float &pitch) const;

        /// set the direction, the pitch stays short of straight up and straight down
        void SetDirection(float yaw, float pitch);

        /// set the direction exactly, straight up and straight down included, for the views along an axis
        void SetAxisDirection(float yaw, float pitch);

        /// turn the camera, in degrees, to the right and down
        void Turn(float yaw, float pitch);

        /// move the camera along its own axes: to its right, up and forward
        void Move(const Math::Vector3 &offset);

    private:
        /// position
        Math::Vector3 mPosition;

        /// angle about the y axis, in degrees
        float mYaw = 0.f;

        /// angle about the x axis, in degrees
        float mPitch = 0.f;
    };
}
#endif
