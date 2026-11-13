//==============================================================================================================================================================================
/// \file
/// \brief     Dynamic descriptor heap
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "DynamicDescriptorHeap.h"

#include "lDefs.h"

Lumen::Windows::NT10::DynamicDescriptorHeap::DynamicDescriptorHeap(ID3D12Device *device, int initialSize, int reservedSize) : mReservedSize(static_cast<size_t>(reservedSize))
{
    mResourceDescriptors = std::make_unique<DirectX::DescriptorHeap>(device, initialSize);
    mFreeIndices.reserve(initialSize);
    for (int n = initialSize; n > 0; n--)
    {
        mFreeIndices.push_back(n - 1);
    }
}

Lumen::Windows::NT10::DynamicDescriptorHeap::IndexType
    Lumen::Windows::NT10::DynamicDescriptorHeap::GetIndex(D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle, D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle) const
{
    IndexType cpuIndex = (cpuHandle.ptr - mResourceDescriptors->GetFirstCpuHandle().ptr) / mResourceDescriptors->Increment();
    IndexType gpuIndex = (gpuHandle.ptr - mResourceDescriptors->GetFirstGpuHandle().ptr) / mResourceDescriptors->Increment();
    L_ASSERT_MSG(cpuIndex == gpuIndex, "CPU and GPU descriptor handles do not match indices");
    return static_cast<IndexType>(cpuIndex);
}

Lumen::Windows::NT10::DynamicDescriptorHeap::IndexType Lumen::Windows::NT10::DynamicDescriptorHeap::Allocate(bool fromReserve)
{
    // a full heap is a runtime condition (it depends on how many textures are loaded), the caller decides how to go on without a descriptor,
    // the last descriptors are kept for the allocations the engine can not run without
    if (mFreeIndices.size() <= (fromReserve ? 0 : mReservedSize))
    {
        Lumen::DebugLog::Error("Descriptor heap is full, {} descriptors with {} of them reserved", mResourceDescriptors->Count(), mReservedSize);
        return InvalidIndex;
    }

    // get a free index
    Lumen::Windows::NT10::DynamicDescriptorHeap::IndexType index = mFreeIndices.back();
    mFreeIndices.pop_back();
    return index;
}
