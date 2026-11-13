//==============================================================================================================================================================================
/// \file
/// \brief     Dynamic descriptor heap
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"

#include "DescriptorHeap.h"

/// Lumen Windows NT10 namespace
namespace Lumen::Windows::NT10
{
    /// DynamicDescriptorHeap class
    class DynamicDescriptorHeap
    {
        CLASS_NO_DEFAULT_CTOR(DynamicDescriptorHeap);
        CLASS_NO_COPY_MOVE(DynamicDescriptorHeap);

    public:
        /// index id type
        using IndexType = size_t;

        /// invalid index id
        static constexpr IndexType InvalidIndex = static_cast<IndexType>(SIZE_MAX);

        /// constructs the heap, the last reservedSize descriptors are only given to allocations that ask for the reserve
        DynamicDescriptorHeap(ID3D12Device *device, int initialSize, int reservedSize);

        inline ID3D12DescriptorHeap *Heap() const noexcept { return mResourceDescriptors->Heap(); }

        inline D3D12_GPU_DESCRIPTOR_HANDLE GetGpuHandle(IndexType index) const { return mResourceDescriptors->GetGpuHandle(static_cast<size_t>(index)); }

        inline D3D12_CPU_DESCRIPTOR_HANDLE GetCpuHandle(IndexType index) const { return mResourceDescriptors->GetCpuHandle(static_cast<size_t>(index)); }

        IndexType GetIndex(D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle, D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle) const;

        IndexType Allocate(bool fromReserve = false);

        inline void Free(IndexType index) { if (index != InvalidIndex) mFreeIndices.push_back(index); }

    private:
        std::unique_ptr<DirectX::DescriptorHeap> mResourceDescriptors;
        std::vector<IndexType> mFreeIndices;
        size_t mReservedSize;
    };
}
