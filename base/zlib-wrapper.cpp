/*
 * Copyright (c) 2025 mogaitesheng
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "zlib-wrapper.h"
#include "log.h"

bool mg::zlib::compress(const std::string &input, std::string &output, LEVEL level)
{
    return zlib::compress(const_cast<char *>(input.data()), input.size(), output, level);
}

bool mg::zlib::compress(void *input, size_t inputLen, std::string &output, LEVEL level)
{
    ulong limit = ::compressBound(inputLen);
    output.resize(limit);
    int ret = ::compress2(reinterpret_cast<Bytef *>(const_cast<char *>(output.data())),
                          &limit, reinterpret_cast<const Bytef *>(input), inputLen,
                          static_cast<int>(level));
    if (ret != Z_OK)
        return false;
    output.resize(limit);
    return true;
}

bool mg::zlib::decompress(const std::string &input, std::string &output)
{
    return zlib::decompress(const_cast<char *>(input.data()), input.size(), output);
}

bool mg::zlib::decompress(void *input, size_t inputLen, std::string &output)
{
    z_stream zs;
    zs.zalloc = (alloc_func)0;
    zs.zfree = (free_func)0;
    zs.opaque = (voidpf)0;
    if (::inflateInit2(&zs, 0) != Z_OK)
        return false;

    int buffSize = 4096, total = 0;
    output.resize(buffSize);
    zs.next_in = static_cast<Bytef *>(input);
    zs.avail_in = inputLen;
    int ret;
    do
    {
        zs.next_out = reinterpret_cast<Bytef *>(&output[total]);
        size_t len = output.size() - total;
        zs.avail_out = len;
        ret = ::inflate(&zs, Z_NO_FLUSH);
        if (ret != Z_OK && ret != Z_STREAM_END)
        {
            LOG_ERROR("decompress error: {}", zs.msg);
            ::inflateEnd(&zs);
            return false;
        }

        total += len - zs.avail_out;
        output.resize(total);

        if (ret != Z_STREAM_END) // need more capacity
            output.resize(total + buffSize);
    } while (ret != Z_STREAM_END);

    ::inflateEnd(&zs);
    return true;
}
