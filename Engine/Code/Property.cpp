//==============================================================================================================================================================================
/// \file
/// \brief     Property
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lProperty.h"
#include "lComponent.h"

/// \cond
#include <algorithm>
#include <format>
#include <stdexcept>
/// \endcond

using namespace Lumen;

/// constructs a property of a component, it is added to the list of the component
PropertyBase::PropertyBase(Component &owner, std::string_view name, PropertyOptions options) :
    mName(name), mNamePacked(Serialized::PackToken(mName)), mOptions(std::move(options))
{
    owner.RegisterProperty(*this);
}

/// name, the key of the value in the scene and the name the editor shows
const std::string &PropertyBase::GetName() const
{
    return mName;
}

/// options
const PropertyOptions &PropertyBase::GetOptions() const
{
    return mOptions;
}

/// write a value under the name
void PropertyBase::Write(Serialized::Type &out, bool packed, const Serialized::Type &value) const
{
    Serialized::SerializeValue(out, packed, mName, mNamePacked, value);
}

/// read the value under the name, false when there is none
bool PropertyBase::Read(const Serialized::Type &in, bool packed, Serialized::Type &value) const
{
    return Serialized::DeserializeValue(in, packed, mName, mNamePacked, value);
}

/// a float clamped to the limits, as it is when there are none
float PropertyBase::Clamp(float value) const
{
    return (mOptions.mMin < mOptions.mMax) ? std::clamp(value, mOptions.mMin, mOptions.mMax) : value;
}

/// an int clamped to the limits, as it is when there are none
int PropertyBase::Clamp(int value) const
{
    return (mOptions.mMin < mOptions.mMax) ? std::clamp(value, static_cast<int>(mOptions.mMin), static_cast<int>(mOptions.mMax)) : value;
}

/// whether an index is one of the choices, any index is when there are no choices
bool PropertyBase::IsChoice(int index) const
{
    return mOptions.mChoices.empty() || ((index >= 0) && (static_cast<size_t>(index) < mOptions.mChoices.size()));
}

/// throw the error of a serialized value that is not of the type of the property
void PropertyBase::Fail(std::string_view expected) const
{
    throw std::runtime_error(std::format("the property {} is not {}", mName, expected));
}

#ifdef EDITOR
/// the property the editor shows, with its value and its default
EditorProperty PropertyBase::MakeEditorProperty(EditorProperty::Type type, EditorProperty::Value value, EditorProperty::Value defaultValue) const
{
    EditorProperty property(mName, type, false, mOptions.mMin, mOptions.mMax);
    property.mValue = std::move(value);
    property.mDefault = std::move(defaultValue);
    property.mReadOnly = mOptions.mReadOnly;
    return property;
}
#endif
