//==============================================================================================================================================================================
/// \file
/// \brief     Component
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lComponent.h"

/// \cond
#include <algorithm>
/// \endcond

using namespace Lumen;

/// Component::Impl class
class Component::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class Component;

public:
    /// constructs a component
    explicit Impl(Component &owner, std::string_view name, const EntityWeakPtr &entity) :
        mOwner(owner), mName(name), mEntity(entity) {}

    /// destroys component
    ~Impl() = default;

public:
    /// get name
    [[nodiscard]] std::string_view Name() const { return mName; }

    /// get owning entity
    [[nodiscard]] EntityWeakPtr Entity() const { return mEntity; }

    /// add a declared property, two properties of one component never have the same name
    void RegisterProperty(PropertyBase &property)
    {
        L_ASSERT(std::none_of(mProperties.begin(), mProperties.end(), [&](const PropertyBase *other) { return other->GetName() == property.GetName(); }));
        mProperties.push_back(&property);
    }

    /// serialize the properties
    void Serialize(Serialized::Type &out, bool packed) const
    {
        for (const PropertyBase *property : mProperties)
        {
            property->Serialize(out, packed);
        }

        // a component with nothing to save is an empty object
        if (out.empty())
        {
            out = Serialized::Type::object();
        }
    }

    /// deserialize the properties
    void Deserialize(const Serialized::Type &in, bool packed)
    {
        for (PropertyBase *property : mProperties)
        {
            property->Deserialize(in, packed);
        }
    }

#ifdef EDITOR
    /// get the properties the editor shows
    void GetEditorProperties(EditorProperties &properties) const
    {
        for (const PropertyBase *property : mProperties)
        {
            property->GetEditorProperty(properties);
        }
    }

    /// apply a property that was changed in the editor, then tell the component
    bool SetEditorProperty(const EditorProperty &editorProperty)
    {
        for (PropertyBase *property : mProperties)
        {
            if ((property->GetName() == editorProperty.mName) && !property->GetOptions().mHidden)
            {
                if (!property->SetEditorProperty(editorProperty))
                {
                    return false;
                }
                mOwner.OnPropertyChanged(property->GetName());
                return true;
            }
        }
        return false;
    }
#endif

private:
    /// owner
    Component &mOwner;

    /// name
    const std::string mName;

    /// owning entity
    EntityWeakPtr mEntity;

    /// properties declared by the component, members of it, in the order they are declared
    std::vector<PropertyBase *> mProperties;
};

//==============================================================================================================================================================================

/// constructs a component with type, name, and parent. called by derived classes
Component::Component(HashType type, std::string_view name, const EntityWeakPtr &entity) :
    Object(type), mImpl(Component::Impl::MakeUniquePtr(*this, name, entity)) {}

/// destructor
Component::~Component() = default;

/// serialize the declared properties
void Component::Serialize(Serialized::Type &out, bool packed) const
{
    mImpl->Serialize(out, packed);
}

/// deserialize the declared properties
void Component::Deserialize(const Serialized::Type &in, bool packed)
{
    mImpl->Deserialize(in, packed);
}

#ifdef EDITOR
/// get the properties the editor shows
void Component::GetEditorProperties(EditorProperties &properties) const
{
    mImpl->GetEditorProperties(properties);
}

/// apply a property that was changed in the editor
bool Component::SetEditorProperty(const EditorProperty &property)
{
    return mImpl->SetEditorProperty(property);
}
#endif

/// get name
std::string_view Component::Name() const
{
    return mImpl->Name();
}

/// get owning entity
EntityWeakPtr Component::Entity() const
{
    return mImpl->Entity();
}

/// add a declared property
void Component::RegisterProperty(PropertyBase &property)
{
    mImpl->RegisterProperty(property);
}
