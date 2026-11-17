//==============================================================================================================================================================================
/// \file
/// \brief     Camera base interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lId.h"
#include "lMath.h"
#include "lSerializedData.h"
#include "lEditorProperty.h"

/// Lumen namespace
namespace Lumen
{
    class Engine;

    /// CameraBase class, what the camera of a game and the camera of an editor panel share: how a view is projected and cleared, and how
    /// it is posted to be drawn, a camera adds where it is, its world matrix
    class CameraBase
    {
        CLASS_NO_COPY_MOVE(CameraBase);

    public:
        /// get the world matrix of the camera, it looks along its z axis
        virtual void GetWorldMatrix(Math::Matrix44 &world) const = 0;

        /// post the camera of a render view, the view is drawn from it in the frame that is drawn next
        void Post(Engine &engine, Id::Type viewId) const;

        /// get the camera's background color
        [[nodiscard]] const Math::Vector4 &GetBackgroundColor() const;

        /// set the camera's background color
        void SetBackgroundColor(const Math::Vector4 &backgroundColor);

        /// get the vertical field of view, in degrees
        [[nodiscard]] float GetFieldOfView() const;

        /// set the vertical field of view, in degrees
        void SetFieldOfView(float fieldOfView);

        /// get the distance of the near plane
        [[nodiscard]] float GetNearPlane() const;

        /// get the distance of the far plane
        [[nodiscard]] float GetFarPlane() const;

        /// set the distances of the near and far planes
        void SetPlanes(float nearPlane, float farPlane);

    protected:
        /// constructs a camera base
        explicit CameraBase() = default;

        /// destroys camera base
        virtual ~CameraBase() = default;

        /// serialize the background color and the projection, only what differs from the defaults
        void SerializeCamera(Serialized::Type &out, bool packed) const;

        /// deserialize the background color and the projection, what is not there gets its default
        void DeserializeCamera(const Serialized::Type &in, bool packed);

#ifdef EDITOR
        /// get the properties the editor shows, the background color and the projection
        void GetCameraProperties(EditorProperties &properties) const;

        /// apply a property that was changed in the editor, a value that gives no projection is not taken
        bool SetCameraProperty(const EditorProperty &property);
#endif

    private:
        /// default vertical field of view, in degrees
        static constexpr float cDefaultFieldOfView = 45.f;

        /// default distance of the near plane
        static constexpr float cDefaultNearPlane = 0.1f;

        /// default distance of the far plane
        static constexpr float cDefaultFarPlane = 1000.f;

        /// background color
        Math::Vector4 mBackgroundColor;

        /// vertical field of view, in degrees
        float mFieldOfView = cDefaultFieldOfView;

        /// distance of the near plane
        float mNearPlane = cDefaultNearPlane;

        /// distance of the far plane
        float mFarPlane = cDefaultFarPlane;
    };
}
