//==============================================================================================================================================================================
/// \file
/// \brief     Camera
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lCamera.h"
#include "lEngine.h"
#include "lTransform.h"
#include "lSceneManager.h"

using namespace Lumen;

/// Camera::Impl class
class Camera::Impl
{
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class Camera;

public:
    /// constructs a camera
    explicit Impl(Camera &owner, const EngineWeakPtr &engine) : mOwner(owner), mEngine(engine) {}

    /// get the world matrix of the camera, the one of its entity, the identity without one
    void GetWorldMatrix(Math::Matrix44 &world) const
    {
        world = Math::Matrix44::cIdentity;
        if (auto entity = mOwner.Entity().lock())
        {
            if (auto transform = entity->Transform().lock())
            {
                transform->GetWorldMatrix(world);
            }
        }
    }

    /// post the camera of the frame, the view of the game is drawn from it
    void Run()
    {
        if (auto engine = mEngine.lock())
        {
            mOwner.Post(*engine, Engine::cGameView);
        }
    }

private:
    /// owner
    Camera &mOwner;

    /// engine pointer
    EngineWeakPtr mEngine;
};

//==============================================================================================================================================================================

DEFINE_COMPONENT_TYPEINFO(Camera);

/// constructs a camera with a background color
Camera::Camera(const EngineWeakPtr &engine, const EntityWeakPtr &entity) : Component(Type(), Name(), entity), mImpl(Camera::Impl::MakeUniquePtr(*this, engine)) {}

/// creates a smart pointer version of the camera component
ComponentPtr Camera::MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity)
{
    return ComponentPtr(new Camera(engine, entity));
}

/// serialize
void Camera::Serialize(Serialized::Type &out, bool packed) const
{
    SerializeCamera(out, packed);

    // if empty, set to object
    if (out.empty())
    {
        out = Serialized::Type::object();
    }
}

/// deserialize
void Camera::Deserialize(const Serialized::Type &in, bool packed)
{
    DeserializeCamera(in, packed);
}

/// get the world matrix of the camera, the one of its entity
void Camera::GetWorldMatrix(Math::Matrix44 &world) const
{
    mImpl->GetWorldMatrix(world);
}

/// run component, posts the camera of the frame
void Camera::Run()
{
    mImpl->Run();
}

#ifdef EDITOR
/// get the properties the editor shows
void Camera::GetEditorProperties(EditorProperties &properties) const
{
    GetCameraProperties(properties);
}

/// apply a property that was changed in the editor
bool Camera::SetEditorProperty(const EditorProperty &property)
{
    return SetCameraProperty(property);
}
#endif
