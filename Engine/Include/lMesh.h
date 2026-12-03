//==============================================================================================================================================================================
/// \file
/// \brief     Mesh interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lId.h"
#include "lExpected.h"
#include "lAsset.h"
#include "lMath.h"

/// \cond
#include <cstdint>
#include <vector>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    CLASS_WEAK_PTR_DEF(Engine);
    CLASS_PTR_DEF(Mesh);
    CLASS_WEAK_PTR_DEF(Mesh);

    /// Mesh class
    class Mesh : public Asset, public std::enable_shared_from_this<Mesh>
    {
        CLASS_NO_DEFAULT_CTOR(Mesh);
        CLASS_NO_COPY_MOVE(Mesh);
        OBJECT_TYPEINFO;

    public:
        /// vertex of a mesh, in the left handed space of the engine, with the origin of the texture coordinates at the top left
        struct Vertex
        {
            /// position
            Math::Vector3 mPosition;

            /// normal, of unit length
            Math::Vector3 mNormal;

            /// texture coordinates
            Math::Vector2 mUV;
        };

        /// geometry of a mesh, a list of triangles, each one three indices into the vertices with its front face clockwise
        struct Data
        {
            /// vertices
            std::vector<Vertex> mVertices;

            /// indices, three per triangle
            std::vector<uint32_t> mIndices;
        };

        /// destroys mesh
        ~Mesh() override;

        /// creates a smart pointer version of the mesh asset, it has no geometry until its data is pushed
        static AssetPtr MakePtr(EngineWeakPtr &engine, const std::filesystem::path &path);

        /// register mesh name / path
        static void Register(std::string_view name, std::string_view path);

        /// find mesh path from name
        static Expected<std::string_view> Find(std::string_view name);

        /// meshs are shared between all users of the same path
        [[nodiscard]] bool Shareable() const override;

        /// meshs are cached in the Library
        [[nodiscard]] bool SupportsLibrary() const override;

#ifdef EDITOR
        /// stamp an import of the mesh would have now, from the importer of its path and the meta of its asset info
        [[nodiscard]] Hash ImportStamp() const override;

        /// list the size of the geometry for the editor, read only, a mesh has nothing to edit
        void GetEditorProperties(EditorProperties &properties) const override;
#endif

        /// serialize the geometry, throws when the mesh has none
        void Serialize(Serialized::Type &out, bool packed) const override;

        /// deserialize the geometry and push it, throws on bad data
        void Deserialize(const Serialized::Type &in, bool packed) override;

        /// save a mesh, a mesh has no source to write
        bool Save() const override;

        /// load a mesh, it imports the source with the importer of its path and the meta of its asset info, a game build never imports
        bool Load() override;

        /// release a mesh
        void Release() override;

        /// get mesh id, Id::Invalid until the data is pushed
        [[nodiscard]] Id::Type GetMeshId();

        /// push the geometry, the mesh keeps it and the platform reads it when it builds the mesh, throws when the platform can not create it
        void PushMeshData(Data &&data);

        /// get the geometry, empty until it is pushed
        [[nodiscard]] const Data &GetMeshData() const;

    private:
        /// constructs a mesh
        explicit Mesh(const EngineWeakPtr &engine, const std::filesystem::path &path);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
