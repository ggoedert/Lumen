//==============================================================================================================================================================================
/// \file
/// \brief     Transform
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lTransform.h"

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// position token
    const std::string cPositionToken = std::string("Position");

    /// position token packed
    const Hash cPositionTokenPacked = Serialized::PackToken(cPositionToken);

    /// rotation token
    const std::string cRotationToken = std::string("Rotation");

    /// rotation token packed
    const Hash cRotationTokenPacked = Serialized::PackToken(cRotationToken);

    /// scale token
    const std::string cScaleToken = std::string("Scale");

    /// scale token packed
    const Hash cScaleTokenPacked = Serialized::PackToken(cScaleToken);
}

/// Transform::Impl class
class Transform::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs a transform
    explicit Impl(Transform &owner, const EntityWeakPtr &entity) : mOwner(owner), mEntity(entity) {}

    /// destroys transform, its parent no longer lists it
    ~Impl()
    {
        if (TransformPtr parent = mParent.lock())
        {
            parent->mImpl->RemoveChild(nullptr);
        }
    }

    /// serialize
    void Serialize(Serialized::Type &out, bool packed) const
    {
        // set position
        if (mPosition != Math::Vector3::cZero)
        {
            Serialized::SerializeValue(out, packed, Hidden::cPositionToken, Hidden::cPositionTokenPacked,
                std::array { mPosition.x, mPosition.y, mPosition.z });
        }

        // set rotation
        if (mRotation != Math::Quaternion::cIdentity)
        {
            Serialized::SerializeValue(out, packed, Hidden::cRotationToken, Hidden::cRotationTokenPacked,
                std::array { mRotation.x, mRotation.y, mRotation.z, mRotation.w });
        }

        // set scale
        if (mScale != Math::Vector3::cOne)
        {
            Serialized::SerializeValue(out, packed, Hidden::cScaleToken, Hidden::cScaleTokenPacked,
                std::array { mScale.x, mScale.y, mScale.z });
        }
    }

    /// deserialize
    void Deserialize(const Serialized::Type &in, bool packed)
    {
        Serialized::Type value;

        // get position
        mPosition = Math::Vector3::cZero;
        if (Serialized::DeserializeValue(in, packed, Hidden::cPositionToken, Hidden::cPositionTokenPacked, value))
        {
            if (value.size() != 3)
            {
                throw std::runtime_error(std::format("Unable to read Transform::Position"));
            }
            mPosition = Math::Vector3 { value.get<std::vector<float>>().data() };
        }

        // get rotation
        mRotation = Math::Quaternion::cIdentity;
        if (Serialized::DeserializeValue(in, packed, Hidden::cRotationToken, Hidden::cRotationTokenPacked, value))
        {
            if (value.size() != 4)
            {
                throw std::runtime_error(std::format("Unable to read Transform::Rotation"));
            }
            mRotation = Math::Vector4 { value.get<std::vector<float>>().data() };
        }

        // get scale
        mScale = Math::Vector3::cOne;
        if (Serialized::DeserializeValue(in, packed, Hidden::cScaleToken, Hidden::cScaleTokenPacked, value))
        {
            if (value.size() != 3)
            {
                throw std::runtime_error(std::format("Unable to read Transform::Scale"));
            }
            mScale = Math::Vector3 { value.get<std::vector<float>>().data() };
        }
    }

    /// get owning entity
    [[nodiscard]] EntityWeakPtr Entity() const { return mEntity; }

    /// get parent
    [[nodiscard]] const TransformWeakPtr &GetParent() const { return mParent; }

    /// set parent, an empty parent makes it a root
    void SetParent(const TransformWeakPtr &parent)
    {
        // a transform can not be its own ancestor, its world matrix would never end
        TransformPtr newParent = parent.lock();
        for (TransformPtr ancestor = newParent; ancestor; ancestor = ancestor->GetParent().lock())
        {
            if (ancestor.get() == &mOwner)
            {
                DebugLog::Error("Unable to set the parent of a transform, the parent is the transform itself or one of its descendants");
                return;
            }
        }

        // leave the children of the old parent, join the children of the new one
        TransformPtr oldParent = mParent.lock();
        if (oldParent != newParent)
        {
            if (oldParent)
            {
                oldParent->mImpl->RemoveChild(&mOwner);
            }
            if (newParent)
            {
                newParent->mImpl->mChildren.push_back(mOwner.weak_from_this());
            }
        }
        mParent = newParent;
    }

    /// get the children
    [[nodiscard]] std::vector<TransformWeakPtr> GetChildren() const { return mChildren; }

    /// remove a child, and the children that were destroyed
    void RemoveChild(const Transform *child)
    {
        RemoveFromVectorIf(mChildren, [child](const TransformWeakPtr &element) { TransformPtr lock = element.lock(); return !lock || (lock.get() == child); });
    }

    /// get position
    [[nodiscard]] const Math::Vector3 &GetPosition() const { return mPosition; }

    /// set position
    void SetPosition(const Math::Vector3 &position) { mPosition = position; }

    /// translate by x, y, z
    void Translate(float x, float y, float z)
    {
        mPosition.x += x;
        mPosition.y += y;
        mPosition.z += z;
    }

    /// get rotation
    [[nodiscard]] const Math::Quaternion &GetRotation() const { return mRotation; }

    /// set rotation
    void SetRotation(const Math::Quaternion &rotation) { mRotation = rotation; }

    /// rotate by euler angles in degrees
    void Rotate(float xAngle, float yAngle, float zAngle)
    {
        // apply rotation incrementally
        mRotation = mRotation * Math::Quaternion::FromYawPitchRoll(yAngle, xAngle, zAngle);

        // normalize to avoid drift over time
        mRotation.Normalize();
    }

    /// get scale
    [[nodiscard]] const Math::Vector3 &GetScale() const { return mScale; }

    /// set scale
    void SetScale(const Math::Vector3 &absoluteScale) { mScale = absoluteScale; }

    /// scale
    void Scale(const Math::Vector3 &relativeScale)
    {
        mScale.x *= relativeScale.x;
        mScale.y *= relativeScale.y;
        mScale.z *= relativeScale.z;
    }

    /// get world matrix
    void GetWorldMatrix(Math::Matrix44 &world) const
    {
        // the matrices are for row vectors, the one on the left is applied first: the local scale, rotation and translation, then the parent
        Math::Float44 translation = Math::Matrix44::Translation(mPosition);
        Math::Float44 rotation = Math::Matrix44::FromQuaternion(mRotation);
        Math::Float44 scale = Math::Matrix44::Scale(mScale);
        world = scale * rotation * translation;
        if (auto parentLock = mParent.lock())
        {
            Math::Matrix44 parentWorld;
            parentLock->mImpl->GetWorldMatrix(parentWorld);
            world = world * parentWorld;
        }
    }

    /// get the position in the world
    [[nodiscard]] Math::Vector3 GetWorldPosition() const
    {
        Math::Matrix44 world;
        GetWorldMatrix(world);
        return world.Row3(3);
    }

    /// set the position in the world, turned into the local position through the parent, left as it is under a parent scaled to nothing
    void SetWorldPosition(const Math::Vector3 &position)
    {
        TransformPtr parent = mParent.lock();
        if (!parent)
        {
            mPosition = position;
            return;
        }
        Math::Matrix44 parentWorld;
        parent->mImpl->GetWorldMatrix(parentWorld);
        Math::Matrix33 toParent;
        if (Math::Matrix33(parentWorld.Row3(0), parentWorld.Row3(1), parentWorld.Row3(2)).Inverse(toParent))
        {
            mPosition = (position - parentWorld.Row3(3)) * toParent;
        }
    }

    /// get the rotation in the world, the rotations of the parents and its own, the scales are left out
    [[nodiscard]] Math::Quaternion GetWorldRotation() const
    {
        Math::Quaternion rotation = mRotation;
        for (TransformPtr parent = mParent.lock(); parent; parent = parent->GetParent().lock())
        {
            rotation = parent->GetRotation() * rotation;
        }
        rotation.Normalize();
        return rotation;
    }

    /// set the rotation in the world, turned into the local rotation through the rotation of the parent
    void SetWorldRotation(const Math::Quaternion &rotation)
    {
        mRotation = rotation;
        if (TransformPtr parent = mParent.lock())
        {
            Math::Quaternion parentInverse;
            parent->mImpl->GetWorldRotation().Inverse(parentInverse);
            mRotation = parentInverse * rotation;
        }
        mRotation.Normalize();
    }

    /// get an axis of the transform in the world, without its length, the world axis when it has none
    [[nodiscard]] Math::Vector3 WorldAxis(size_t row, const Math::Vector3 &fallback) const
    {
        Math::Matrix44 world;
        GetWorldMatrix(world);
        Math::Vector3 axis = world.Row3(row);
        return axis.Normalize() ? axis : fallback;
    }

    /// move along the axes of the transform, by the local rotation, the scale is left out
    void TranslateLocal(const Math::Vector3 &offset)
    {
        const Math::Matrix44 rotation = Math::Matrix44::FromQuaternion(mRotation);
        mPosition += rotation.Row3(0) * offset.x + rotation.Row3(1) * offset.y + rotation.Row3(2) * offset.z;
    }

