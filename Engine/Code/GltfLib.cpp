//==============================================================================================================================================================================
/// \file
/// \brief     glTF lib for editor support, the implementation of cgltf, compiled once here
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

/// \cond
// cgltf calls fopen and strncpy, which the CRT deprecates and SDL checks make errors, the same as imgui.cpp does for itself
#define _CRT_SECURE_NO_WARNINGS
#define CGLTF_IMPLEMENTATION
#include "lGltfLib.h"
/// \endcond

#endif
