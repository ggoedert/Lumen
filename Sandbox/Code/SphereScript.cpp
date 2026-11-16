//==============================================================================================================================================================================
/// \file
/// \brief     sphere script
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "SphereScript.h"

#include "lTransform.h"
#include "lSceneManager.h"

DEFINE_COMPONENT_TYPEINFO(SphereScript);

/// default rotation speed
static constexpr float cDefaultSpeed = 90.f;

/// name of the speed, in the scene file and in the editor
static const std::string cSpeedToken = "Speed";

/// speed token packed
static constexpr Lumen::Hash cSpeedTokenPacked = Lumen::HashString("Speed");

/// constructs a sphere script with a background color
SphereScript::SphereScript(const Lumen::EntityWeakPtr &entity) : Behavior(Type(), Name(), entity), mSpeed(cDefaultSpeed) {}

/// creates a smart pointer version of the sphere script component
Lumen::ComponentPtr SphereScript::MakePtr(const Lumen::EngineWeakPtr &engine, const Lumen::EntityWeakPtr &entity)
{
    return Lumen::ComponentPtr(new SphereScript(entity));
}

/// serialize
void SphereScript::Serialize(Lumen::Serialized::Type &out, bool packed) const
{
    // set the speed, only when it differs from the default
    if (mSpeed != cDefaultSpeed)
    {
        Lumen::Serialized::SerializeValue(out, packed, cSpeedToken, cSpeedTokenPacked, mSpeed);
    }

    // if empty, set to object
    if (out.empty())
    {
        out = Lumen::Serialized::Type::object();
    }
}

/// deserialize
void SphereScript::Deserialize(const Lumen::Serialized::Type &in, bool packed)
{
    // get the speed
    Lumen::Serialized::Type value;
    mSpeed = cDefaultSpeed;
    if (Lumen::Serialized::DeserializeValue(in, packed, cSpeedToken, cSpeedTokenPacked, value) && value.is_number())
    {
        mSpeed = value.get<float>();
    }
}

#ifdef EDITOR
/// get the properties the editor shows
void SphereScript::GetEditorProperties(Lumen::EditorProperties &properties) const
{
    properties.push_back({ cSpeedToken, Lumen::EditorProperty::Type::Float, mSpeed });
}

/// apply a property that was changed in the editor
bool SphereScript::SetEditorProperty(const Lumen::EditorProperty &property)
{
    const float *value = std::get_if<float>(&property.mValue);
    if ((property.mName != cSpeedToken) || !value)
    {
        return false;
    }
    mSpeed = *value;
    return true;
}
#endif

/// update is called once per frame
void SphereScript::Update()
{
    // test rotate the sphere
    if (auto entity = Entity().lock())
    {
        float currentTime = entity->GetApplication().Time();
        float deltaTime = entity->GetApplication().DeltaTime();
        if (auto transform = entity->Transform().lock())
        {
            transform->Rotate(0.f, mSpeed * deltaTime, 0.f);
        }

        // test log messages at random intervals
        constexpr auto interval = 1.f; // 1 messages per second
        static auto nextLogTime = 0.f;
        if (currentTime >= nextLogTime)
        {
            nextLogTime = currentTime + interval;

            float r = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
            if (r < 0.65)
            {
                Lumen::DebugLog::Detail("SphereScript: Detail log message.");
            }
            else if (r < 0.85f)
            {
                Lumen::DebugLog::Info("SphereScript: Info log message.");
            }
            else if (r < 0.95f)
            {
                Lumen::DebugLog::Warning("SphereScript: Warning log message.");
            }
            else
            {
                Lumen::DebugLog::Error("SphereScript: Error log message.");
            }
        }
    }
}
