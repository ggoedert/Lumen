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
    /// serialize
    void Serialize(Lumen::Serialized::Type &out, bool packed) const override;

    /// deserialize
    void Deserialize(const Lumen::Serialized::Type &in, bool packed) override;

    /// Update is called once per frame
    void Update() override;

#ifdef EDITOR
    /// get the properties the editor shows
    void GetEditorProperties(Lumen::EditorProperties &properties) const override;

    /// apply a property that was changed in the editor
    bool SetEditorProperty(const Lumen::EditorProperty &property) override;
#endif

private:
    /// constructs a sphere script
    explicit SphereScript(const Lumen::EntityWeakPtr &entity);

    /// creates a smart pointer version of the sphere script component
    static Lumen::ComponentPtr MakePtr(const Lumen::EngineWeakPtr &engine, const Lumen::EntityWeakPtr &entity);

    /// rotation speed, in degrees per second
    float mSpeed;
};
