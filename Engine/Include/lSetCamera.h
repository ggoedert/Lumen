//==============================================================================================================================================================================
/// \file
/// \brief     SetCamera interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lMath.h"
#include "lRenderCommand.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_UNIQUE_PTR_DEF(SetCamera);

    /// SetCamera class, the frame is drawn from the first camera posted for it
    class SetCamera : public RenderCommand
    {
        CLASS_NO_DEFAULT_CTOR(SetCamera);
        OBJECT_TYPEINFO;

    public:
        /// construct unique pointer
        static SetCameraUniquePtr MakeUniquePtr(const Math::Matrix44 &world, float fieldOfView, float nearPlane, float farPlane, const Math::Vector4 &backgroundColor)
        {
            return SetCameraUniquePtr(new SetCamera(world, fieldOfView, nearPlane, farPlane, backgroundColor));
        };

        /// destroys set camera
        ~SetCamera() override = default;

        /// world matrix of the camera, it looks along its z axis
        Math::Matrix44 mWorld;

        /// vertical field of view, in degrees
        float mFieldOfView;

        /// distance of the near plane
        float mNearPlane;

        /// distance of the far plane
        float mFarPlane;

        /// color the frame is cleared with
        Math::Vector4 mBackgroundColor;

    private:
        /// constructor
        explicit SetCamera(const Math::Matrix44 &world, float fieldOfView, float nearPlane, float farPlane, const Math::Vector4 &backgroundColor) :
            RenderCommand(Type()), mWorld(world), mFieldOfView(fieldOfView), mNearPlane(nearPlane), mFarPlane(farPlane), mBackgroundColor(backgroundColor) {}
    };
}
