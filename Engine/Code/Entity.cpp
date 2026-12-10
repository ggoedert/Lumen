//==============================================================================================================================================================================
/// \file
/// \brief     entity
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lEntity.h"
#include "lGeometry.h"
#include "lRenderer.h"
#include "lTransform.h"
#include "lSceneManager.h"

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// transform token
    const std::string cTransformToken = std::string("Transform");

    /// transform token packed
    const Hash cTransformTokenPacked = Serialized::PackToken(cTransformToken);

    /// components token
    const std::string cComponentsToken = std::string("Components");

    /// components token packed
    const Hash cComponentsTokenPacked = Serialized::PackToken(cComponentsToken);
}

/// Entity::Impl class
class Entity::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class Entity;

public:
    /// constructs a entity
    explicit Impl(EntityWeakPtr &entity, Lumen::Application &application, std::string_view name);

    /// destroys entity
    ~Impl();

    /// serialize
    void Serialize(Serialized::Type &out, bool packed) const
    {
        // get transform
        Serialized::Type outTransform = {};
        mTransform->Serialize(outTransform, packed);
        if (!outTransform.empty())
        {
            Serialized::SerializeValue(out, packed, Hidden::cTransformToken, Hidden::cTransformTokenPacked, outTransform);
        }

        // get components, a slot emptied by a removal during a loop over them is skipped
        Serialized::Type outComponents = {};
        for (const ComponentPtr &componentPtr : mComponents)
        {
            if (!componentPtr)
            {
                continue;
            }
            Serialized::Type outComponent = {};
            componentPtr->Serialize(outComponent, packed);
            Serialized::SerializeValue(outComponents, packed, std::string(componentPtr->Name()), componentPtr->Type(), outComponent);
        }
        if (!outComponents.empty())
        {
            Serialized::SerializeValue(out, packed, Hidden::cComponentsToken, Hidden::cComponentsTokenPacked, outComponents);
        }

        // if empty, set to object
        if (out.empty())
        {
            out = Serialized::Type::object();
        }
    }

    /// deserialize
    void Deserialize(const Serialized::Type &in, bool packed)
    {
        // get transform
        Serialized::Type inTransform = {};
        Serialized::DeserializeValue(in, packed, Hidden::cTransformToken, Hidden::cTransformTokenPacked, inTransform);
        mTransform->Deserialize(inTransform, packed);

        // get components
        RemoveComponents();
        Serialized::Type inComponents = {};
        if (Serialized::DeserializeValue(in, packed, Hidden::cComponentsToken, Hidden::cComponentsTokenPacked, inComponents))
        {
            if (packed)
            {
                if (!inComponents.is_array())
                {
                    throw std::runtime_error(std::format("Unable to deserialize components, packed data must be an array"));
                }

                for (std::size_t i = 0; i + 1 < inComponents.size(); i += 2)
                {
                    const Hash type = inComponents[i].get<Hash>();
                    AddSerializedComponent(type, std::format("0x{:08X}", type), false)->Deserialize(inComponents[i + 1], packed);
                }
            }
            else
            {
                if (!inComponents.is_object())
                {
                    throw std::runtime_error(std::format("Unable to deserialize components, non-packed data must be an object"));
                }

                for (auto it = inComponents.begin(); it != inComponents.end(); ++it)
                {
                    // the name comes from a file, it is hashed without being registered as a type name, and the component made for the hash
                    // must have that name: another name with the same hash is not this component
                    const Hash type = HashString(it.key().c_str());
                    AddSerializedComponent(type, it.key(), true)->Deserialize(it.value(), packed);
                }
            }
        }
    }

    /// get transform
    [[nodiscard]] Application &GetApplication() { return mApplication; }

    /// get name
    [[nodiscard]] std::string_view Name() const { return mName; }

    /// set the name, an entity is not left without a name
    bool SetName(std::string_view name)
    {
        if (name.empty())
        {
            return false;
        }
        mName = name;
        return true;
    }

    /// get transform
    [[nodiscard]] TransformWeakPtr Transform() const noexcept { return mTransform; }

    /// get the parent entity, empty for a root
    [[nodiscard]] EntityWeakPtr GetParent() const
    {
        TransformPtr parent = mTransform->GetParent().lock();
        return parent ? parent->Entity() : EntityWeakPtr();
    }

    /// set the parent entity, an empty parent makes it a root
    void SetParent(const EntityWeakPtr &parent)
    {
        EntityPtr parentLock = parent.lock();
        mTransform->SetParent(parentLock ? parentLock->Transform() : TransformWeakPtr());
    }

    /// get the child entities
    [[nodiscard]] Entities GetChildren() const
    {
        Entities children;
        for (const TransformWeakPtr &child : mTransform->GetChildren())
        {
            if (TransformPtr childLock = child.lock())
            {
                children.push_back(childLock->Entity());
            }
        }
        return children;
    }

