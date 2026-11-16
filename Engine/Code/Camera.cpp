//==============================================================================================================================================================================
/// \file
/// \brief     Camera
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lCamera.h"
#include "lEngine.h"
#include "lSetCamera.h"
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

    /// serialize
    void Serialize(Serialized::Type &out, bool packed) const
    {
        // set background color
        if (mBackgroundColor != Math::Vector4::cZero)
        {
            Serialized::SerializeValue(out, packed, Serialized::cBackgroundColorToken, Serialized::cBackgroundColorTokenPacked,
                std::array { mBackgroundColor.x, mBackgroundColor.y, mBackgroundColor.z, mBackgroundColor.w });
        }

        // set the projection, only what differs from the defaults
        if (mFieldOfView != cDefaultFieldOfView)
        {
            Serialized::SerializeValue(out, packed, Serialized::cFieldOfViewToken, Serialized::cFieldOfViewTokenPacked, mFieldOfView);
        }
        if (mNearPlane != cDefaultNearPlane)
        {
            Serialized::SerializeValue(out, packed, Serialized::cNearPlaneToken, Serialized::cNearPlaneTokenPacked, mNearPlane);
        }
        if (mFarPlane != cDefaultFarPlane)
        {
            Serialized::SerializeValue(out, packed, Serialized::cFarPlaneToken, Serialized::cFarPlaneTokenPacked, mFarPlane);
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
        Serialized::Type value;

        // get background color
        mBackgroundColor = Math::Vector4::cZero;
        if (Serialized::DeserializeValue(in, packed, Serialized::cBackgroundColorToken, Serialized::cBackgroundColorTokenPacked, value))
        {
            if (value.size() != 4)
            {
                throw std::runtime_error(std::format("Unable to read Camera::BackgroundColor"));
            }
            mBackgroundColor = Math::Vector4 { value.get<std::vector<float>>().data() };
        }

        // get the projection
        float fieldOfView = cDefaultFieldOfView;
        float nearPlane = cDefaultNearPlane;
        float farPlane = cDefaultFarPlane;
        if (Serialized::DeserializeValue(in, packed, Serialized::cFieldOfViewToken, Serialized::cFieldOfViewTokenPacked, value) && value.is_number())
        {
            fieldOfView = value.get<float>();
        }
        if (Serialized::DeserializeValue(in, packed, Serialized::cNearPlaneToken, Serialized::cNearPlaneTokenPacked, value) && value.is_number())
        {
            nearPlane = value.get<float>();
        }
        if (Serialized::DeserializeValue(in, packed, Serialized::cFarPlaneToken, Serialized::cFarPlaneTokenPacked, value) && value.is_number())
        {
            farPlane = value.get<float>();
        }
        if ((fieldOfView <= 0.f) || (fieldOfView >= 180.f) || (nearPlane <= 0.f) || (farPlane <= nearPlane))
        {
            throw std::runtime_error(std::format("Unable to read the projection of a Camera"));
        }
        mFieldOfView = fieldOfView;
        mNearPlane = nearPlane;
        mFarPlane = farPlane;
    }

    /// post the camera of the frame, with the world matrix of its entity
    void Run()
    {
        auto engine = mEngine.lock();
        auto entity = mOwner.Entity().lock();
        if (engine && entity)
        {
            if (auto transform = entity->Transform().lock())
            {
                Math::Matrix44 world;
                transform->GetWorldMatrix(world);
                engine->PostRenderCommand(SetCamera::MakeUniquePtr(world, mFieldOfView, mNearPlane, mFarPlane, mBackgroundColor));
            }
        }
    }

    /// get background color
    [[nodiscard]] const Math::Vector4 &GetBackgroundColor() const { return mBackgroundColor; }

    /// set background color
    void SetBackgroundColor(const Math::Vector4 &backgroundColor) { mBackgroundColor = backgroundColor; }

#ifdef EDITOR
    /// name of the background color property
    inline static const char *sBackgroundColorProperty = "Background Color";

    /// name of the field of view property
    inline static const char *sFieldOfViewProperty = "Field of View";

    /// name of the near plane property
    inline static const char *sNearPlaneProperty = "Near Plane";

    /// name of the far plane property
    inline static const char *sFarPlaneProperty = "Far Plane";

    /// get the properties the editor shows, the planes limit each other
    void GetEditorProperties(EditorProperties &properties) const
    {
        properties.push_back({ sBackgroundColorProperty, EditorProperty::Type::Color, mBackgroundColor });
        properties.push_back({ sFieldOfViewProperty, EditorProperty::Type::Float, mFieldOfView, 1.f, 179.f });
        properties.push_back({ sNearPlaneProperty, EditorProperty::Type::Float, mNearPlane, cPlaneGap, mFarPlane - cPlaneGap });
        properties.push_back({ sFarPlaneProperty, EditorProperty::Type::Float, mFarPlane, mNearPlane + cPlaneGap, 1000000.f });
    }

    /// apply a property that was changed in the editor, a value that gives no projection is not taken
    bool SetEditorProperty(const EditorProperty &property)
    {
        if (const Math::Vector4 *color = std::get_if<Math::Vector4>(&property.mValue))
        {
            if (property.mName == sBackgroundColorProperty)
            {
                mBackgroundColor = *color;
                return true;
            }
        }
        else if (const float *value = std::get_if<float>(&property.mValue))
        {
            if ((property.mName == sFieldOfViewProperty) && (*value > 0.f) && (*value < 180.f))
            {
                mFieldOfView = *value;
                return true;
            }
            if ((property.mName == sNearPlaneProperty) && (*value > 0.f) && (*value < mFarPlane))
            {
                mNearPlane = *value;
                return true;
            }
            if ((property.mName == sFarPlaneProperty) && (*value > mNearPlane))
            {
                mFarPlane = *value;
                return true;
            }
        }
        return false;
    }

    /// smallest distance the editor leaves between the planes, and before the near one
    static constexpr float cPlaneGap = 0.001f;
#endif

private:
    /// default vertical field of view, in degrees
    static constexpr float cDefaultFieldOfView = 45.f;

    /// default distance of the near plane
    static constexpr float cDefaultNearPlane = 0.1f;

    /// default distance of the far plane
    static constexpr float cDefaultFarPlane = 1000.f;

    /// owner
    Camera &mOwner;

    /// engine pointer
    EngineWeakPtr mEngine;

    /// background color
    Math::Vector4 mBackgroundColor;

    /// vertical field of view, in degrees
    float mFieldOfView = cDefaultFieldOfView;

    /// distance of the near plane
    float mNearPlane = cDefaultNearPlane;

    /// distance of the far plane
    float mFarPlane = cDefaultFarPlane;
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
    mImpl->Serialize(out, packed);
}