#ifdef EDITOR
    /// name of the position property
    inline static const char *sPositionProperty = "Position";

    /// name of the rotation property
    inline static const char *sRotationProperty = "Rotation";

    /// name of the scale property
    inline static const char *sScaleProperty = "Scale";

    /// get the properties the editor shows, the local position, rotation and scale
    void GetEditorProperties(EditorProperties &properties) const
    {
        // the angles set from the editor are shown while the rotation is still the one they gave, the angles read from a rotation
        // are not always the ones that were typed
        const Math::Vector3 angles = (mRotation == mEditorRotation) ? mEditorAngles : mRotation.ToEulerAngles();
        properties.push_back({ sPositionProperty, EditorProperty::Type::Vector3, mPosition });
        properties.push_back({ sRotationProperty, EditorProperty::Type::Angles, angles });
        properties.push_back({ sScaleProperty, EditorProperty::Type::Vector3, mScale });
    }

    /// apply a property that was changed in the editor
    bool SetEditorProperty(const EditorProperty &property)
    {
        const Math::Vector3 *value = std::get_if<Math::Vector3>(&property.mValue);
        if (!value)
        {
            return false;
        }
        if (property.mName == sPositionProperty)
        {
            mPosition = *value;
        }
        else if (property.mName == sRotationProperty)
        {
            mRotation = Math::Quaternion::FromYawPitchRoll(value->y, value->x, value->z);
            mEditorAngles = *value;
            mEditorRotation = mRotation;
        }
        else if (property.mName == sScaleProperty)
        {
            mScale = *value;
        }
        else
        {
            return false;
        }
        return true;
    }

    /// Euler angles set from the editor
    Math::Vector3 mEditorAngles;

    /// rotation that the angles set from the editor gave
    Math::Quaternion mEditorRotation;
