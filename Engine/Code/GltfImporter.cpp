//==============================================================================================================================================================================
/// \file
/// \brief     glTF importer, the meshes of glTF 2.0 files read with cgltf, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lMeshImporter.h"
#include "lGltfLib.h"
#include "lFileSystem.h"
#include "lDebugLog.h"

/// \cond
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <format>
#include <memory>
#include <string>
#include <vector>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// the required extensions that store the geometry in a form the importer can not read: compressed buffers cgltf does not decode, any
    /// other required extension (lights, materials, textures, quantization that cgltf_accessor_unpack_floats reads) leaves the geometry as it is
    static constexpr const char *cGltfGeometryCompressions[] = { "KHR_draco_mesh_compression", "EXT_meshopt_compression", "KHR_meshopt_compression" };

    /// whether a required extension stores the geometry in a compressed form
    static bool IsGltfGeometryCompression(const char *extension)
    {
        for (const char *compression : cGltfGeometryCompressions)
        {
            if (std::strcmp(extension, compression) == 0)
            {
                return true;
            }
        }
        return false;
    }

    /// read a file for cgltf through the file systems, the glTF file and the buffers it refers to
    static cgltf_result GltfRead(const cgltf_memory_options *memory, const cgltf_file_options *, const char *path, cgltf_size *size, void **data)
    {
        const std::filesystem::path filePath(path);
        const FileSystem::FileAttributes attributes = FileSystem::GetAttributes(filePath);
        if (!attributes.mFlags.Has(FileSystem::Flag::File))
        {
            return cgltf_result_file_not_found;
        }
        const size_t fileSize = attributes.mSize;
        if (fileSize == 0)
        {
            return cgltf_result_data_too_short;
        }
        const Id::Type file = FileSystem::Open(filePath, false, true);
        if (file == Id::Invalid)
        {
            return cgltf_result_file_not_found;
        }

        // the memory functions of cgltf release the data, malloc when it has none
        void *buffer = memory->alloc_func ? memory->alloc_func(memory->user_data, fileSize) : std::malloc(fileSize);
        if (!buffer)
        {
            FileSystem::Close(file);
            return cgltf_result_out_of_memory;
        }
        const size_t read = FileSystem::ReadBytes(file, buffer, fileSize);
        FileSystem::Close(file);
        if (read != fileSize)
        {
            memory->free_func ? memory->free_func(memory->user_data, buffer) : std::free(buffer);
            return cgltf_result_io_error;
        }
        *size = fileSize;
        *data = buffer;
        return cgltf_result_success;
    }

    /// release a file read by GltfRead
    static void GltfRelease(const cgltf_memory_options *memory, const cgltf_file_options *, void *data)
    {
        memory->free_func ? memory->free_func(memory->user_data, data) : std::free(data);
    }

    /// text of a cgltf result
    static const char *GltfResultText(cgltf_result result)
    {
        switch (result)
        {
        case cgltf_result_data_too_short: return "the data is too short";
        case cgltf_result_unknown_format: return "the format is unknown";
        case cgltf_result_invalid_json: return "the JSON is invalid";
        case cgltf_result_invalid_gltf: return "the glTF is invalid";
        case cgltf_result_invalid_options: return "the options are invalid";
        case cgltf_result_file_not_found: return "a file was not found";
        case cgltf_result_io_error: return "a file could not be read";
        case cgltf_result_out_of_memory: return "out of memory";
        case cgltf_result_legacy_gltf: return "it is glTF 1.0, only 2.0 is supported";
        default: return "unknown error";
        }
    }

    /// builds one mesh from the primitives of the meshes the nodes place
    class GltfMeshBuilder
    {
    public:
        /// constructs a builder, the scale applies to every position
        explicit GltfMeshBuilder(float scale) : mScale(scale) {}

        /// add the primitives of a mesh, transformed by a column major matrix
        void AddMesh(const cgltf_mesh &mesh, const float *matrix)
        {
            for (cgltf_size primitive = 0; primitive < mesh.primitives_count; primitive++)
            {
                AddPrimitive(mesh.primitives[primitive], matrix);
            }
        }

        /// add a node, the mesh it places and its children
        void AddNode(const cgltf_node &node)
        {
            if (node.mesh)
            {
                float matrix[16];
                cgltf_node_transform_world(&node, matrix);
                AddMesh(*node.mesh, matrix);
            }
            for (cgltf_size child = 0; child < node.children_count; child++)
            {
                AddNode(*node.children[child]);
            }
        }

        /// log what was skipped, once per file
        void LogSkipped(const std::string &path) const
        {
            if (mSkippedModes > 0)
            {
                DebugLog::Warning("{}: {} primitives are not triangles and were skipped", path, mSkippedModes);
            }
            if (mSkippedBroken > 0)
            {
                DebugLog::Warning("{}: {} primitives have no positions or unreadable data and were skipped", path, mSkippedBroken);
            }
        }

        /// the mesh built
        Mesh::Data mData;

    private:
        /// accessor of an attribute of a primitive, the first set of its kind, nullptr when it has none or it does not have the count
        static const cgltf_accessor *FindAttribute(const cgltf_primitive &primitive, cgltf_attribute_type type, cgltf_size count)
        {
            for (cgltf_size attribute = 0; attribute < primitive.attributes_count; attribute++)
            {
                const cgltf_attribute &candidate = primitive.attributes[attribute];
                if ((candidate.type == type) && (candidate.index == 0) && candidate.data && ((count == 0) || (candidate.data->count == count)))
                {
                    return candidate.data;
                }
            }
            return nullptr;
        }

        /// read the floats of an accessor, false when they are not all there
        static bool ReadFloats(const cgltf_accessor &accessor, cgltf_size components, std::vector<float> &out)
        {
            out.resize(accessor.count * components);
            return (cgltf_num_components(accessor.type) == components) &&
                (cgltf_accessor_unpack_floats(&accessor, out.data(), out.size()) == out.size());
        }

        /// add a primitive, transformed by a column major matrix, then turned into the left handed space of the engine
        void AddPrimitive(const cgltf_primitive &primitive, const float *m)
        {
            if (primitive.type != cgltf_primitive_type_triangles)
            {
                mSkippedModes++;
                return;
            }
            const cgltf_accessor *positionAccessor = FindAttribute(primitive, cgltf_attribute_type_position, 0);
            if (!positionAccessor)
            {
                mSkippedBroken++;
                return;
            }
            const cgltf_size count = positionAccessor->count;
            const cgltf_accessor *normalAccessor = FindAttribute(primitive, cgltf_attribute_type_normal, count);
            const cgltf_accessor *uvAccessor = FindAttribute(primitive, cgltf_attribute_type_texcoord, count);

            std::vector<float> positions;
            std::vector<float> normals;
            std::vector<float> uvs;
            if (!ReadFloats(*positionAccessor, 3, positions) || (normalAccessor && !ReadFloats(*normalAccessor, 3, normals)) ||
                (uvAccessor && !ReadFloats(*uvAccessor, 2, uvs)))
            {
                mSkippedBroken++;
                return;
            }

            // the triangles, whole ones only
            std::vector<uint32_t> indices;
            if (primitive.indices)
            {
                indices.resize(primitive.indices->count - (primitive.indices->count % 3));
                for (cgltf_size index = 0; index < indices.size(); index++)
                {
                    indices[index] = static_cast<uint32_t>(cgltf_accessor_read_index(primitive.indices, index));
                    if (indices[index] >= count)
                    {
                        mSkippedBroken++;
                        return;
                    }
                }
            }
            else
            {
                indices.resize(count - (count % 3));
                for (cgltf_size index = 0; index < indices.size(); index++)
                {
                    indices[index] = static_cast<uint32_t>(index);
                }
            }
            if (indices.empty())
            {
                return;
            }

            // the normals turn with the cofactors of the matrix, its inverse transpose times its determinant, the sign of the determinant
            // keeps them outside, and it also says the winding: glTF reverses it for a mirroring transform
            const float a00 = m[0], a01 = m[4], a02 = m[8];
            const float a10 = m[1], a11 = m[5], a12 = m[9];
            const float a20 = m[2], a21 = m[6], a22 = m[10];
            const float c00 = a11 * a22 - a12 * a21, c01 = a12 * a20 - a10 * a22, c02 = a10 * a21 - a11 * a20;
            const float c10 = a02 * a21 - a01 * a22, c11 = a00 * a22 - a02 * a20, c12 = a01 * a20 - a00 * a21;
            const float c20 = a01 * a12 - a02 * a11, c21 = a02 * a10 - a00 * a12, c22 = a00 * a11 - a01 * a10;
            const float determinant = a00 * c00 + a01 * c01 + a02 * c02;
            const float side = (determinant < 0.f) ? -1.f : 1.f;

            // the vertices in the space of the file, transformed and scaled
            const size_t base = mData.mVertices.size();
            for (cgltf_size vertex = 0; vertex < count; vertex++)
            {
                const float *p = &positions[vertex * 3];
                Mesh::Vertex out;
                out.mPosition = Math::Vector3((m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12]) * mScale,
                    (m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13]) * mScale, (m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]) * mScale);
                if (!normals.empty())
                {
                    const float *n = &normals[vertex * 3];
                    out.mNormal = Math::Vector3((c00 * n[0] + c01 * n[1] + c02 * n[2]) * side, (c10 * n[0] + c11 * n[1] + c12 * n[2]) * side,
                        (c20 * n[0] + c21 * n[1] + c22 * n[2]) * side);
                }
                if (!uvs.empty())
                {
                    out.mUV = Math::Vector2(uvs[vertex * 2], uvs[vertex * 2 + 1]);
                }
                mData.mVertices.push_back(out);
            }

            // a primitive without normals gets smooth ones, the sum of the normals of its triangles weighted by their area (the length of
            // their cross product), its front faces are counterclockwise
            if (normals.empty())
            {
                for (size_t triangle = 0; triangle < indices.size(); triangle += 3)
                {
                    Mesh::Vertex &v0 = mData.mVertices[base + indices[triangle]];
                    Mesh::Vertex &v1 = mData.mVertices[base + indices[triangle + 1]];
                    Mesh::Vertex &v2 = mData.mVertices[base + indices[triangle + 2]];
                    const float e1x = v1.mPosition.x - v0.mPosition.x, e1y = v1.mPosition.y - v0.mPosition.y, e1z = v1.mPosition.z - v0.mPosition.z;
                    const float e2x = v2.mPosition.x - v0.mPosition.x, e2y = v2.mPosition.y - v0.mPosition.y, e2z = v2.mPosition.z - v0.mPosition.z;
                    const Math::Vector3 face((e1y * e2z - e1z * e2y) * side, (e1z * e2x - e1x * e2z) * side, (e1x * e2y - e1y * e2x) * side);
                    for (Mesh::Vertex *v : { &v0, &v1, &v2 })
                    {
                        v->mNormal = Math::Vector3(v->mNormal.x + face.x, v->mNormal.y + face.y, v->mNormal.z + face.z);
                    }
                }
            }

            // into the left handed space of the engine: the z axis is mirrored, with unit normals
            for (size_t vertex = base; vertex < mData.mVertices.size(); vertex++)
            {
                Mesh::Vertex &v = mData.mVertices[vertex];
                v.mPosition.z = -v.mPosition.z;
                const float length = std::sqrt(v.mNormal.x * v.mNormal.x + v.mNormal.y * v.mNormal.y + v.mNormal.z * v.mNormal.z);
                v.mNormal = (length > 0.f) ? Math::Vector3(v.mNormal.x / length, v.mNormal.y / length, -v.mNormal.z / length) : Math::Vector3(0.f, 1.f, 0.f);
            }

            // the mirror turns the counterclockwise front faces of glTF into the clockwise ones of the engine, so two indices swap, except for
            // a mirroring transform whose faces glTF already reversed
            const bool swap = (determinant >= 0.f);
            for (size_t triangle = 0; triangle < indices.size(); triangle += 3)
            {
                const uint32_t i0 = static_cast<uint32_t>(base) + indices[triangle];
                const uint32_t i1 = static_cast<uint32_t>(base) + indices[triangle + 1];
                const uint32_t i2 = static_cast<uint32_t>(base) + indices[triangle + 2];
                mData.mIndices.insert(mData.mIndices.end(), { i0, swap ? i2 : i1, swap ? i1 : i2 });
            }
        }

        /// scale of every position
        float mScale;

        /// primitives skipped because they are not triangles
        size_t mSkippedModes = 0;

        /// primitives skipped because they have no positions or unreadable data
        size_t mSkippedBroken = 0;
    };
}

