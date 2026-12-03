//==============================================================================================================================================================================
/// \file
/// \brief     Renderer interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lComponent.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Renderer);
    CLASS_WEAK_PTR_DEF(Renderer);

    /// Renderer class
    class Renderer : public Component
    {
        CLASS_NO_DEFAULT_CTOR(Renderer);
        CLASS_NO_COPY_MOVE(Renderer);
        COMPONENT_TYPEINFO;

    public:
        /// serialize
        void Serialize(Serialized::Type &out, bool packed) const override;

        /// deserialize
        void Deserialize(const Serialized::Type &in, bool packed) override;

        /// render
        void Render();

#ifdef EDITOR
        /// get the properties the editor shows
        void GetEditorProperties(EditorProperties &properties) const override;

        /// apply a property that was changed in the editor
        bool SetEditorProperty(const EditorProperty &property) override;

        /// fit the materials to a mesh of a number of sub-meshes, when the mesh of the geometry is changed in the editor: the ones past it are
        /// dropped and the missing ones are the last material, which drew them
        void FitMaterials(size_t subMeshCount);
#endif

    private:
        /// constructs a renderer with an material
        explicit Renderer(const EngineWeakPtr &engine, const EntityWeakPtr &entity);

        /// creates a smart pointer version of the renderer component
        static ComponentPtr MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
