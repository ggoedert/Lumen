//==============================================================================================================================================================================
/// \file
/// \brief     BuiltinResources interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"
#include "lAssetManager.h"

/// Lumen namespace
namespace Lumen
{
    /// BuiltinResources class
    class BuiltinResources : public AssetFactory
    {
        CLASS_NO_DEFAULT_CTOR(BuiltinResources);
        CLASS_NO_COPY_MOVE(BuiltinResources);

    public:
        /// path of the builtin sphere mesh
        static constexpr const char *sSphereMeshPath = "|Procedural|Sphere";

        /// path of the builtin checker texture
        static constexpr const char *sCheckerTexturePath = "|Procedural|Checker-Gray";

        /// path of the builtin standard shader
        static constexpr const char *sStandardShaderPath = "|Procedural|Standard";

        /// path of the builtin default material
        static constexpr const char *sDefaultMaterialPath = "|Procedural|Default-Material";

        /// creates a smart pointer version of the default resources
        static AssetFactoryPtr MakePtr(float priority);

        /// check if asset exists
        [[nodiscard]] bool Exists(const std::filesystem::path &path) const override;

        /// load asset
        [[nodiscard]] Expected<AssetPtr> Load(EngineWeakPtr &engine, HashType type, const std::filesystem::path &path) const override;

    private:
        /// constructor
        explicit BuiltinResources(float priority);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
