//==============================================================================================================================================================================
/// \file
/// \brief     Object interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lHash.h"
#include "lEditorProperty.h"

/// Lumen namespace
namespace Lumen
{
    /// Object class
    class Object
    {
        CLASS_NO_DEFAULT_CTOR(Object);
        CLASS_NO_COPY_MOVE(Object);

    public:
        /// get type
        [[nodiscard]] HashType Type() const noexcept;

#ifdef EDITOR
        /// get the properties the editor shows for the object, none unless a derived class lists them
        virtual void GetEditorProperties(EditorProperties &properties) const {}

        /// apply a property that was changed in the editor, one of those GetEditorProperties lists, with its new value,
        /// returns false when the object has no such property or does not take the value
        virtual bool SetEditorProperty(const EditorProperty &property) { return false; }
#endif

    protected:
        /// constructs an object with type. called by derived classes
        explicit Object(HashType type);

        /// virtual destructor
        virtual ~Object();

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
