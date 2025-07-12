#ifndef __MG_MD5_HPP__
#define __MG_MD5_HPP__

#include "md5.h"

#include <string>

namespace mg
{
    const char hexval[16] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};

    inline std::string md5HashString(const std::string &s)
    {
        char digest[16] = {0};

        md5_state_t state;
        md5_init(&state);
        md5_append(&state, (const md5_byte_t *)s.c_str(), s.size());
        md5_finish(&state, (md5_byte_t *)digest);

        return std::string(digest, 16);
    }

    inline std::string md5HashHex(const std::string &s)
    {
        std::string hash = md5HashString(s);
        std::string hex;

        for (size_t i = 0; i < hash.size(); i++)
        {
            hex.push_back(hexval[(hexval[i] >> 4) & 0xF]);
            hex.push_back(hexval[hash[i] & 0xF]);
        }

        return hex;
    }
}

#endif // __MG_MD5_HPP__