/// deserialize
void Camera::Deserialize(const Serialized::Type &in, bool packed)
{
    mImpl->Deserialize(in, packed);
}

/// get background color
const Math::Vector4 &Camera::GetBackgroundColor() const
{
    return mImpl->GetBackgroundColor();
}

/// set background color
void Camera::SetBackgroundColor(const Math::Vector4 &backgroundColor)
{
    mImpl->SetBackgroundColor(backgroundColor);
}

/// get the vertical field of view, in degrees
float Camera::GetFieldOfView() const
{
    return mImpl->mFieldOfView;
}

/// set the vertical field of view, in degrees
void Camera::SetFieldOfView(float fieldOfView)
{
    mImpl->mFieldOfView = fieldOfView;
}

/// get the distance of the near plane
float Camera::GetNearPlane() const
{
    return mImpl->mNearPlane;
}

/// get the distance of the far plane
float Camera::GetFarPlane() const
{
    return mImpl->mFarPlane;
}

/// set the distances of the near and far planes
void Camera::SetPlanes(float nearPlane, float farPlane)
{
    mImpl->mNearPlane = nearPlane;
    mImpl->mFarPlane = farPlane;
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
    mImpl->GetEditorProperties(properties);
}

/// apply a property that was changed in the editor
bool Camera::SetEditorProperty(const EditorProperty &property)
{
    return mImpl->SetEditorProperty(property);
}
#endif
