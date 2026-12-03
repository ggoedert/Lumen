//==============================================================================================================================================================================
/// \file
/// \brief     image importer, PNG and JPEG images decoded with stb_image, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lTextureImporter.h"
#include "lStbImageLib.h"
#include "lFileSystem.h"

/// \cond
#include <climits>
#include <cstring>
#include <format>
#include <memory>
#include <string>
#include <vector>
/// \endcond

using namespace Lumen;

//==============================================================================================================================================================================

/// decode the image of a path into RGBA pixels, whatever its channels, it has no settings yet
Expected<Texture::Data> ImageImporter::Import(const std::filesystem::path &path, const Serialized::Type &settings)
{
    const std::string pathString = path.generic_string();

    // the file is read through the file systems, stb_image only decodes from memory
    const FileSystem::FileAttributes attributes = FileSystem::GetAttributes(path);
    if (!attributes.mFlags.Has(FileSystem::Flag::File))
    {
        return Expected<Texture::Data>::Unexpected(std::format("Image {} not found", pathString));
    }
    if ((attributes.mSize == 0) || (attributes.mSize > static_cast<size_t>(INT_MAX)))
    {
        return Expected<Texture::Data>::Unexpected(std::format("Image {} has an unusable size of {} bytes", pathString, attributes.mSize));
    }
    const Id::Type file = FileSystem::Open(path, false, true);
    if (file == Id::Invalid)
    {
        return Expected<Texture::Data>::Unexpected(std::format("Unable to open image {}", pathString));
    }
    std::vector<byte> bytes(attributes.mSize);
    const size_t read = FileSystem::ReadBytes(file, bytes.data(), bytes.size());
    FileSystem::Close(file);
    if (read != bytes.size())
    {
        return Expected<Texture::Data>::Unexpected(std::format("Unable to read image {}", pathString));
    }
    return Decode(bytes.data(), bytes.size(), pathString);
}

/// decode an image in memory into RGBA pixels, whatever its channels
Expected<Texture::Data> ImageImporter::Decode(const byte *bytes, size_t size, std::string_view name)
{
    if ((size == 0) || (size > static_cast<size_t>(INT_MAX)))
    {
        return Expected<Texture::Data>::Unexpected(std::format("Image {} has an unusable size of {} bytes", name, size));
    }

    // every image becomes four channels, a gray or RGB one gets its missing channels (opaque alpha)
    int width = 0;
    int height = 0;
    int channels = 0;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(bytes, static_cast<int>(size), &width, &height, &channels, 4), &stbi_image_free);
    if (!pixels)
    {
        return Expected<Texture::Data>::Unexpected(std::format("Unable to decode image {}, {}", name, stbi_failure_reason()));
    }

    Texture::Data data;
    data.mInfo = { width, height };
    data.mPixels = UniqueByteArray(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    std::memcpy(data.mPixels.data(), pixels.get(), data.mPixels.size());
    return data;
}

#endif
