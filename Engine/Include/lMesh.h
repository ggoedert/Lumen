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
#include <optional>
#include <string>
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
        /// kind of data a vertex has, each one an array of the data of a mesh, a mesh has the position and any of the others
        enum class Channel
        {
            Position, ///< position, always there
            Normal,   ///< normal, of unit length
            Tangent,  ///< tangent, of unit length, its w the handedness of the bitangent (1 or -1), as in glTF
            Color,    ///< linear RGBA color
            UV0,      ///< first texture coordinates
            UV1       ///< second texture coordinates (the occlusion of a glTF material often uses them)
        };

        /// number of channels
        static constexpr size_t ChannelCount = 6;

        /// part of a mesh drawn with one material, a range of its indices, the material of a renderer with the same index draws it
        struct SubMesh
        {
            /// first index
            uint32_t mIndexStart = 0;

            /// number of indices, three per triangle
            uint32_t mIndexCount = 0;

            /// name, the one of the material the source gives the part
            std::string mName;

            /// key of the material the source gives the part in the package of the mesh ("Material/Yellow_Rubber"), empty for none
            std::string mMaterial;
        };

        /// geometry of a mesh, a list of triangles, each one three indices into the vertices with its front face clockwise, in the left handed space of the
        /// engine with the origin of the texture coordinates at the top left; a vertex is an index into the channels, each one empty when the mesh does not have
        /// it or with one value per position
        struct Data
        {
            /// positions, one per vertex
            std::vector<Math::Vector3> mPositions;

            /// normals, of unit length, empty or one per vertex
            std::vector<Math::Vector3> mNormals;

            /// tangents, of unit length, their w the handedness of the bitangent, empty or one per vertex
            std::vector<Math::Vector4> mTangents;

            /// linear RGBA colors, empty or one per vertex
            std::vector<Math::Vector4> mColors;

            /// first texture coordinates, empty or one per vertex
            std::vector<Math::Vector2> mUV0;

            /// second texture coordinates, empty or one per vertex
            std::vector<Math::Vector2> mUV1;

            /// indices, three per triangle
            std::vector<uint32_t> mIndices;

            /// parts, in order and each a range of the indices, none is one part with every index
            std::vector<SubMesh> mSubMeshes;

            /// number of vertices, the number of positions
            [[nodiscard]] size_t VertexCount() const { return mPositions.size(); }

            /// whether the mesh has a channel, the position always once it has vertices
            [[nodiscard]] bool Has(Channel channel) const;

            /// add a vertex with a position, a normal and its first texture coordinates, for a mesh that has those three channels only
            void AddVertex(const Math::Vector3 &position, const Math::Vector3 &normal, const Math::Vector2 &uv);
        };

        /// name of a channel, "Position", "Normal", "Tangent", "Color", "UV0" or "UV1"
        [[nodiscard]] static const char *ChannelName(Channel channel);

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

        /// push the geometry, the mesh keeps it and the platform reads it when it builds the mesh, throws when a channel has not one value per position, a sub-mesh
        /// is outside the indices, or the platform can not create it
        void PushMeshData(Data &&data);

        /// get the geometry, empty until it is pushed
        [[nodiscard]] const Data &GetMeshData() const;

        /// get the box of the vertices, in the space of the mesh, empty until the geometry is pushed
        [[nodiscard]] const Math::Bounds &GetBounds() const;

        /// number of parts, at least 1 once the geometry is pushed (a mesh without sub-meshes is one part)
        [[nodiscard]] size_t SubMeshCount() const;

        /// part with an index, the whole mesh for part 0 of a mesh without sub-meshes, none past the last part
        [[nodiscard]] std::optional<SubMesh> GetSubMesh(size_t index) const;

    private:
        /// constructs a mesh
        explicit Mesh(const EngineWeakPtr &engine, const std::filesystem::path &path);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
