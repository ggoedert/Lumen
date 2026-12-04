//==============================================================================================================================================================================
/// \file
/// \brief     SerializedData helper
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lSerializedData.h"

/// \cond
#include <unordered_map>
/// \endcond

using namespace Lumen;

/// hash of a token, the key of its value in packed data, checked in every build: two tokens with the same hash would read each other's values
Hash Serialized::PackToken(const std::string &token)
{
    // function local, the tokens are hashed during static initialization
    static std::unordered_map<Hash, std::string> tokens;
    const Hash hash = HashString(token.c_str());
    auto [tokenIt, added] = tokens.emplace(hash, token);
    L_CHECK_MSG(added || (tokenIt->second == token), "Hash collision detected for the serialization tokens '{}' and '{}'", tokenIt->second, token);
    return hash;
}
