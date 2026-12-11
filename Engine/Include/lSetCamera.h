//==============================================================================================================================================================================
/// \file
/// \brief     SetCamera interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lId.h"
#include "lMath.h"
#include "lRenderCommand.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_UNIQUE_PTR_DEF(SetCamera);

    /// SetCamera class, a render view is drawn from the first camera posted for it in the frame
    class SetCamera : public RenderCommand
    {
        CLASS_NO_DEFAULT_CTOR(SetCamera);
        OBJECT_TYPEINFO;

    public:
        /// construct unique pointer
        static SetCameraUniquePtr MakeUniquePtr(Id::Type viewId, const Math::Matrix44 &world, float fieldOfView, float nearPlane, float farPlane,
            const Math::Vector4 &backgroundColor, float orthographicSize = 0.f)
        {
            return SetCameraUniquePtr(new SetCamera(viewId, world, fieldOfView, nearPlane, farPlane, backgroundColor, orthographicSize));
        };

        /// destroys set camera
        ~SetCamera() override = default;

        /// render view the camera is for, Engine::cGameView is the view of the game
        Id::Type mViewId;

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

        /// half the height of the view in the world for an orthographic projection, 0 for a perspective one from the field of view
        float mOrthographicSize;

    private:
        /// constructor
        explicit SetCamera(Id::Type viewId, const Math::Matrix44 &world, float fieldOfView, float nearPlane, float farPlane, const Math::Vector4 &backgroundColor,
            float orthographicSize) :
            RenderCommand(Type()), mViewId(viewId), mWorld(world), mFieldOfView(fieldOfView), mNearPlane(nearPlane), mFarPlane(farPlane),
            mBackgroundColor(backgroundColor), mOrthographicSize(orthographicSize) {}
    };
}
