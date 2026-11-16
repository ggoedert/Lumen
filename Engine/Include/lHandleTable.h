//==============================================================================================================================================================================
/// \file
/// \brief     table of items addressed by handles with generations
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lId.h"

/// \cond
#include <vector>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    /// HandleTable class, a handle holds the slot of its item and the generation of that slot, the handle of a removed item is not found again
    /// even when its slot holds another item
    template<typename T>
    class HandleTable
    {
        CLASS_NO_COPY_MOVE(HandleTable);

    public:
        /// constructs an empty table
        explicit HandleTable() = default;

        /// add an item, returns its handle
        Id::Type Add(T &&item)
        {
            size_t index;
            if (mFree.empty())
            {
                index = mSlots.size();
                L_CHECK_MSG(index < cIndexMask, "Too many items in a handle table");
                mSlots.emplace_back();
            }
            else
            {
                index = mFree.back();
                mFree.pop_back();
            }
            Slot &slot = mSlots[index];
            slot.mItem = std::move(item);
            slot.mUsed = true;
            mCount++;
            return (slot.mGeneration << cIndexBits) | index;
        }

        /// find the item of a handle, null when the handle is unknown or its item was removed
        [[nodiscard]] T *Find(Id::Type handle)
        {
            const size_t index = handle & cIndexMask;
            if ((index < mSlots.size()) && mSlots[index].mUsed && (mSlots[index].mGeneration == (handle >> cIndexBits)))
            {
                return &mSlots[index].mItem;
            }
            return nullptr;
        }

        /// remove the item of a handle and move it to the caller, false when the handle is unknown or its item was removed
        bool Remove(Id::Type handle, T &item)
        {
            T *found = Find(handle);
            if (!found)
            {
                return false;
            }
            item = std::move(*found);
            Slot &slot = mSlots[handle & cIndexMask];
            slot.mItem = T {};
            slot.mUsed = false;
            slot.mGeneration = (slot.mGeneration + 1) & cGenerationMask;
            mFree.push_back(handle & cIndexMask);
            mCount--;
            return true;
        }

        /// get the handles of all the items
        [[nodiscard]] std::vector<Id::Type> Handles() const
        {
            std::vector<Id::Type> handles;
            handles.reserve(mCount);
            for (size_t index = 0; index < mSlots.size(); index++)
            {
                if (mSlots[index].mUsed)
                {
                    handles.push_back((mSlots[index].mGeneration << cIndexBits) | index);
                }
            }
            return handles;
        }

        /// call a function with the handle and the item of each item, the function must not add or remove items
        template<typename Function>
        void ForEach(Function function)
        {
            for (size_t index = 0; index < mSlots.size(); index++)
            {
                if (mSlots[index].mUsed)
                {
                    function((mSlots[index].mGeneration << cIndexBits) | index, mSlots[index].mItem);
                }
            }
        }

        /// whether the table has no items
        [[nodiscard]] bool Empty() const { return mCount == 0; }

    private:
        /// bits of a handle that hold the slot index, the others hold the generation
        static constexpr int cIndexBits = 20;

        /// mask of the slot index in a handle
        static constexpr Id::Type cIndexMask = (static_cast<Id::Type>(1) << cIndexBits) - 1;

        /// mask of a generation, shifted down
        static constexpr Id::Type cGenerationMask = static_cast<Id::Type>(-1) >> cIndexBits;

        /// slot of the table
        struct Slot
        {
            /// item, default constructed while the slot is free
            T mItem = {};

            /// count of the items the slot has held, the handle of an item only matches while the slot holds it
            Id::Type mGeneration = 0;

            /// whether the slot holds an item
            bool mUsed = false;
        };

        /// slots
        std::vector<Slot> mSlots;

        /// indices of the free slots
        std::vector<size_t> mFree;

        /// count of items
        size_t mCount = 0;
    };
}
