//==============================================================================================================================================================================
/// \file
/// \brief     Behavior
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lBehavior.h"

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

    /// run component, update the behavior while the game plays
    void Run()
    {
        if (Enabled() && Plays())
        {
            EnsureStarted();
            mOwner.Update();
        }
    }

    /// run component at the fixed step, the application only does it while the game plays
    void FixedRun()
    {
        if (Enabled())
        {
            EnsureStarted();
            mOwner.FixedUpdate();
        }
    }

    /// the component leaves its entity, a behavior that never started has nothing to end
    void OnRemove()
    {
        if (mStarted)
        {
            mStarted = false;
            mOwner.OnDestroy();
        }
    }

    /// the body of the entity began or stopped touching another body, a disabled behavior is not told
    void OnCollision(const Physics::Collision &collision, bool enter)
    {
        if (Enabled())
        {
            EnsureStarted();
            if (enter)
            {
                mOwner.OnCollisionEnter(collision);
            }
            else
            {
                mOwner.OnCollisionExit(collision);
            }
        }
    }

private:
    /// whether the game plays: always in a game build, in the editor while time goes on
    [[nodiscard]] bool Plays() const
    {
#ifdef EDITOR
        if (auto entity = mOwner.Entity().lock())
        {
            Application &application = entity->GetApplication();
            return (0.f != application.DeltaTime()) || (application.GetState() == Application::State::Stopping);
        }
        return false;
#else
        return true;
#endif
    }

    /// call Start before the first update
    void EnsureStarted()
    {
        if (!mStarted)
        {
            mStarted = true;
            mOwner.Start();
        }
    }

    /// owner
    Behavior &mOwner;

    /// behaviour enabled
    bool mEnabled;

    /// whether Start was called
    bool mStarted = false;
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
void Behavior::Run() { mImpl->Run(); }

/// run component at the fixed step
void Behavior::FixedRun() { mImpl->FixedRun(); }

/// the component leaves its entity
void Behavior::OnRemove() { mImpl->OnRemove(); }

/// the body of its entity began or stopped touching another body
void Behavior::OnCollision(const Physics::Collision &collision, bool enter) { mImpl->OnCollision(collision, enter); }
