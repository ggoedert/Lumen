//==============================================================================================================================================================================
/// \file
/// \brief     package importer, the registry of the importers that list the assets inside a package, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lPackageImporter.h"

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// the listers of packages
    static Importer::Registry<PackageImporter::Contents> &PackageImporters()
    {
        // function local, listers can be registered during static initialization
        static Importer::Registry<PackageImporter::Contents> importers("package");
        return importers;
    }
}

//==============================================================================================================================================================================

/// register a lister for the extension of a package, with the version of what it lists, an extension registered again gets the new lister
void PackageImporter::Register(std::string_view extension, uint32_t version, Function lister)
{
    Hidden::PackageImporters().Register(extension, version, std::move(lister));
}

/// list the sub-assets of the package of a path, with the importer settings of its meta
Expected<PackageImporter::Contents> PackageImporter::List(const std::filesystem::path &path, const Serialized::Type &meta)
{
    return Hidden::PackageImporters().Import(path, meta);
}

/// whether a lister is registered for the extension of a path
bool PackageImporter::Has(const std::filesystem::path &path)
{
    return Hidden::PackageImporters().Has(path);
}

#endif
