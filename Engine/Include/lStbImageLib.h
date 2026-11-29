//==============================================================================================================================================================================
/// \file
/// \brief     stb_image lib for editor support, stb_image decodes PNG and JPEG images from memory for the import of textures
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#ifdef EDITOR

// only the decoders the importers use, and no file functions: every file is read through the file systems
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO

/// \cond
#include "stb_image.h"
/// \endcond

#endif