#ifdef EDITOR
    /// name of the name property
    inline static const char *sNameProperty = "Name";

    /// get the properties the editor shows, the name, then the transform and the components, objects with properties of their own
    void GetEditorProperties(EditorProperties &properties) const
    {
        properties.push_back({ sNameProperty, EditorProperty::Type::String, mName });
        properties.push_back({ "Transform", EditorProperty::Type::Object, ObjectWeakPtr(mTransform) });
        for (const ComponentPtr &component : mComponents)
        {
            if (!component)
            {
                continue;
            }

            // a component is shown by the name of its class, without the namespaces
            const std::string_view name = component->Name();
            const size_t scope = name.rfind("::");
            properties.push_back({ std::string((scope == std::string_view::npos) ? name : name.substr(scope + 2)), EditorProperty::Type::Object, ObjectWeakPtr(component) });
        }
    }

    /// apply a property that was changed in the editor, an entity is not left without a name
    bool SetEditorProperty(const EditorProperty &property)
    {
        const std::string *name = std::get_if<std::string>(&property.mValue);
        return (property.mName == sNameProperty) && name && SetName(*name);
    }
#endif

    /// get component
    [[nodiscard]] ComponentWeakPtr Component(Hash type) const noexcept;

    /// get all the components of a type
    [[nodiscard]] Components GetComponents(Hash type) const;

    /// add a component
    [[maybe_unused]] ComponentWeakPtr AddComponent(const EntityWeakPtr &entity, Hash type);

    /// remove a component of the entity, it is told first, false when it is not a component of the entity
    bool RemoveComponent(const ComponentWeakPtr &component);

    /// remove all the components, each is told first
    void RemoveComponents();

    /// the entity leaves its scene, destroyed or released with it, each component is told
    void OnRemove();

    /// a loop over the components in progress, the last one to end removes the slots emptied meanwhile
    struct ComponentLoop
    {
        CLASS_NO_COPY_MOVE(ComponentLoop);

        /// begins the loop
        explicit ComponentLoop(Impl &entity) : mEntity(entity) { mEntity.mComponentLoops++; }

        /// ends the loop
        ~ComponentLoop()
        {
            if ((--mEntity.mComponentLoops == 0) && mEntity.mComponentSlotsEmptied)
            {
                RemoveFromVector(mEntity.mComponents, nullptr);
                mEntity.mComponentSlotsEmptied = false;
            }
        }

        /// entity of the loop
        Impl &mEntity;
    };

    /// call a function with each component, the function may add components, from the next loop on, and remove them
    template<typename Function>
    void ForEachComponent(Function function)
    {
        ComponentLoop loop(*this);

        // the loop goes by index over the components that were here when it began, the vector only grows while it runs, the copy keeps the
        // component alive until its call returns, a removed component left its slot empty
        const size_t count = mComponents.size();
        for (size_t i = 0; i < count; i++)
        {
            if (ComponentPtr component = mComponents[i])
            {
                function(*component);
            }
        }
    }

    /// add the component of a serialized type, a type without a registered maker is a data error, so is a name that only shares the hash of a type
    ComponentPtr AddSerializedComponent(Hash type, const std::string &typeName, bool checkName)
    {
        ComponentPtr component = AddComponent(mOwner, type).lock();
        if (!component || (checkName && (component->Name() != typeName)))
        {
            throw std::runtime_error(std::format("Unable to deserialize components, unknown component type {}", typeName));
        }
        return component;
    }

