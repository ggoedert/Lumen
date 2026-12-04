//==============================================================================================================================================================================
/// \file
/// \brief     SerializedData helper interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lHash.h"
#include "lUUID.h"

/// \cond
#include <nlohmann/json.hpp>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    /// Serialized namespace
    namespace Serialized
    {
        /// serialized type alias
        using Type = nlohmann::basic_json<nlohmann::ordered_map>;

        /// hash of a token, the key of its value in packed data, checked in every build: two tokens with the same hash would read each other's values
        Hash PackToken(const std::string &token);

        /// serialized value
        inline void SerializeValue(Type &out, bool packed, const std::string &key, const Hash &keyPacked, const Type &value)
        {
            if (packed)
            {
                out.push_back(keyPacked);
                out.push_back(value);
            }
            else
            {
                out[key] = value;
            }
        }

        /// deserialize value
        inline bool DeserializeValue(const Type &in, bool packed, std::string keyToken, Hash keyTokenPacked, Type &value)
        {
            if (packed)
            {
                if (in.is_array())
                {
                    for (size_t i = 1; i < in.size(); i += 2)
                    {
                        const auto &obj = in[i - 1];
                        if (obj.is_number_unsigned() && obj.get<Hash>() == keyTokenPacked)
                        {
                            value = in[i];
                            return true;
                        }
                    }
                }
            }
            else
            {
                if (in.contains(keyToken))
                {
                    value = in[keyToken];
                    return true;
                }
            }
            return false;
        }

        /// serialize UUID
        inline void SerializeUUID(Type &out, bool packed, const std::string &key, const Hash &keyPacked, const UUID &uuid)
        {
            if (packed)
            {
                const byte *ptr = reinterpret_cast<const byte *>(&uuid);
                out.push_back(keyPacked);
                out.push_back(Type::binary({ ptr, ptr + 8 }));
            }
            else
            {
                out[key] = UUIDToString(uuid);
            }
        }

        /// deserialize UUID
        inline bool DeserializeUUID(const Type &in, bool packed, std::string keyToken, Hash keyTokenPacked, UUID &uuid)
        {
            if (packed)
            {
                if (in.is_array())
                {
                    for (size_t i = 1; i < in.size(); i += 2)
                    {
                        const auto &obj = in[i - 1];
                        if (obj.is_number_unsigned() && obj.get<Hash>() == keyTokenPacked)
                        {
                            const auto &value = in[i];
                            if (value.is_binary())
                            {
                                const auto &binary = value.get_binary();
                                if (binary.size() == 8)
                                {
                                    uuid = *reinterpret_cast<const UUID *>(binary.data());
                                    return true;
                                }
                            }
                        }
                    }
                }
            }
            else
            {
                if (in.contains(keyToken) && in[keyToken].is_string())
                {
                    uuid = UUIDFromString(in[keyToken].get<std::string>());
                    return true;
                }
            }
            return false;
        }
    }
}
