//==============================================================================================================================================================================
/// \file
/// \brief     Jolt lib, Jolt Physics simulates the rigid bodies; its defines must match the ones its library was built with (see CLAUDE.md)
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

// the features of the library: 16 bits object layers, SSE4.1 and SSE4.2 on x64, no AVX, and JPH_DEBUG in debug builds; without asserts, debug renderer, profiler,
// object stream and floating point exceptions, JPH::VerifyJoltVersionID checks them when physics initializes
#define JPH_OBJECT_LAYER_BITS 16
#if defined(_M_X64)
#define JPH_USE_SSE4_1
#define JPH_USE_SSE4_2
#endif
#ifdef _DEBUG
#define JPH_DEBUG
#endif

/// \cond
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
/// \endcond
