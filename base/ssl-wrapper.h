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

#ifndef __MG_SSL_WRAPPER_H__
#define __MG_SSL_WRAPPER_H__

#include "noncopyable.h"
#include "macros.h"
#include "buffer.h"
#include "function-callbacks.h"

#include <string>
#include <memory>
#include <mutex>

#ifdef MG_HAVE_OPENSSL
#include <openssl/ssl.h>
#include <openssl/err.h>
#else
#warning "No SSL support"
typedef struct ssl_st SSL;
typedef struct bio_st BIO;
#endif

namespace mg
{
    class SslContext : public noncopyable
    {
    public:
        static std::shared_ptr<SslContext> createServer(const std::string &certPath,
                                                        const std::string &keyPath,
                                                        const std::string &caPath = "");

        static std::shared_ptr<SslContext> createClient(const std::string &caPath = "");

        SSL *createSsl() const;

        bool verifyClientCA(SSL *ssl) const;

    private:
#ifdef MG_HAVE_OPENSSL
        explicit SslContext(SSL_CTX *context) : _context(context) {}

        ~SslContext()
        {
            if (_context)
                SSL_CTX_free(_context);
            _context = nullptr;
        }

        SSL_CTX *_context;
#endif
        static void deleteSslContext(SslContext *p) { SAFE_DELETE(p); }

        static std::once_flag _init;
    };

    class SslComponent : public noncopyable, public std::enable_shared_from_this<SslComponent>
    {
    public:
        SslComponent(int socket, SSL *ssl, bool server);

        ~SslComponent();

        void setConnectionCallback(TcpConnectionCallback callback);

        void setMessageCallback(MessageDataCallback callback);

        enum class HANDSHAKE_STATE
        {
            HANDSHAKE_NONE = 0,
            HANDSHAKE_CONTINUE = 1,
            HANDSHAKE_CONTINUE_READ = 2,
            HANDSHAKE_CONTINUE_WRITE = 3,
            HANDSHAKE_ERROR = 5
        };

        inline bool isHandshaked() const
        {
#ifdef MG_HAVE_OPENSSL
            return ::SSL_is_init_finished(_ssl);
#else
            return false;
#endif
        }

        HANDSHAKE_STATE handshake();

        int receive(mg::Buffer &output, int &saveError);

        int send(mg::Buffer &input, int &saveError);

        int send(const void *data, int len, int &saveError);

        enum class SHUTDOWN_STATE
        {
            SHUTDOWN_NONE = 0,
            SHUTDOWN_ERROR = 1,
            SHUTDOWN_CONTINUE = 2,
            SHUTDOWN_COMPLETE = 3
        };

        SHUTDOWN_STATE shutdown();

    private:
        int _socket;
        SSL *_ssl;
        HANDSHAKE_STATE _state;
        bool _isServer;
    };
}

#endif // __MG_SSL_WRAPPER_H__