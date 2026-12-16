//==============================================================================================================================================================================
/// \file
/// \brief     glTF importer, glTF 2.0 files (.glb, .gltf) read by cgltf as packages: `Texture/<image>`, `Material/<material>`, `Mesh/<mesh>` by name (index if none)
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lGltfImporter.h"
#include "lTextureImporter.h"
#include "lMaterial.h"
#include "lAssetManager.h"
#include "lAssetPath.h"
#include "lGltfLib.h"
#include "lFileSystem.h"
#include "lBuiltinResources.h"
#include "lDebugLog.h"

/// \cond
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <format>
#include <functional>
#include <memory>
#include <string>
#include <unordered_set>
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

    /// builds one mesh from the primitives of a mesh of the file
    class GltfMeshBuilder
    {
    public:
        /// constructs a builder, the scale applies to every position
        explicit GltfMeshBuilder(float scale) : mScale(scale) {}

        /// add the primitives of a mesh, transformed by a column major matrix, grouped by their material: each group is one sub-mesh, in the order its material first appears,
        /// named after the key of the material in the file ("Material/Rubber" names it Rubber), the primitives without material are the group "Default"
        void AddMesh(const cgltf_data &data, const cgltf_mesh &mesh, const float *matrix, const std::vector<std::string> &materialKeys)
        {
            std::vector<const cgltf_material *> materials;
            for (cgltf_size primitive = 0; primitive < mesh.primitives_count; primitive++)
            {
                if (std::find(materials.begin(), materials.end(), mesh.primitives[primitive].material) == materials.end())
                {
                    materials.push_back(mesh.primitives[primitive].material);
                }
            }
            for (const cgltf_material *material : materials)
            {
                const size_t start = mData.mIndices.size();
                for (cgltf_size primitive = 0; primitive < mesh.primitives_count; primitive++)
                {
                    if (mesh.primitives[primitive].material == material)
                    {
                        AddPrimitive(mesh.primitives[primitive], matrix);
                    }
                }

                // a group whose primitives were all skipped has no triangles and no sub-mesh
                if (mData.mIndices.size() > start)
                {
                    std::string name = "Default";
                    std::string key;
                    if (material)
                    {
                        key = materialKeys[cgltf_material_index(&data, material)];
                        name = key.substr(key.find('/') + 1);
                    }
                    mData.mSubMeshes.push_back({ static_cast<uint32_t>(start), static_cast<uint32_t>(mData.mIndices.size() - start), std::move(name),
                        std::move(key) });
                }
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

        /// end the mesh: a channel that no primitive had is dropped, the primitives without one that another primitive had got its default
        Mesh::Data Finish()
        {
            if (!mHasTangents)
            {
                mData.mTangents.clear();
            }
            if (!mHasColors)
            {
                mData.mColors.clear();
            }
            if (!mHasUV0)
            {
                mData.mUV0.clear();
            }
            if (!mHasUV1)
            {
                mData.mUV1.clear();
            }
            return std::move(mData);
        }

        /// whether the mesh has triangles
        [[nodiscard]] bool HasTriangles() const
        {
            return !mData.mIndices.empty();
        }

    private:
        /// accessor of an attribute of a primitive, of a set (TEXCOORD_1 is set 1), nullptr when it has none or it does not have the count
        static const cgltf_accessor *FindAttribute(const cgltf_primitive &primitive, cgltf_attribute_type type, cgltf_size count, cgltf_int set = 0)
        {
            for (cgltf_size attribute = 0; attribute < primitive.attributes_count; attribute++)
            {
                const cgltf_attribute &candidate = primitive.attributes[attribute];
                if ((candidate.type == type) && (candidate.index == set) && candidate.data && ((count == 0) || (candidate.data->count == count)))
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
            const cgltf_accessor *tangentAccessor = FindAttribute(primitive, cgltf_attribute_type_tangent, count);
            const cgltf_accessor *colorAccessor = FindAttribute(primitive, cgltf_attribute_type_color, count);
            const cgltf_accessor *uv0Accessor = FindAttribute(primitive, cgltf_attribute_type_texcoord, count, 0);
            const cgltf_accessor *uv1Accessor = FindAttribute(primitive, cgltf_attribute_type_texcoord, count, 1);

            // a color is RGB or RGBA, in floats or normalized integers that the unpacking turns into floats
            const cgltf_size colorComponents = colorAccessor ? cgltf_num_components(colorAccessor->type) : 0;
            std::vector<float> positions;
            std::vector<float> normals;
            std::vector<float> tangents;
            std::vector<float> colors;
            std::vector<float> uv0s;
            std::vector<float> uv1s;
            if (!ReadFloats(*positionAccessor, 3, positions) || (normalAccessor && !ReadFloats(*normalAccessor, 3, normals)) ||
                (tangentAccessor && !ReadFloats(*tangentAccessor, 4, tangents)) ||
                (colorAccessor && (((colorComponents != 3) && (colorComponents != 4)) || !ReadFloats(*colorAccessor, colorComponents, colors))) ||
                (uv0Accessor && !ReadFloats(*uv0Accessor, 2, uv0s)) || (uv1Accessor && !ReadFloats(*uv1Accessor, 2, uv1s)))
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

            // the vertices in the space of the file, transformed and scaled; every channel gets a value for every vertex, its default when the primitive
            // does not have it (no tangent, white, the texture coordinates 0), and Finish drops a channel that no primitive had
            const size_t base = mData.VertexCount();
            for (cgltf_size vertex = 0; vertex < count; vertex++)
            {
                const float *p = &positions[vertex * 3];
                mData.mPositions.push_back(Math::Vector3((m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12]) * mScale,
                    (m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13]) * mScale, (m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]) * mScale));
                Math::Vector3 normal;
                if (!normals.empty())
                {
                    const float *n = &normals[vertex * 3];
                    normal = Math::Vector3((c00 * n[0] + c01 * n[1] + c02 * n[2]) * side, (c10 * n[0] + c11 * n[1] + c12 * n[2]) * side,
                        (c20 * n[0] + c21 * n[1] + c22 * n[2]) * side);
                }
                mData.mNormals.push_back(normal);

                // a tangent turns with the matrix like a direction, and a mirroring transform reverses its handedness
                Math::Vector4 tangent;
                if (!tangents.empty())
                {
                    const float *t = &tangents[vertex * 4];
                    tangent = Math::Vector4(m[0] * t[0] + m[4] * t[1] + m[8] * t[2], m[1] * t[0] + m[5] * t[1] + m[9] * t[2],
                        m[2] * t[0] + m[6] * t[1] + m[10] * t[2], ((t[3] < 0.f) ? -1.f : 1.f) * side);
                }
                mData.mTangents.push_back(tangent);
                if (!colors.empty())
                {
                    const float *c = &colors[vertex * colorComponents];
                    mData.mColors.push_back(Math::Vector4(c[0], c[1], c[2], (colorComponents == 4) ? c[3] : 1.f));
                }
                else
                {
                    mData.mColors.push_back(Math::Vector4(1.f));
                }
                mData.mUV0.push_back(!uv0s.empty() ? Math::Vector2(uv0s[vertex * 2], uv0s[vertex * 2 + 1]) : Math::Vector2());
                mData.mUV1.push_back(!uv1s.empty() ? Math::Vector2(uv1s[vertex * 2], uv1s[vertex * 2 + 1]) : Math::Vector2());
            }
            mHasTangents = mHasTangents || !tangents.empty();
            mHasColors = mHasColors || !colors.empty();
            mHasUV0 = mHasUV0 || !uv0s.empty();
            mHasUV1 = mHasUV1 || !uv1s.empty();

            // a primitive without normals gets smooth ones, the sum of the normals of its triangles weighted by their area (the length of
            // their cross product), its front faces are counterclockwise
            if (normals.empty())
            {
                for (size_t triangle = 0; triangle < indices.size(); triangle += 3)
                {
                    const Math::Vector3 &p0 = mData.mPositions[base + indices[triangle]];
                    const Math::Vector3 &p1 = mData.mPositions[base + indices[triangle + 1]];
                    const Math::Vector3 &p2 = mData.mPositions[base + indices[triangle + 2]];
                    const float e1x = p1.x - p0.x, e1y = p1.y - p0.y, e1z = p1.z - p0.z;
                    const float e2x = p2.x - p0.x, e2y = p2.y - p0.y, e2z = p2.z - p0.z;
                    const Math::Vector3 face((e1y * e2z - e1z * e2y) * side, (e1z * e2x - e1x * e2z) * side, (e1x * e2y - e1y * e2x) * side);
                    for (size_t corner = 0; corner < 3; corner++)
                    {
                        Math::Vector3 &normal = mData.mNormals[base + indices[triangle + corner]];
                        normal = Math::Vector3(normal.x + face.x, normal.y + face.y, normal.z + face.z);
                    }
                }
            }

            // into the left handed space of the engine: the z axis is mirrored, with unit normals and tangents, the mirror reverses the handedness of
            // the tangents
            for (size_t vertex = base; vertex < mData.VertexCount(); vertex++)
            {
                mData.mPositions[vertex].z = -mData.mPositions[vertex].z;
                Math::Vector3 &normal = mData.mNormals[vertex];
                const float length = std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
                normal = (length > 0.f) ? Math::Vector3(normal.x / length, normal.y / length, -normal.z / length) : Math::Vector3(0.f, 1.f, 0.f);
                Math::Vector4 &tangent = mData.mTangents[vertex];
                const float tangentLength = std::sqrt(tangent.x * tangent.x + tangent.y * tangent.y + tangent.z * tangent.z);
                tangent = (tangentLength > 0.f) ? Math::Vector4(tangent.x / tangentLength, tangent.y / tangentLength, -tangent.z / tangentLength, -tangent.w) :
                    Math::Vector4(1.f, 0.f, 0.f, 1.f);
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

        /// the mesh built
        Mesh::Data mData;

        /// whether a primitive had tangents
        bool mHasTangents = false;

        /// whether a primitive had colors
        bool mHasColors = false;

        /// whether a primitive had first texture coordinates
        bool mHasUV0 = false;

        /// whether a primitive had second texture coordinates
        bool mHasUV1 = false;
    };

    /// a glTF file read by cgltf, freed with it
    using GltfDataPtr = std::unique_ptr<cgltf_data, decltype(&cgltf_free)>;

    /// read a glTF file through the file systems and validate it, its buffers too when asked (the data of the meshes and of the images), the
    /// geometry check refuses a file whose geometry is compressed and logs the other required extensions, which the meshes do not need
    static Expected<GltfDataPtr> GltfOpen(const std::string &pathString, bool loadBuffers, bool checkGeometry)
    {
        // every file goes through the file systems, cgltf never opens one itself
        cgltf_options options = {};
        options.file.read = &GltfRead;
        options.file.release = &GltfRelease;

        cgltf_data *parsed = nullptr;
        cgltf_result result = cgltf_parse_file(&options, pathString.c_str(), &parsed);
        GltfDataPtr data(parsed, &cgltf_free);
        if (result != cgltf_result_success)
        {
            return Expected<GltfDataPtr>::Unexpected(std::format("Unable to parse {}, {}", pathString, GltfResultText(result)));
        }
        if (checkGeometry)
        {
            // only a compressed geometry can not be read, the other required extensions are about what a mesh does not hold (lights, materials)
            for (cgltf_size extension = 0; extension < data->extensions_required_count; extension++)
            {
                const char *name = data->extensions_required[extension];
                if (IsGltfGeometryCompression(name))
                {
                    return Expected<GltfDataPtr>::Unexpected(std::format("{} requires the unsupported geometry compression {}", pathString, name));
                }
                if (std::strcmp(name, "KHR_mesh_quantization") != 0)
                {
                    Lumen::DebugLog::Detail("{} requires the extension {}, the mesh importer ignores it", pathString, name);
                }
            }
        }
        if (loadBuffers)
        {
            result = cgltf_load_buffers(&options, data.get(), pathString.c_str());
            if (result != cgltf_result_success)
            {
                return Expected<GltfDataPtr>::Unexpected(std::format("Unable to load the buffers of {}, {}", pathString, GltfResultText(result)));
            }
        }
        result = cgltf_validate(data.get());
        if (result != cgltf_result_success)
        {
            return Expected<GltfDataPtr>::Unexpected(std::format("{} is not valid, {}", pathString, GltfResultText(result)));
        }
        return data;
    }

    /// the keys of the sub-assets of a glTF file, by the index of the image, the material and the mesh in the file, an image whose pixels are not in the file has an empty key
    struct GltfKeys
    {
        /// keys of the images, "Texture/<image>"
        std::vector<std::string> mTextures;

        /// keys of the materials, "Material/<material>"
        std::vector<std::string> mMaterials;

        /// keys of the meshes, "Mesh/<mesh>"
        std::vector<std::string> mMeshes;
    };

    /// whether the pixels of an image are in the file, in a buffer view or a data URI, an image a .gltf refers to by its file name is an asset of its own
    static bool GltfImageInFile(const cgltf_image &image)
    {
        return image.buffer_view || (image.uri && (std::strncmp(image.uri, "data:", 5) == 0));
    }

    /// the name of an item of a glTF file in its key, without the characters of a path, its index when it has none
    static std::string GltfKeyName(const char *name, size_t index)
    {
        std::string result = name ? name : "";
        for (char &c : result)
        {
            if ((c == '/') || (c == '\\') || (c == AssetPath::cSubAssetSeparator) || (c == ':'))
            {
                c = '_';
            }
        }
        if (result.empty() || (result == ".") || (result == ".."))
        {
            result = std::to_string(index);
        }
        return result;
    }

    /// the keys of the items of one kind, a name used twice gets a number (" 2", " 3"), an item that is not listed has an empty key
    static std::vector<std::string> GltfKindKeys(const char *kind, size_t count, const std::function<const char *(size_t)> &name,
        const std::function<bool(size_t)> &listed)
    {
        std::vector<std::string> keys;
        std::unordered_set<std::string> used;
        for (size_t index = 0; index < count; index++)
        {
            if (!listed(index))
            {
                keys.emplace_back();
                continue;
            }
            const std::string base = std::format("{}/{}", kind, GltfKeyName(name(index), index));
            std::string key = base;
            for (int number = 2; used.contains(key); number++)
            {
                key = std::format("{} {}", base, number);
            }
            used.insert(key);
            keys.push_back(key);
        }
        return keys;
    }

    /// the keys of the sub-assets of a glTF file
    static GltfKeys GltfMakeKeys(const cgltf_data &data)
    {
        GltfKeys keys;
        keys.mTextures = GltfKindKeys("Texture", data.images_count, [&data](size_t index) { return data.images[index].name; },
            [&data](size_t index) { return GltfImageInFile(data.images[index]); });
        keys.mMaterials = GltfKindKeys("Material", data.materials_count, [&data](size_t index) { return data.materials[index].name; },
            [](size_t) { return true; });
        keys.mMeshes = GltfKindKeys("Mesh", data.meshes_count, [&data](size_t index) { return data.meshes[index].name; },
            [](size_t) { return true; });
        return keys;
    }

    /// index of a key among the keys of a kind, npos when it is not there
    static size_t GltfFindKey(const std::vector<std::string> &keys, const std::string &key)
    {
        for (size_t index = 0; index < keys.size(); index++)
        {
            if (keys[index] == key)
            {
                return index;
            }
        }
        return std::string::npos;
    }

    /// take apart the matrix of a node (column major, a column per axis and the translation last) into its translation, its rotation (x, y, z, w) and its
    /// scale, each the length of an axis, a mirroring matrix (negative determinant) has its x scale negated; a matrix with shear loses it
    static void GltfDecompose(const cgltf_float *m, float *translation, float *rotation, float *scale)
    {
        translation[0] = m[12];
        translation[1] = m[13];
        translation[2] = m[14];
        float axes[3][3] = { { m[0], m[1], m[2] }, { m[4], m[5], m[6] }, { m[8], m[9], m[10] } };
        for (int axis = 0; axis < 3; axis++)
        {
            scale[axis] = std::sqrt(axes[axis][0] * axes[axis][0] + axes[axis][1] * axes[axis][1] + axes[axis][2] * axes[axis][2]);
        }
        const float determinant = axes[0][0] * (axes[1][1] * axes[2][2] - axes[1][2] * axes[2][1]) - axes[1][0] * (axes[0][1] * axes[2][2] - axes[0][2] * axes[2][1]) +
            axes[2][0] * (axes[0][1] * axes[1][2] - axes[0][2] * axes[1][1]);
        if (determinant < 0.f)
        {
            scale[0] = -scale[0];
        }
        for (int axis = 0; axis < 3; axis++)
        {
            const float length = (scale[axis] != 0.f) ? scale[axis] : 1.f;
            for (int component = 0; component < 3; component++)
            {
                axes[axis][component] /= length;
            }
        }

        // the rotation of the matrix whose columns are the axes, r[row][column] = axes[column][row]
        const auto r = [&axes](int row, int column) { return axes[column][row]; };
        const float trace = r(0, 0) + r(1, 1) + r(2, 2);
        if (trace > 0.f)
        {
            const float s = 0.5f / std::sqrt(trace + 1.f);
            rotation[3] = 0.25f / s;
            rotation[0] = (r(2, 1) - r(1, 2)) * s;
            rotation[1] = (r(0, 2) - r(2, 0)) * s;
            rotation[2] = (r(1, 0) - r(0, 1)) * s;
        }
        else if ((r(0, 0) > r(1, 1)) && (r(0, 0) > r(2, 2)))
        {
            const float s = 2.f * std::sqrt((std::max)(1.f + r(0, 0) - r(1, 1) - r(2, 2), 0.f));
            rotation[3] = (r(2, 1) - r(1, 2)) / s;
            rotation[0] = 0.25f * s;
            rotation[1] = (r(0, 1) + r(1, 0)) / s;
            rotation[2] = (r(0, 2) + r(2, 0)) / s;
        }
        else if (r(1, 1) > r(2, 2))
        {
            const float s = 2.f * std::sqrt((std::max)(1.f + r(1, 1) - r(0, 0) - r(2, 2), 0.f));
            rotation[3] = (r(0, 2) - r(2, 0)) / s;
            rotation[0] = (r(0, 1) + r(1, 0)) / s;
            rotation[1] = 0.25f * s;
            rotation[2] = (r(1, 2) + r(2, 1)) / s;
        }
        else
        {
            const float s = 2.f * std::sqrt((std::max)(1.f + r(2, 2) - r(0, 0) - r(1, 1), 0.f));
            rotation[3] = (r(1, 0) - r(0, 1)) / s;
            rotation[0] = (r(0, 2) + r(2, 0)) / s;
            rotation[1] = (r(1, 2) + r(2, 1)) / s;
            rotation[2] = 0.25f * s;
        }
    }

    /// the error of a sub-asset key that the glTF file does not have
    template<typename Result>
    static Expected<Result> GltfMissing(const std::filesystem::path &path)
    {
        return Expected<Result>::Unexpected(std::format("{} has no {}", AssetPath::SourcePath(path).generic_string(), AssetPath::SubKey(path)));
    }
}

//==============================================================================================================================================================================

/// list the sub-assets of a glTF file: each image whose pixels are in the file, each material and each mesh
Expected<PackageImporter::Contents> GltfImporter::List(const std::filesystem::path &path, const Serialized::Type &settings)
{
    /// list the sub-assets of a glTF file: each image whose pixels are in the file (an image a .gltf refers to by its file name is an asset of its own),
    /// each material and each mesh

    // the structure of the file is enough, its buffers are not read
    auto dataExpected = Hidden::GltfOpen(path.generic_string(), false, false);
    if (!dataExpected)
    {
        return Expected<PackageImporter::Contents>::Unexpected(dataExpected.Error());
    }
    const Hidden::GltfKeys keys = Hidden::GltfMakeKeys(*dataExpected.Value());

    PackageImporter::Contents contents;
    for (const std::string &key : keys.mTextures)
    {
        if (!key.empty())
        {
            contents.push_back({ key, static_cast<Hash>(Texture::Type()) });
        }
    }
    for (const std::string &key : keys.mMaterials)
    {
        contents.push_back({ key, static_cast<Hash>(Material::Type()) });
    }
    for (const std::string &key : keys.mMeshes)
    {
        contents.push_back({ key, static_cast<Hash>(Mesh::Type()) });
    }
    return contents;
}

/// the scene of a glTF file: the nodes of its default scene that hold a mesh or have one under them, each with its local transform in the left handed space of the engine
Expected<PackageImporter::Layout> GltfImporter::Layout(const std::filesystem::path &path, const Serialized::Type &settings)
{
    /// the scene of a glTF file, its default scene (else the first, else every node without a parent) walked depth first, a parent before its children;
    /// a node is kept when it holds a mesh or has one under it, a mesh used by two nodes is placed twice; each transform is local to the parent node, its
    /// translation scaled by the Scale of the settings like the vertices, and mirrored into the left handed space like them (Z negated)

    const std::string sourceString = AssetPath::SourcePath(path).generic_string();
    // the structure of the file is enough, its buffers are not read
    auto dataExpected = Hidden::GltfOpen(sourceString, false, false);
    if (!dataExpected)
    {
        return Expected<PackageImporter::Layout>::Unexpected(dataExpected.Error());
    }
    const cgltf_data &data = *dataExpected.Value();
    const Hidden::GltfKeys keys = Hidden::GltfMakeKeys(data);

    float scale = Importer::SettingFloat(settings, "Scale", 1.f);
    if (!(scale > 0.f))
    {
        scale = 1.f;
    }

    // the roots of the scene
    std::vector<const cgltf_node *> roots;
    const cgltf_scene *scene = data.scene ? data.scene : ((data.scenes_count > 0) ? &data.scenes[0] : nullptr);
    if (scene)
    {
        for (cgltf_size index = 0; index < scene->nodes_count; index++)
        {
            roots.push_back(scene->nodes[index]);
        }
    }
    else
    {
        for (cgltf_size index = 0; index < data.nodes_count; index++)
        {
            if (!data.nodes[index].parent)
            {
                roots.push_back(&data.nodes[index]);
            }
        }
    }

    // whether a node holds a mesh or has one under it
    std::function<bool(const cgltf_node &)> hasMesh = [&hasMesh](const cgltf_node &node)
    {
        if (node.mesh)
        {
            return true;
        }
        for (cgltf_size child = 0; child < node.children_count; child++)
        {
            if (hasMesh(*node.children[child]))
            {
                return true;
            }
        }
        return false;
    };

    PackageImporter::Layout layout;
    std::function<void(const cgltf_node &, int)> addNode = [&](const cgltf_node &node, int parent)
    {
        if (!hasMesh(node))
        {
            return;
        }
        const size_t nodeIndex = static_cast<size_t>(&node - data.nodes);
        const size_t meshIndex = node.mesh ? static_cast<size_t>(node.mesh - data.meshes) : std::string::npos;

        PackageImporter::Node entry;
        entry.mParent = parent;
        entry.mMeshKey = (meshIndex != std::string::npos) ? keys.mMeshes[meshIndex] : std::string();
        entry.mName = (node.name && node.name[0]) ? node.name : ((node.mesh && node.mesh->name && node.mesh->name[0]) ? node.mesh->name : std::format("Node {}", nodeIndex));

        // the local transform of glTF, its translation, rotation (x, y, z, w) and scale, a matrix taken apart into them
        float translation[3] = { 0.f, 0.f, 0.f };
        float rotation[4] = { 0.f, 0.f, 0.f, 1.f };
        float nodeScale[3] = { 1.f, 1.f, 1.f };
        if (node.has_matrix)
        {
            Hidden::GltfDecompose(node.matrix, translation, rotation, nodeScale);
        }
        else
        {
            if (node.has_translation)
            {
                std::copy(node.translation, node.translation + 3, translation);
            }
            if (node.has_rotation)
            {
                std::copy(node.rotation, node.rotation + 4, rotation);
            }
            if (node.has_scale)
            {
                std::copy(node.scale, node.scale + 3, nodeScale);
            }
        }

        // mirrored through the plane z = 0 like the vertices: the translation has its z negated, a rotation its x and y, the scale is the same
        entry.mPosition = Math::Vector3(translation[0] * scale, translation[1] * scale, -translation[2] * scale);
        entry.mRotation = Math::Quaternion(-rotation[0], -rotation[1], rotation[2], rotation[3]);
        entry.mScale = Math::Vector3(nodeScale[0], nodeScale[1], nodeScale[2]);

        const int index = static_cast<int>(layout.size());
        layout.push_back(std::move(entry));
        for (cgltf_size child = 0; child < node.children_count; child++)
        {
            addNode(*node.children[child], index);
        }
    };
    for (const cgltf_node *root : roots)
    {
        addNode(*root, -1);
    }
    return layout;
}

/// import the "Mesh/<mesh>" sub-asset of a glTF file, its primitives as one mesh in its own space, one sub-mesh per material of its primitives
Expected<Mesh::Data> GltfImporter::Import(const std::filesystem::path &path, const Serialized::Type &settings)
{
    /// import the "Mesh/<mesh>" sub-asset of a glTF file, its primitives as one mesh in its own space (no node transform) and in the left handed space of the engine,
    /// one sub-mesh per material of its primitives, named after the material and keeping its key, the settings have its Scale (the one of the package applies to every mesh)

    const std::string sourceString = AssetPath::SourcePath(path).generic_string();
    if (!AssetPath::IsSubAsset(path))
    {
        return Expected<Mesh::Data>::Unexpected(std::format("{} is a package, its meshes are imported one by one ({}|Mesh/<name>)", sourceString, sourceString));
    }
    auto dataExpected = Hidden::GltfOpen(sourceString, true, true);
    if (!dataExpected)
    {
        return Expected<Mesh::Data>::Unexpected(dataExpected.Error());
    }
    const cgltf_data &data = *dataExpected.Value();
    const Hidden::GltfKeys keys = Hidden::GltfMakeKeys(data);
    const size_t index = Hidden::GltfFindKey(keys.mMeshes, AssetPath::SubKey(path));
    if (index == std::string::npos)
    {
        return Hidden::GltfMissing<Mesh::Data>(path);
    }

    float scale = Importer::SettingFloat(settings, "Scale", 1.f);
    if (!(scale > 0.f))
    {
        scale = 1.f;
    }

    // the mesh in its own space, the node that places it is the business of the model that holds it
    static constexpr float identity[16] = { 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f };
    Hidden::GltfMeshBuilder builder(scale);
    builder.AddMesh(data, data.meshes[index], identity, keys.mMaterials);
    builder.LogSkipped(path.generic_string());
    if (!builder.HasTriangles())
    {
        return Expected<Mesh::Data>::Unexpected(std::format("{} has no triangles", path.generic_string()));
    }
    return builder.Finish();
}

/// import the "Texture/<image>" sub-asset of a glTF file, the image decoded like the one of a file
Expected<Texture::Data> GltfImporter::ImportTexture(const std::filesystem::path &path, const Serialized::Type &settings)
{
    const std::string pathString = path.generic_string();
    auto dataExpected = Hidden::GltfOpen(AssetPath::SourcePath(path).generic_string(), true, false);
    if (!dataExpected)
    {
        return Expected<Texture::Data>::Unexpected(dataExpected.Error());
    }
    const cgltf_data &data = *dataExpected.Value();
    const size_t index = Hidden::GltfFindKey(Hidden::GltfMakeKeys(data).mTextures, AssetPath::SubKey(path));
    if (index == std::string::npos)
    {
        return Hidden::GltfMissing<Texture::Data>(path);
    }
    const cgltf_image &image = data.images[index];

    // the encoded image (PNG, JPEG) in a buffer view of the file
    if (image.buffer_view)
    {
        const byte *bytes = cgltf_buffer_view_data(image.buffer_view);
        if (!bytes)
        {
            return Expected<Texture::Data>::Unexpected(std::format("The data of image {} is not available", pathString));
        }
        return ImageImporter::Decode(bytes, image.buffer_view->size, pathString);
    }

    // the encoded image in a base64 data URI, "data:image/png;base64,..."
    const char *base64 = std::strstr(image.uri, ";base64,");
    if (!base64)
    {
        return Expected<Texture::Data>::Unexpected(std::format("The data URI of image {} is not base64", pathString));
    }
    base64 += 8;
    const size_t length = std::strlen(base64);
    const size_t padding = ((length > 0) && (base64[length - 1] == '=')) ? (((length > 1) && (base64[length - 2] == '=')) ? 2 : 1) : 0;
    const size_t size = (length / 4) * 3 - padding;
    cgltf_options options = {};
    void *decoded = nullptr;
    if ((size == 0) || (cgltf_load_buffer_base64(&options, size, base64, &decoded) != cgltf_result_success))
    {
        return Expected<Texture::Data>::Unexpected(std::format("Unable to decode the data URI of image {}", pathString));
    }
    std::unique_ptr<void, decltype(&std::free)> decodedOwner(decoded, &std::free);
    return ImageImporter::Decode(static_cast<const byte *>(decoded), size, pathString);
}

/// import the "Material/<material>" sub-asset of a glTF file, as the data of a .material file
Expected<Serialized::Type> GltfImporter::ImportMaterial(const std::filesystem::path &path, const Serialized::Type &settings)
{
    /// import the "Material/<material>" sub-asset of a glTF file, as the data of a .material file: the standard shader with the slots of
    /// the glTF material, every factor, and each texture it has (the builtin checker for one that is not an asset)

    const std::filesystem::path source = AssetPath::SourcePath(path);
    auto dataExpected = Hidden::GltfOpen(source.generic_string(), false, false);
    if (!dataExpected)
    {
        return Expected<Serialized::Type>::Unexpected(dataExpected.Error());
    }
    const cgltf_data &data = *dataExpected.Value();
    const Hidden::GltfKeys keys = Hidden::GltfMakeKeys(data);
    const size_t index = Hidden::GltfFindKey(keys.mMaterials, AssetPath::SubKey(path));
    if (index == std::string::npos)
    {
        return Hidden::GltfMissing<Serialized::Type>(path);
    }
    const cgltf_material &material = data.materials[index];

    // the standard shader, and the checker that marks a texture that is not an asset, are builtin assets referenced by their UUID
    auto shaderInfo = AssetManager::GetAssetInfo(BuiltinResources::sStandardShaderPath);
    auto checkerInfo = AssetManager::GetAssetInfo(BuiltinResources::sCheckerTexturePath);
    if (!shaderInfo || !checkerInfo)
    {
        return Expected<Serialized::Type>::Unexpected("The builtin shader or texture of an imported material is not registered");
    }

    // the slots of the standard shader by their glTF names, a texture only when the material has it, every factor so the material is
    // exact whatever the defaults of the shader are
    Serialized::Type properties = Serialized::Type::object();

    // a texture: an image of the file is a sub-asset of the package, an image a .gltf refers to is an asset next to it, one that is
    // neither gets the checker
    const auto setTexture = [&](const char *name, const cgltf_texture_view &view)
    {
        if (!view.texture || !view.texture->image)
        {
            return;
        }
        const size_t imageIndex = cgltf_image_index(&data, view.texture->image);
        std::filesystem::path texturePath;
        if (!keys.mTextures[imageIndex].empty())
        {
            texturePath = AssetPath::SubAssetPath(source, keys.mTextures[imageIndex]);
        }
        else if (view.texture->image->uri)
        {
            std::string uri = view.texture->image->uri;
            uri.resize(cgltf_decode_uri(uri.data()));
            texturePath = FileSystem::NormalizeFilePath(source.parent_path() / uri);
        }
        Lumen::UUID textureUUID = checkerInfo.Value()->UUID();
        auto textureInfo = texturePath.empty() ? Expected<AssetInfoPtr>::Unexpected("the image has no data") : AssetManager::GetAssetInfo(texturePath);
        if (textureInfo)
        {
            textureUUID = textureInfo.Value()->UUID();
        }
        else
        {
            Lumen::DebugLog::Warning("The {} of {} is not an asset, it gets the checker, {}", name, path.generic_string(), textureInfo.Error());
        }
        Serialized::Type reference = Serialized::Type::object();
        Serialized::SerializeValue(reference, false, Material::cTextureTypeToken, Material::cTextureTypeTokenPacked, UUIDToString(textureUUID));
        properties[name] = reference;
    };

    // base color, metallic and roughness, a specular glossiness material gives its diffuse color and texture, and 1 - glossiness
    if (material.has_pbr_metallic_roughness)
    {
        const cgltf_pbr_metallic_roughness &pbr = material.pbr_metallic_roughness;
        properties["baseColor"] = Serialized::Type::array({ pbr.base_color_factor[0], pbr.base_color_factor[1], pbr.base_color_factor[2], pbr.base_color_factor[3] });
        setTexture("baseColorTex", pbr.base_color_texture);
        properties["metallic"] = pbr.metallic_factor;
        properties["roughness"] = pbr.roughness_factor;
        setTexture("metallicRoughnessTex", pbr.metallic_roughness_texture);
    }
    else if (material.has_pbr_specular_glossiness)
    {
        const cgltf_pbr_specular_glossiness &pbr = material.pbr_specular_glossiness;
        properties["baseColor"] = Serialized::Type::array({ pbr.diffuse_factor[0], pbr.diffuse_factor[1], pbr.diffuse_factor[2], pbr.diffuse_factor[3] });
        setTexture("baseColorTex", pbr.diffuse_texture);
        properties["metallic"] = 0.f;
        properties["roughness"] = 1.f - pbr.glossiness_factor;
    }
    else
    {
        // the defaults of glTF
        properties["baseColor"] = Serialized::Type::array({ 1.f, 1.f, 1.f, 1.f });
        properties["metallic"] = 1.f;
        properties["roughness"] = 1.f;
    }

    // normal, occlusion (cgltf keeps its strength in the scale of the view) and emissive, made brighter by KHR_materials_emissive_strength
    setTexture("normalTex", material.normal_texture);
    properties["normalScale"] = material.normal_texture.texture ? material.normal_texture.scale : 1.f;
    setTexture("occlusionTex", material.occlusion_texture);
    properties["occlusionStrength"] = material.occlusion_texture.texture ? material.occlusion_texture.scale : 1.f;
    const float emissiveStrength = material.has_emissive_strength ? material.emissive_strength.emissive_strength : 1.f;
    properties["emissive"] = Serialized::Type::array({ material.emissive_factor[0] * emissiveStrength, material.emissive_factor[1] * emissiveStrength,
        material.emissive_factor[2] * emissiveStrength });
    setTexture("emissiveTex", material.emissive_texture);

    // how much the surface reflects where it is no metal: the index of refraction of KHR_materials_ior (0, infinite, is beyond the slot and
    // left out) and the factors of KHR_materials_specular (its textures are not read yet), written only when the material has them
    if (material.has_ior && (material.ior.ior >= 1.f))
    {
        properties["ior"] = material.ior.ior;
    }
    if (material.has_specular)
    {
        const cgltf_specular &specular = material.specular;
        properties["specular"] = specular.specular_factor;
        properties["specularColor"] = Serialized::Type::array({ specular.specular_color_factor[0], specular.specular_color_factor[1], specular.specular_color_factor[2] });
    }

    // alpha, the index of the mode in the choices of the slot (Opaque, Mask, Blend), and the faces
    properties["alphaMode"] = (material.alpha_mode == cgltf_alpha_mode_mask) ? 1 : ((material.alpha_mode == cgltf_alpha_mode_blend) ? 2 : 0);
    properties["alphaCutoff"] = material.alpha_cutoff;
    properties["doubleSided"] = material.double_sided != 0;

    // the unpacked data of a .material file, read by the material like its own file
    Serialized::Type out = Serialized::Type::object();
    Serialized::SerializeValue(out, false, Material::cShaderTypeToken, Material::cShaderTypeTokenPacked, UUIDToString(shaderInfo.Value()->UUID()));
    Serialized::SerializeValue(out, false, Material::cPropertiesToken, Material::cPropertiesTokenPacked, properties);
    return out;
}

#endif