//==============================================================================================================================================================================

/// import every mesh the default scene of the file places, each with its node transform, as one mesh in the left handed space of the engine
Expected<Mesh::Data> GltfImporter::Import(const std::filesystem::path &path, const Serialized::Type &settings)
{
    const std::string pathString = path.generic_string();

    // every file goes through the file systems, cgltf never opens one itself
    cgltf_options options = {};
    options.file.read = &Hidden::GltfRead;
    options.file.release = &Hidden::GltfRelease;

    cgltf_data *parsed = nullptr;
    cgltf_result result = cgltf_parse_file(&options, pathString.c_str(), &parsed);
    std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(parsed, &cgltf_free);
    if (result != cgltf_result_success)
    {
        return Expected<Mesh::Data>::Unexpected(std::format("Unable to parse {}, {}", pathString, Hidden::GltfResultText(result)));
    }
    // only a compressed geometry can not be read, the other required extensions are about what the mesh importer ignores (lights, materials)
    for (cgltf_size extension = 0; extension < data->extensions_required_count; extension++)
    {
        const char *name = data->extensions_required[extension];
        if (Hidden::IsGltfGeometryCompression(name))
        {
            return Expected<Mesh::Data>::Unexpected(std::format("{} requires the unsupported geometry compression {}", pathString, name));
        }
        if (std::strcmp(name, "KHR_mesh_quantization") != 0)
        {
            Lumen::DebugLog::Detail("{} requires the extension {}, the mesh importer ignores it", pathString, name);
        }
    }
    result = cgltf_load_buffers(&options, data.get(), pathString.c_str());
    if (result != cgltf_result_success)
    {
        return Expected<Mesh::Data>::Unexpected(std::format("Unable to load the buffers of {}, {}", pathString, Hidden::GltfResultText(result)));
    }
    result = cgltf_validate(data.get());
    if (result != cgltf_result_success)
    {
        return Expected<Mesh::Data>::Unexpected(std::format("{} is not valid, {}", pathString, Hidden::GltfResultText(result)));
    }

    float scale = Importer::SettingFloat(settings, "Scale", 1.f);
    if (!(scale > 0.f))
    {
        scale = 1.f;
    }
    Hidden::GltfMeshBuilder builder(scale);

    // the meshes the default scene places, with their node transforms, or every mesh as it is in a file without a scene
    const cgltf_scene *scene = data->scene ? data->scene : ((data->scenes_count > 0) ? &data->scenes[0] : nullptr);
    if (scene)
    {
        for (cgltf_size node = 0; node < scene->nodes_count; node++)
        {
            builder.AddNode(*scene->nodes[node]);
        }
    }
    else
    {
        static constexpr float identity[16] = { 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f };
        for (cgltf_size mesh = 0; mesh < data->meshes_count; mesh++)
        {
            builder.AddMesh(data->meshes[mesh], identity);
        }
    }
    builder.LogSkipped(pathString);

    if (builder.mData.mIndices.empty())
    {
        return Expected<Mesh::Data>::Unexpected(std::format("{} has no triangles", pathString));
    }
    return std::move(builder.mData);
}

#endif