#endif

    /// owner
    Transform &mOwner;

    /// owning entity
    EntityWeakPtr mEntity;

    /// parent transform
    TransformWeakPtr mParent;

    /// children, the transforms that have this one as parent
    std::vector<TransformWeakPtr> mChildren;

    /// position
    Math::Vector3 mPosition;

    /// rotation
    Math::Quaternion mRotation;

    /// scale
    Math::Vector3 mScale = Math::Vector3::cOne;
};

//==============================================================================================================================================================================

/// constructor
Transform::Transform(const EntityWeakPtr &entity) : Object(Type()), mImpl(Transform::Impl::MakeUniquePtr(*this, entity)) {}

/// destructor
Transform::~Transform() = default;

/// creates a smart pointer version of the transform component
TransformPtr Transform::MakePtr(const EntityWeakPtr &entity)
{
    return TransformPtr(new Transform(entity));
}

/// serialize
void Transform::Serialize(Serialized::Type &out, bool packed) const
{
    mImpl->Serialize(out, packed);
}

/// deserialize
void Transform::Deserialize(const Serialized::Type &in, bool packed)
{
    mImpl->Deserialize(in, packed);
}

/// get owning entity
EntityWeakPtr Transform::Entity() const
{
    return mImpl->Entity();
}

/// get parent
const TransformWeakPtr &Transform::GetParent() const
{
    return mImpl->GetParent();
}

