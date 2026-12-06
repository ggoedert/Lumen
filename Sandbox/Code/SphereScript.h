//==============================================================================================================================================================================
/// \file
/// \brief     sphere script interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "Sandbox.h"

#include "lBehavior.h"

/// SphereScript class
class SphereScript : public Lumen::Behavior
{
    CLASS_NO_DEFAULT_CTOR(SphereScript);
    CLASS_NO_COPY_MOVE(SphereScript);
    COMPONENT_TYPEINFO;

public:
    /// Update is called once per frame
    void Update() override;

private:
    /// constructs a sphere script
    explicit SphereScript(const Lumen::EntityWeakPtr &entity);

    /// creates a smart pointer version of the sphere script component
    static Lumen::ComponentPtr MakePtr(const Lumen::EngineWeakPtr &engine, const Lumen::EntityWeakPtr &entity);

    /// rotation speed, in degrees per second
    Lumen::Property<float> mSpeed { *this, "Speed", 90.f, { .mMin = 0.f, .mMax = 360.f } };
};