protected:
    /// called on state change
    void OnState(Lumen::Application::State newState);

    /// run entity
    void Run();

    /// run entity at the fixed step
    void FixedRun();

    /// draw entity, with its renderer
    void Render();

private:
    /// owner
    const EntityWeakPtr mOwner;

    /// application reference
    Lumen::Application &mApplication;

    /// name
    std::string mName;

    /// transform
    TransformPtr mTransform;

    /// components, the entity owns them, a component removed during a loop over them leaves an empty slot until the loop ends
    std::vector<ComponentPtr> mComponents;

    /// count of the loops over the components that are in progress
    int mComponentLoops = 0;

    /// whether the components have empty slots to remove
    bool mComponentSlotsEmptied = false;
};

/// constructs a entity
Entity::Impl::Impl(EntityWeakPtr &entity, Lumen::Application &application, std::string_view name) :
    mOwner(entity), mApplication(application), mName(name), mTransform(Transform::MakePtr(entity)) {}

/// destroys entity, with its components
Entity::Impl::~Impl() = default;

/// get component
ComponentWeakPtr Entity::Impl::Component(Hash type) const noexcept
{
    for (const ComponentPtr &component : mComponents)
    {
        if (component && (component->Type() == type))
        {
            return component;
        }
    }
    return {};
}

/// get all the components of a type
Components Entity::Impl::GetComponents(Hash type) const
{
    Components result;
    for (const ComponentPtr &component : mComponents)
    {
        if (component && (component->Type() == type))
        {
            result.push_back(component);
        }
    }
    return result;
}

/// add a component
ComponentWeakPtr Entity::Impl::AddComponent(const EntityWeakPtr &entity, Hash type)
{
    // an entity draws with one renderer, a second one is refused here, where the caller can handle it
    if ((type == static_cast<Hash>(Renderer::Type())) && !Component(type).expired())
    {
        DebugLog::Error("Entity {} already has a renderer, the second one is not added", mName);
        return {};
    }

    ComponentPtr component = SceneManager::CreateComponent(mApplication.GetEngine(), entity, type);
    if (component)
    {
        mComponents.push_back(component);
    }
    return component;
}

/// remove a component of the entity
bool Entity::Impl::RemoveComponent(const ComponentWeakPtr &component)
{
    ComponentPtr componentPtr = component.lock();
    auto it = componentPtr ? std::find(mComponents.begin(), mComponents.end(), componentPtr) : mComponents.end();
    if (it == mComponents.end())
    {
        return false;
    }

    // inside a loop over the components the slot is emptied, removing it would move the components the loop has not reached yet; the
    // component is told after it left the list, what it does then does not find it again
    if (mComponentLoops > 0)
    {
        it->reset();
        mComponentSlotsEmptied = true;
    }
    else
    {
        mComponents.erase(it);
    }
    componentPtr->OnRemove();
    return true;
}

/// remove all the components
void Entity::Impl::RemoveComponents()
{
    std::vector<ComponentPtr> removed;
    if (mComponentLoops > 0)
    {
        removed = mComponents;
        std::fill(mComponents.begin(), mComponents.end(), nullptr);
        mComponentSlotsEmptied = true;
    }
    else
    {
        removed.swap(mComponents);
    }
    for (const ComponentPtr &component : removed)
    {
        if (component)
        {
            component->OnRemove();
        }
    }
}

/// the entity leaves its scene
void Entity::Impl::OnRemove()
{
    ForEachComponent([](Lumen::Component &component) { component.OnRemove(); });
}

