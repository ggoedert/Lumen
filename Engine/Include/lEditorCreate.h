//==============================================================================================================================================================================
/// \file
/// \brief     Editor Create interface, the entities the editor makes: from the Create menu, from an asset, as a copy
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"
#include "lMath.h"

/// \cond
#include <filesystem>
#include <optional>
#include <string>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Entity);
    CLASS_WEAK_PTR_DEF(Entity);
    class Scene;

    /// EditorCreate namespace, the entities the editor makes, shared by the Hierarchy panel, the Scene panels and the main menu
    namespace EditorCreate
    {
        /// what an item of the Create menu makes
        enum class Kind
        {
            None,             ///< no item was picked
            Empty,            ///< an entity with only its transform
            Cube,             ///< the builtin cube, with a geometry and a renderer
            Sphere,           ///< the builtin sphere, with a geometry and a renderer
            Capsule,          ///< the builtin capsule, with a geometry and a renderer
            Plane,            ///< the builtin plane, with a geometry and a renderer
            DirectionalLight, ///< a directional light, turned down
            PointLight,       ///< a point light
            SpotLight,        ///< a spot light
            AmbientVolume,    ///< an ambient volume, a box with an ambient light of its own
            Camera            ///< a camera, back from the origin and looking at it
        };

        /// run the items of the Create menu inside a menu or a popup that is open, returns the item that was picked, None when none was
        [[nodiscard]] Kind RunMenu();

        /// create an entity of a kind under a parent, empty for a root, at a position in the world or at the origin of the parent, nullptr when it can not be made
        EntityPtr Create(Scene &scene, Kind kind, const EntityWeakPtr &parent, const std::optional<Math::Vector3> &position = std::nullopt);

        /// whether an asset can be placed in the scene: a mesh, or a package (its meshes)
        [[nodiscard]] bool CanPlace(const std::filesystem::path &path);

        /// create asset children at world pose or parent origin: meshes get geometry/material renderers, packages mirror layout, lone meshes use node rotation/scale
        EntityPtr CreateFromAsset(Scene &scene, const std::string &path, const EntityWeakPtr &parent, const std::optional<Math::Vector3> &position = std::nullopt,
            const std::optional<Math::Quaternion> &rotation = std::nullopt);

        /// copy an entity and its children under the same parent, named ("Cube (1)", then "Cube (2)"), nullptr when it can not be made
        EntityPtr Duplicate(Scene &scene, const EntityPtr &entity);
    }
}
#endif