/// set parent, an empty parent makes it a root
void Transform::SetParent(const TransformWeakPtr &parent)
{
    return mImpl->SetParent(parent);
}

/// get the children
std::vector<TransformWeakPtr> Transform::GetChildren() const
{
    return mImpl->GetChildren();
}

/// get position
const Math::Vector3 &Transform::GetPosition() const
{
    return mImpl->GetPosition();
}

/// set position
void Transform::SetPosition(const Math::Vector3 &position)
{
    return mImpl->SetPosition(position);
}

/// translate by x, y, z
void Transform::Translate(float x, float y, float z)
{
    mImpl->Translate(x, y, z);
}

/// get rotation
[[nodiscard]] const Math::Quaternion &Transform::GetRotation() const
{
    return mImpl->GetRotation();
}

/// set rotation
void Transform::SetRotation(const Math::Quaternion &rotation)
{
    return mImpl->SetRotation(rotation);
}

/// rotate by euler angles in degrees
void Transform::Rotate(float xAngle, float yAngle, float zAngle)
{
    mImpl->Rotate(xAngle, yAngle, zAngle);
}

/// get scale
[[nodiscard]] const Math::Vector3 &Transform::GetScale() const
{
    return mImpl->GetScale();
}

/// set scale
void Transform::SetScale(const Math::Vector3 &absoluteScale)
{
    mImpl->SetScale(absoluteScale);
}

/// scale
void Transform::Scale(const Math::Vector3 &relativeScale)
{
    mImpl->Scale(relativeScale);
}

/// get world matrix
void Transform::GetWorldMatrix(Math::Matrix44 &world) const
{
    return mImpl->GetWorldMatrix(world);
}

/// get the position in the world
Math::Vector3 Transform::GetWorldPosition() const
{
    return mImpl->GetWorldPosition();
}

/// set the position in the world
void Transform::SetWorldPosition(const Math::Vector3 &position)
{
    mImpl->SetWorldPosition(position);
}

/// get the rotation in the world
Math::Quaternion Transform::GetWorldRotation() const
{
    return mImpl->GetWorldRotation();
}

/// set the rotation in the world
void Transform::SetWorldRotation(const Math::Quaternion &rotation)
{
    mImpl->SetWorldRotation(rotation);
}

/// get the direction the transform faces in the world, its +Z axis
Math::Vector3 Transform::Forward() const
{
    return mImpl->WorldAxis(2, Math::Vector3(0.f, 0.f, 1.f));
}

/// get the right of the transform in the world, its +X axis
Math::Vector3 Transform::Right() const
{
    return mImpl->WorldAxis(0, Math::Vector3(1.f, 0.f, 0.f));
}

/// get the up of the transform in the world, its +Y axis
Math::Vector3 Transform::Up() const
{
    return mImpl->WorldAxis(1, Math::Vector3(0.f, 1.f, 0.f));
}

/// move along the axes of the transform
void Transform::TranslateLocal(const Math::Vector3 &offset)
{
    mImpl->TranslateLocal(offset);
}

#ifdef EDITOR
/// get the properties the editor shows
void Transform::GetEditorProperties(EditorProperties &properties) const
{
    mImpl->GetEditorProperties(properties);
}

/// apply a property that was changed in the editor
bool Transform::SetEditorProperty(const EditorProperty &property)
{
    return mImpl->SetEditorProperty(property);
}
#endif
