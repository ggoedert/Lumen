//==============================================================================================================================================================================
/// \file
/// \brief     Camera interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lComponent.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Camera);
    CLASS_WEAK_PTR_DEF(Camera);

    /// Camera class
    class Camera : public Component
    {
        CLASS_NO_DEFAULT_CTOR(Camera);
        CLASS_NO_COPY_MOVE(Camera);
        COMPONENT_TYPEINFO;

    public:
        /// serialize
        void Serialize(Serialized::Type &out, bool packed) const override;

        /// deserialize
        void Deserialize(const Serialized::Type &in, bool packed) override;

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

#ifdef EDITOR
        /// get the properties the editor shows
        void GetEditorProperties(EditorProperties &properties) const override;

        /// apply a property that was changed in the editor
        bool SetEditorProperty(const EditorProperty &property) override;
#endif

    private:
        /// run component, posts the camera of the frame
        void Run() override;

        /// constructs a camera with a background color
        explicit Camera(const EngineWeakPtr &engine, const EntityWeakPtr &entity);

        /// creates a smart pointer version of the camera component
        static ComponentPtr MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
