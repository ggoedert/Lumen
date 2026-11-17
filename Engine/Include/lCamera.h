//==============================================================================================================================================================================
/// \file
/// \brief     Camera interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lComponent.h"
#include "lCameraBase.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Camera);
    CLASS_WEAK_PTR_DEF(Camera);

    /// Camera class, the camera of the game: a component, it is where its entity is, and the view of the game is drawn from it
    class Camera : public Component, public CameraBase
    {
        CLASS_NO_DEFAULT_CTOR(Camera);
        CLASS_NO_COPY_MOVE(Camera);
        COMPONENT_TYPEINFO;

    public:
        /// serialize
        void Serialize(Serialized::Type &out, bool packed) const override;

        /// deserialize
        void Deserialize(const Serialized::Type &in, bool packed) override;

        /// get the world matrix of the camera, the one of its entity
        void GetWorldMatrix(Math::Matrix44 &world) const override;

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
