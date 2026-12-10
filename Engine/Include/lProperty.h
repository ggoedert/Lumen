//==============================================================================================================================================================================
/// \file
/// \brief     Property interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lMath.h"
#include "lSerializedData.h"
#include "lEditorProperty.h"
#include "lAssetManager.h"
#include "lDebugLog.h"

/// \cond
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    class Component;

    /// PropertyOptions struct, how a property of a component is limited and shown, every field is optional: { .mMin = 0.f, .mMax = 360.f }
    struct PropertyOptions
    {
        /// lowest value of an int or a float, there are no limits when it is not below the highest
        float mMin = 0.f;

        /// highest value of an int or a float
        float mMax = 0.f;

        /// a Math::Vector3 is a color, red, green and blue, and is shown as one; a Math::Vector4 is always a color
        bool mColor = false;

        /// names of the values of an enum, in the order of their values from 0
        std::vector<std::string> mChoices;

        /// the value is shown but not edited in the editor
        bool mReadOnly = false;

        /// the value is saved but not shown in the editor
        bool mHidden = false;
    };

    /// PropertyBase class, a value of a component that is saved with the scene and shown in the editor, what every Property has in common; the
    /// component keeps a list of its properties in the order they are declared
    class PropertyBase
    {
        CLASS_NO_DEFAULT_CTOR(PropertyBase);
        CLASS_NO_COPY_MOVE(PropertyBase);

    public:
        /// name, the key of the value in the scene and the name the editor shows
        [[nodiscard]] const std::string &GetName() const;

        /// options
        [[nodiscard]] const PropertyOptions &GetOptions() const;

        /// serialize the value, nothing is written while it is the default
        virtual void Serialize(Serialized::Type &out, bool packed) const = 0;

        /// deserialize the value, the default when it is not there, throws std::runtime_error when it is not of the type of the property
        virtual void Deserialize(const Serialized::Type &in, bool packed) = 0;

        /// put the value back to the default
        virtual void Reset() = 0;

#ifdef EDITOR
        /// add the property the editor shows, nothing for a hidden one
        virtual void GetEditorProperty(EditorProperties &properties) const = 0;

        /// take a value changed in the editor, false when it is not of the type of the property, the property is read only or the value is not one
        /// of the property, a number is clamped to the limits
        virtual bool SetEditorProperty(const EditorProperty &property) = 0;
#endif

    protected:
        /// constructs a property of a component, it is added to the list of the component
        explicit PropertyBase(Component &owner, std::string_view name, PropertyOptions options);

        /// destructor
        virtual ~PropertyBase() = default;

        /// write a value under the name
        void Write(Serialized::Type &out, bool packed, const Serialized::Type &value) const;

        /// read the value under the name, false when there is none
        bool Read(const Serialized::Type &in, bool packed, Serialized::Type &value) const;

        /// a float clamped to the limits, as it is when there are none
        [[nodiscard]] float Clamp(float value) const;

        /// an int clamped to the limits, as it is when there are none
        [[nodiscard]] int Clamp(int value) const;

        /// whether an index is one of the choices, any index is when there are no choices
        [[nodiscard]] bool IsChoice(int index) const;

        /// throw the error of a serialized value that is not of the type of the property
        [[noreturn]] void Fail(std::string_view expected) const;

#ifdef EDITOR
        /// the property the editor shows, with its value and its default
        [[nodiscard]] EditorProperty MakeEditorProperty(EditorProperty::Type type, EditorProperty::Value value, EditorProperty::Value defaultValue) const;
#endif

    private:
        /// name
        std::string mName;

        /// name packed
        Hash mNamePacked = HASH_INVALID;

        /// options
        PropertyOptions mOptions;
    };

    /// Lumen Hidden namespace
    namespace Hidden
    {
        /// whether a type is a smart pointer of an asset
        template <typename T>
        struct IsAssetPtr : std::false_type {};

        /// a smart pointer of a class derived from Asset
        template <typename A>
        struct IsAssetPtr<std::shared_ptr<A>> : std::bool_constant<std::is_base_of_v<Asset, A>> {};
    }

    /// Property class, a value of a component that is saved with the scene and shown in the editor, declared as a member of the component with its
    /// name, its default and its options: Property<float> mSpeed { *this, "Speed", 90.f, { .mMin = 0.f, .mMax = 360.f } }; a value is a bool, an
    /// int, a float, a std::string, a Math::Vector3, a Math::Vector4 (a color), an enum (with the names of its values as choices) or the smart
    /// pointer of an asset (MeshPtr, MaterialPtr, TexturePtr, ShaderPtr), saved by its UUID, without an asset by default
    template <typename T>
    class Property final : public PropertyBase
    {
    public:
        /// whether the value is the smart pointer of an asset
        static constexpr bool cIsAsset = Hidden::IsAssetPtr<T>::value;

        static_assert(std::is_same_v<T, bool> || std::is_same_v<T, int> || std::is_same_v<T, float> || std::is_same_v<T, std::string> ||
            std::is_same_v<T, Math::Vector3> || std::is_same_v<T, Math::Vector4> || std::is_enum_v<T> || cIsAsset,
            "a Property is a bool, an int, a float, a std::string, a Math::Vector3, a Math::Vector4, an enum or the smart pointer of an asset");

        /// constructs a property of a component with its default value, it starts at the default
        explicit Property(Component &owner, std::string_view name, const T &defaultValue, PropertyOptions options = {}) :
            PropertyBase(owner, name, std::move(options)), mValue(defaultValue), mDefault(defaultValue)
        {
#ifdef EDITOR
            if constexpr (cIsAsset)
            {
                mReload = std::make_unique<ReloadSubscription>([this](const std::string &oldPath, const std::string &path) { Reload(oldPath, path); });
            }
#endif
        }

        /// the value
        [[nodiscard]] const T &Get() const { return mValue; }

        /// the value
        operator const T &() const { return mValue; }

        /// a member of the value, of the asset of a smart pointer
        auto operator->() const
        {
            if constexpr (cIsAsset)
            {
                return mValue.get();
            }
            else
            {
                return &mValue;
            }
        }

        /// whether there is an asset, for the smart pointer of an asset
        explicit operator bool() const requires cIsAsset { return static_cast<bool>(mValue); }

        /// set the value, it is not clamped to the limits
        void Set(const T &value) { mValue = value; }

        /// set the value, it is not clamped to the limits
        Property &operator=(const T &value)
        {
            mValue = value;
            return *this;
        }

        /// the default value
        [[nodiscard]] const T &GetDefault() const { return mDefault; }

        /// serialize the value, nothing is written while it is the default
        void Serialize(Serialized::Type &out, bool packed) const override
        {
            if (mValue == mDefault)
            {
                return;
            }
            Serialized::Type value;
            if constexpr (cIsAsset)
            {
                // an asset without a UUID can not be referenced
                if (!mValue || !AssetManager::SerializeReference(value, packed, *mValue))
                {
                    return;
                }
            }
            else if constexpr (std::is_enum_v<T>)
            {
                value = static_cast<int>(mValue);
            }
            else if constexpr (std::is_same_v<T, Math::Vector3>)
            {
                value = std::array { mValue.x, mValue.y, mValue.z };
            }
            else if constexpr (std::is_same_v<T, Math::Vector4>)
            {
                value = std::array { mValue.x, mValue.y, mValue.z, mValue.w };
            }
            else
            {
                value = mValue;
            }
            Write(out, packed, value);
        }

        /// deserialize the value, the default when it is not there, throws std::runtime_error when it is not of the type of the property; an
        /// asset that does not load is logged and leaves none
        void Deserialize(const Serialized::Type &in, bool packed) override
        {
            mValue = mDefault;
            Serialized::Type value;
            if (!Read(in, packed, value))
            {
                return;
            }
            if constexpr (std::is_same_v<T, bool>)
            {
                if (!value.is_boolean())
                {
                    Fail("a bool");
                }
                mValue = value.template get<bool>();
            }
            else if constexpr (std::is_same_v<T, int>)
            {
                if (!value.is_number_integer())
                {
                    Fail("an int");
                }
                mValue = Clamp(value.template get<int>());
            }
            else if constexpr (std::is_same_v<T, float>)
            {
                if (!value.is_number())
                {
                    Fail("a number");
                }
                mValue = Clamp(value.template get<float>());
            }
            else if constexpr (std::is_same_v<T, std::string>)
            {
                if (!value.is_string())
                {
                    Fail("a string");
                }
                mValue = value.template get<std::string>();
            }
            else if constexpr (std::is_same_v<T, Math::Vector3> || std::is_same_v<T, Math::Vector4>)
            {
                constexpr size_t size = std::is_same_v<T, Math::Vector3> ? 3 : 4;
                if (!value.is_array() || (value.size() != size) || !std::all_of(value.begin(), value.end(), [](const auto &item) { return item.is_number(); }))
                {
                    Fail((size == 3) ? "an array of 3 numbers" : "an array of 4 numbers");
                }
                float components[size];
                for (size_t i = 0; i < size; i++)
                {
                    components[i] = value[i].template get<float>();
                }
                mValue = T(components);
            }
            else if constexpr (std::is_enum_v<T>)
            {
                if (!value.is_number_integer() || !IsChoice(value.template get<int>()))
                {
                    Fail("the index of one of its choices");
                }
                mValue = static_cast<T>(value.template get<int>());
            }
            else
            {
                using AssetType = typename T::element_type;
                Expected<AssetPtr> assetExp = AssetManager::LoadReference(AssetType::Type(), value, packed);
                if (!assetExp.HasValue())
                {
                    DebugLog::Warning("Unable to load the asset of the property {}, {}", GetName(), assetExp.Error());
                    mValue = nullptr;
                    return;
                }
                mValue = std::static_pointer_cast<AssetType>(assetExp.Value());
            }
        }

        /// put the value back to the default
        void Reset() override
        {
            mValue = mDefault;
        }

#ifdef EDITOR
        /// add the property the editor shows, nothing for a hidden one
        void GetEditorProperty(EditorProperties &properties) const override
        {
            if (GetOptions().mHidden)
            {
                return;
            }
            if constexpr (std::is_same_v<T, bool>)
            {
                properties.push_back(MakeEditorProperty(EditorProperty::Type::Bool, ToValue(mValue), ToValue(mDefault)));
            }
            else if constexpr (std::is_same_v<T, int>)
            {
                properties.push_back(MakeEditorProperty(EditorProperty::Type::Int, ToValue(mValue), ToValue(mDefault)));
            }
            else if constexpr (std::is_same_v<T, float>)
            {
                properties.push_back(MakeEditorProperty(EditorProperty::Type::Float, ToValue(mValue), ToValue(mDefault)));
            }
            else if constexpr (std::is_same_v<T, std::string>)
            {
                properties.push_back(MakeEditorProperty(EditorProperty::Type::String, ToValue(mValue), ToValue(mDefault)));
            }
            else if constexpr (std::is_same_v<T, Math::Vector3>)
            {
                properties.push_back(MakeEditorProperty(GetOptions().mColor ? EditorProperty::Type::Color3 : EditorProperty::Type::Vector3, ToValue(mValue), ToValue(mDefault)));
            }
            else if constexpr (std::is_same_v<T, Math::Vector4>)
            {
                properties.push_back(MakeEditorProperty(EditorProperty::Type::Color, ToValue(mValue), ToValue(mDefault)));
            }
            else if constexpr (std::is_enum_v<T>)
            {
                EditorProperty property = MakeEditorProperty(EditorProperty::Type::Choice, ToValue(static_cast<int>(mValue)), ToValue(static_cast<int>(mDefault)));
                property.mChoices = GetOptions().mChoices;
                properties.push_back(std::move(property));
            }
            else
            {
                EditorProperty property = MakeEditorProperty(EditorProperty::Type::Asset, ToValue(mValue ? mValue->Path().generic_string() : std::string()), ToValue(std::string()));
                property.mAssetType = static_cast<Hash>(T::element_type::Type());
                properties.push_back(std::move(property));
            }
        }

        /// take a value changed in the editor, false when it is not of the type of the property, the property is read only or the value is not one
        /// of the property, a number is clamped to the limits; an asset is loaded from its path, the one in use stays when it does not load, an
        /// empty path leaves none
        bool SetEditorProperty(const EditorProperty &property) override
        {
            if (GetOptions().mReadOnly)
            {
                return false;
            }
            if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, std::string> || std::is_same_v<T, Math::Vector3> || std::is_same_v<T, Math::Vector4>)
            {
                const T *value = std::get_if<T>(&property.mValue);
                if (!value)
                {
                    return false;
                }
                mValue = *value;
            }
            else if constexpr (std::is_same_v<T, int> || std::is_same_v<T, float>)
            {
                const T *value = std::get_if<T>(&property.mValue);
                if (!value)
                {
                    return false;
                }
                mValue = Clamp(*value);
            }
            else if constexpr (std::is_enum_v<T>)
            {
                const int *index = std::get_if<int>(&property.mValue);
                if (!index || !IsChoice(*index))
                {
                    return false;
                }
                mValue = static_cast<T>(*index);
            }
            else
            {
                const std::string *path = std::get_if<std::string>(&property.mValue);
                if (!path)
                {
                    return false;
                }
                if (path->empty())
                {
                    mValue = nullptr;
                    return true;
                }
                using AssetType = typename T::element_type;
                Expected<AssetPtr> assetExp = AssetManager::Load(AssetType::Type(), *path);
                if (!assetExp.HasValue())
                {
                    DebugLog::Warning("Unable to load {} for the property {}, {}", *path, GetName(), assetExp.Error());
                    return false;
                }
                mValue = std::static_pointer_cast<AssetType>(assetExp.Value());
            }
            return true;
        }
#endif

    private:
#ifdef EDITOR
        /// a value of the editor holding exactly the type it is given
        template <typename U>
        [[nodiscard]] static EditorProperty::Value ToValue(const U &value)
        {
            return EditorProperty::Value(std::in_place_type<U>, value);
        }

        /// load the asset again when its source changed or moved, the one in use stays when the new one does not load
        void Reload(const std::string &oldPath, const std::string &path)
        {
            if constexpr (cIsAsset)
            {
                if (mValue && AssetManager::SamePath(mValue->Path(), oldPath))
                {
                    using AssetType = typename T::element_type;
                    Expected<AssetPtr> assetExp = AssetManager::Load(AssetType::Type(), path);
                    if (assetExp.HasValue())
                    {
                        mValue = std::static_pointer_cast<AssetType>(assetExp.Value());
                    }
                    else
                    {
                        DebugLog::Warning("Unable to reload {} for the property {}, {}", path, GetName(), assetExp.Error());
                    }
                }
            }
        }
#endif

        /// value
        T mValue;

        /// default value
        T mDefault;

#ifdef EDITOR
        /// subscription to the reloads of assets, only for an asset
        std::unique_ptr<ReloadSubscription> mReload;
#endif
    };
}
