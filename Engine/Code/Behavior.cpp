//==============================================================================================================================================================================
/// \file
/// \brief     Behavior
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lBehavior.h"

/// \cond
#include <algorithm>
/// \endcond

using namespace Lumen;

/// Behavior::Impl class
class Behavior::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs a behavior
    explicit Impl(Behavior &owner) : mOwner(owner), mEnabled(true) {}

    /// destructor
    ~Impl() = default;

public:
    /// control enabled
    void Enable(bool enable) { mEnabled = enable; }

    /// return enabled
    [[nodiscard]] bool Enabled() { return mEnabled; }

    /// run component
    void Run()
    {
        if (Enabled())
        {
#ifdef EDITOR
            bool doRun = false;
            if (auto entity = mOwner.Entity().lock())
            {
                Application &application = entity->GetApplication();
                doRun = (0.f != entity->GetApplication().DeltaTime()) || (application.GetState() == Application::State::Stopping);
            }
            if (doRun)
            {
                mOwner.Update();
            }
#else
            mOwner.Update();
#endif
        }
    }

    /// add a property declared by the behavior, two properties of one behavior never have the same name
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

        // a behavior with nothing to save is an empty object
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

    /// apply a property that was changed in the editor, then tell the behavior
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
    Behavior &mOwner;

    /// behaviour enabled
    bool mEnabled;

    /// properties declared by the behavior, members of it, in the order they are declared
    std::vector<PropertyBase *> mProperties;
};

//==============================================================================================================================================================================

/// constructor
Behavior::Behavior(HashType type, std::string_view name, const EntityWeakPtr &entity) :
    Component(type, name, entity), mImpl(Behavior::Impl::MakeUniquePtr(*this)) {}

/// destructor
Behavior::~Behavior() = default;

/// control enabled
void Behavior::Enable(bool enable) { mImpl->Enable(enable); }

/// return enabled
bool Behavior::Enabled() { return mImpl->Enabled(); }

/// run component
void Behavior::Run() { return mImpl->Run(); }

/// serialize the properties
void Behavior::Serialize(Serialized::Type &out, bool packed) const { mImpl->Serialize(out, packed); }

/// deserialize the properties
void Behavior::Deserialize(const Serialized::Type &in, bool packed) { mImpl->Deserialize(in, packed); }

#ifdef EDITOR
/// get the properties the editor shows
void Behavior::GetEditorProperties(EditorProperties &properties) const { mImpl->GetEditorProperties(properties); }

/// apply a property that was changed in the editor
bool Behavior::SetEditorProperty(const EditorProperty &property) { return mImpl->SetEditorProperty(property); }
#endif

/// add a property declared by the behavior
void Behavior::RegisterProperty(PropertyBase &property) { mImpl->RegisterProperty(property); }