/// called on state change
void Entity::Impl::OnState(Lumen::Application::State newState)
{
    ForEachComponent([newState](Lumen::Component &component) { component.OnState(newState); });
}

/// run entity
void Entity::Impl::Run()
{
    ForEachComponent([](Lumen::Component &component) { component.Run(); });
}

/// run entity at the fixed step
void Entity::Impl::FixedRun()
{
    ForEachComponent([](Lumen::Component &component) { component.FixedRun(); });
}

/// draw entity, an entity has at most one renderer
void Entity::Impl::Render()
{
    if (ComponentPtr renderer = Component(Renderer::Type()).lock())
    {
        static_pointer_cast<Renderer>(renderer)->Render();
    }
}

//==============================================================================================================================================================================

/// constructs a entity
Entity::Entity() : Object(Type()) {}

/// destroys entity
Entity::~Entity() = default;

/// custom smart pointer maker, the scene that asks for the entity owns it
EntityPtr Entity::MakePtr(Lumen::Application &application, std::string_view name)
{
    EntityPtr entity = EntityPtr(new Entity());
    EntityWeakPtr entityWeak = entity;
    entity->mImpl = std::make_unique<Entity::Impl>(entityWeak, application, name);
    return entity;
}

/// serialize
void Entity::Serialize(Serialized::Type &out, bool packed) const
{
    mImpl->Serialize(out, packed);
}

/// deserialize
void Entity::Deserialize(const Serialized::Type &in, bool packed)
{
    mImpl->Deserialize(in, packed);
}

/// get application
Application &Entity::GetApplication()
{
    return mImpl->GetApplication();
}

/// get name
std::string_view Entity::Name() const
{
    return mImpl->Name();
}

/// get transform
TransformWeakPtr Entity::Transform() const
{
    return mImpl->Transform();
}

/// get the parent entity, empty for a root
EntityWeakPtr Entity::GetParent() const
{
    return mImpl->GetParent();
}

/// set the parent entity, an empty parent makes it a root
void Entity::SetParent(const EntityWeakPtr &parent)
{
    mImpl->SetParent(parent);
}

/// get the child entities
Entities Entity::GetChildren() const
{
    return mImpl->GetChildren();
}

/// get component
ComponentWeakPtr Entity::Component(Hash type) const
{
    return mImpl->Component(type);
}

/// get all the components of a type
Components Entity::GetComponents(Hash type) const
{
    return mImpl->GetComponents(type);
}

/// get all the components
Components Entity::GetAllComponents() const
{
    Components result;
    for (const ComponentPtr &component : mImpl->mComponents)
    {
        if (component)
        {
            result.push_back(component);
        }
    }
    return result;
}

/// add a component
ComponentWeakPtr Entity::AddComponent(Hash type)
{
    return mImpl->AddComponent(shared_from_this(), type);
}

/// remove a component of the entity
bool Entity::RemoveComponent(const ComponentWeakPtr &component)
{
    return mImpl->RemoveComponent(component);
}

/// remove the first component of a type
bool Entity::RemoveComponent(Hash type)
{
    return mImpl->RemoveComponent(mImpl->Component(type));
}

/// set the name
bool Entity::SetName(std::string_view name)
{
    return mImpl->SetName(name);
}

/// called on state change
void Entity::OnState(Lumen::Application::State newState)
{
    mImpl->OnState(newState);
}

/// run entity
void Entity::Run()
{
    mImpl->Run();
}

/// run entity at the fixed step
void Entity::FixedRun()
{
    mImpl->FixedRun();
}

/// draw entity
void Entity::Render()
{
    mImpl->Render();
}

/// the entity leaves its scene
void Entity::OnRemove()
{
    mImpl->OnRemove();
}

#ifdef EDITOR
/// get the properties the editor shows
void Entity::GetEditorProperties(EditorProperties &properties) const
{
    mImpl->GetEditorProperties(properties);
}

/// apply a property that was changed in the editor
bool Entity::SetEditorProperty(const EditorProperty &property)
{
    return mImpl->SetEditorProperty(property);
}
#endif
