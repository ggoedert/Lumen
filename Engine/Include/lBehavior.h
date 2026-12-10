//==============================================================================================================================================================================
/// \file
/// \brief     Behavior interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lComponent.h"
#include "lPhysics.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Behavior);
    CLASS_WEAK_PTR_DEF(Behavior);

    /// Behavior class, the base of scripts: Start, then FixedUpdate at the fixed step and Update once per frame while the game plays, and OnDestroy
    class Behavior : public Component, public std::enable_shared_from_this<Behavior>
    {
        CLASS_NO_DEFAULT_CTOR(Behavior);
        CLASS_NO_COPY_MOVE(Behavior);

    public:
        /// constructor
        explicit Behavior(HashType type, std::string_view name, const EntityWeakPtr &entity);

        /// destructor
        ~Behavior() override;

        /// control enabled, a disabled behavior is not updated
        void Enable(bool enable);

        /// return enabled
        [[nodiscard]] bool Enabled();

        /// called once, before the first FixedUpdate or Update of the behavior
        virtual void Start() {}

        /// called at the fixed step, Application::FixedDeltaTime, zero or more times per frame before Update; physics is done here
        virtual void FixedUpdate() {}

        /// called once per frame
        virtual void Update() {}

        /// called once when the behavior leaves its entity, removed, or the entity destroyed or released with its scene, only after Start
        virtual void OnDestroy() {}

        /// called after a fixed step when the body of its entity began touching the body of another entity, both entities are told
        virtual void OnCollisionEnter(const Physics::Collision &collision) {}

        /// called after a fixed step when the body of its entity stopped touching the body of another entity, not when one of the bodies is removed
        virtual void OnCollisionExit(const Physics::Collision &collision) {}

    private:
        /// run component
        void Run() override;

        /// run component at the fixed step
        void FixedRun() override;

        /// the component leaves its entity
        void OnRemove() override;

        /// the body of its entity began or stopped touching another body
        void OnCollision(const Physics::Collision &collision, bool enter) override;

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
