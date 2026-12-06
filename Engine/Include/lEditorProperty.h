//==============================================================================================================================================================================
/// \file
/// \brief     Editor Property interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"
#include "lMath.h"
#include "lHash.h"

/// \cond
#include <optional>
#include <string>
#include <variant>
#include <vector>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Object);
    CLASS_WEAK_PTR_DEF(Object);

    /// EditorProperty struct, a named value of an object: Object::GetEditorProperties lists them for the editor, which sends a changed one back with Object::SetEditorProperty
    struct EditorProperty
    {
        /// how the editor shows and edits the value, and the type the value holds
        enum class Type
        {
            Bool,    ///< bool
            Int,     ///< int
            Float,   ///< float
            String,  ///< std::string
            Vector3, ///< Math::Vector3
            Angles,  ///< Math::Vector3, the Euler angles about x, y and z, in degrees
            Color,   ///< Math::Vector4, red, green, blue and alpha
            Color3,  ///< Math::Vector3, red, green and blue
            Choice,  ///< int, the index of one of the choices of the property
            Asset,   ///< std::string, the path of an asset
            Object   ///< ObjectWeakPtr, an object that is shown under the name with the properties it has
        };

        /// value of a property
        using Value = std::variant<bool, int, float, std::string, Math::Vector3, Math::Vector4, ObjectWeakPtr>;

        /// constructs a property, the value is held as the type it is given with, one of the types of Value
        template <typename T>
        EditorProperty(std::string_view name, Type type, const T &value, float min = 0.f, float max = 0.f) :
            mName(name), mType(type), mValue(std::in_place_type<T>, value), mMin(min), mMax(max) {}

        /// makes the property of a reference to an asset: the path of the asset, and the type an asset must have to be picked for it
        static EditorProperty MakeAsset(std::string_view name, HashType assetType, const std::string &path)
        {
            EditorProperty property(name, Type::Asset, path);
            property.mAssetType = static_cast<Hash>(assetType);
            return property;
        }

        /// makes the property of a choice: the index of the chosen one, and the names of the choices
        static EditorProperty MakeChoice(std::string_view name, int index, std::vector<std::string> choices)
        {
            EditorProperty property(name, Type::Choice, index);
            property.mChoices = std::move(choices);
            return property;
        }

        /// name, shown next to the value, the object knows the property by it
        std::string mName;

        /// how the value is shown and edited
        Type mType = Type::Bool;

        /// value
        Value mValue;

        /// lowest value of an Int or a Float, there are no limits when it is not below the highest
        float mMin = 0.f;

        /// highest value of an Int or a Float
        float mMax = 0.f;

        /// whether the value is only shown
        bool mReadOnly = false;

        /// type of the assets that can be picked for an Asset, without one the path is typed
        Hash mAssetType = HASH_INVALID;

        /// names of the choices of a Choice, its value is the index of one
        std::vector<std::string> mChoices;

        /// default value, the editor can put the property back to it, none when the object has no default for it
        std::optional<Value> mDefault;
    };

    /// properties of an object
    using EditorProperties = std::vector<EditorProperty>;
}
#endif
