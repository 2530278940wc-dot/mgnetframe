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

#include "ssl-wrapper.h"
#include "log.h"
#include "tcp-connection.h"

std::once_flag mg::SslContext::_init = {};

#ifdef MG_HAVE_OPENSSL

auto loadLibrary = [](std::once_flag &flag) -> void
{
    std::call_once(flag, []()
                   {
                       SSL_library_init();
                       OpenSSL_add_all_algorithms();
                       SSL_load_error_strings(); //
                   });
};

#endif

std::shared_ptr<mg::SslContext> mg::SslContext::createServer(const std::string &certPath,
                                                             const std::string &keyPath,
                                                             const std::string &caPath)
{
#ifdef MG_HAVE_OPENSSL
    loadLibrary(SslContext::_init);

    SSL_CTX *sslCtx = ::SSL_CTX_new(::TLS_server_method());
    if (sslCtx == nullptr)
    {
        LOG_ERROR("SSL_CTX_new failed, error: {}",
                  ::ERR_error_string(::ERR_get_error(), nullptr));
        return nullptr;
    }

    if (::SSL_CTX_use_certificate_file(sslCtx,
                                       certPath.c_str(),
                                       SSL_FILETYPE_PEM) <= 0)
    {
        LOG_ERROR("SSL_CTX_use_certificate_file failed, error message: {}",
                  ::ERR_error_string(::ERR_get_error(), nullptr));
        goto error;
    }

    if (::SSL_CTX_use_PrivateKey_file(sslCtx,
                                      keyPath.c_str(),
                                      SSL_FILETYPE_PEM) <= 0)
    {
        LOG_ERROR("SSL_CTX_use_PrivateKey_file failed, error message: {}",
                  ::ERR_error_string(::ERR_get_error(), nullptr));
        goto error;
    }

    if (::SSL_CTX_check_private_key(sslCtx) <= 0)
    {
        LOG_ERROR("certificate not compatible to private key: {}",
                  ::ERR_error_string(ERR_get_error(), nullptr));
        goto error;
    }

    if (!caPath.empty() && ::SSL_CTX_load_verify_locations(sslCtx,
                                                           caPath.c_str(),
                                                           nullptr) <= 0)
    {
        LOG_ERROR("SSL_CTX_load_verify_locations failed: {}",
                  ::ERR_error_string(ERR_get_error(), nullptr));
        goto error;
    }

    ::SSL_CTX_set_mode(sslCtx, SSL_MODE_ENABLE_PARTIAL_WRITE);
    ::SSL_CTX_set_verify(sslCtx, SSL_VERIFY_NONE, nullptr);
    return std::shared_ptr<SslContext>(new SslContext(sslCtx), deleteSslContext);

error:
    SSL_CTX_free(sslCtx);
    return nullptr;
#else
    return nullptr;
#endif
}

std::shared_ptr<mg::SslContext> mg::SslContext::createClient(const std::string &caPath)
{
#ifdef MG_HAVE_OPENSSL
    loadLibrary(SslContext::_init);

    SSL_CTX *sslCtx = ::SSL_CTX_new(::TLS_client_method());
    if (sslCtx == nullptr)
    {
        LOG_ERROR("SSL_CTX_new failed, error: {}",
                  ::ERR_error_string(::ERR_get_error(), nullptr));
        return nullptr;
    }

    if (!caPath.empty())
    {
        if (SSL_CTX_load_verify_locations(sslCtx, caPath.c_str(), nullptr) <= 0)
        {
            LOG_ERROR("SSL_CTX_load_verify_locations failed, error: {}",
                      ::ERR_error_string(::ERR_get_error(), nullptr));
            ::SSL_CTX_free(sslCtx);
            return nullptr;
        }
        SSL_CTX_set_verify(sslCtx, SSL_VERIFY_PEER, nullptr);
        SSL_CTX_set_verify_depth(sslCtx, 10);
    }

    ::SSL_CTX_set_mode(sslCtx, SSL_MODE_ENABLE_PARTIAL_WRITE);
    ::SSL_CTX_set_verify(sslCtx, SSL_VERIFY_PEER, nullptr);
    return std::shared_ptr<SslContext>(new SslContext(sslCtx), deleteSslContext);
#else
    return nullptr;
#endif
}

SSL *mg::SslContext::createSsl() const
{
#ifdef MG_HAVE_OPENSSL
    return _context ? ::SSL_new(_context) : nullptr;
#else
    return nullptr;
#endif
}

bool mg::SslContext::verifyClientCA(SSL *ssl) const
{
#ifdef MG_HAVE_OPENSSL
    if (ssl == nullptr)
        return false;

    int result = ::SSL_get_verify_result(ssl);
    if (result != X509_V_OK)
        return false;

    if (::SSL_get_peer_certificate(ssl) == nullptr)
        return false;

    return true;
#else
    return false;
#endif
}

mg::SslComponent::SslComponent(int socket, SSL *ssl, bool server)
    : _socket(socket), _ssl(ssl),
      _state(HANDSHAKE_STATE::HANDSHAKE_NONE),
      _isServer(server)
{
#ifdef MG_HAVE_OPENSSL
    ::SSL_set_fd(this->_ssl, socket);
#endif
}

mg::SslComponent::~SslComponent()
{
#ifdef MG_HAVE_OPENSSL
    if (this->_ssl)
    {
        ::SSL_free(this->_ssl);
        this->_ssl = nullptr;
    }
#endif
}

mg::SslComponent::HANDSHAKE_STATE mg::SslComponent::handshake()
{
#ifdef MG_HAVE_OPENSSL
    if (this->_state == HANDSHAKE_STATE::HANDSHAKE_NONE)
    {
        if (this->_isServer)
            ::SSL_set_accept_state(this->_ssl);
        else
            ::SSL_set_connect_state(this->_ssl);
        this->_state = HANDSHAKE_STATE::HANDSHAKE_CONTINUE;
    }

    int ret = ::SSL_do_handshake(this->_ssl);
    if (ret > 0)
    {
        this->_state = HANDSHAKE_STATE::HANDSHAKE_NONE;
        return this->_state;
    }

    int errror = ::SSL_get_error(this->_ssl, ret);
    switch (errror)
    {
    case SSL_ERROR_WANT_READ:
        return HANDSHAKE_STATE::HANDSHAKE_CONTINUE_READ;
    case SSL_ERROR_WANT_WRITE:
        return HANDSHAKE_STATE::HANDSHAKE_CONTINUE_WRITE;
    case SSL_ERROR_SSL:
    {
        char *err = ::ERR_error_string(::ERR_get_error(), nullptr);
        LOG_ERROR("socket[{}] SSL handshake error: {}", _socket, err);
        return HANDSHAKE_STATE::HANDSHAKE_ERROR;
    }
    }

    return HANDSHAKE_STATE::HANDSHAKE_ERROR;

#else
    return HANDSHAKE_STATE::HANDSHAKE_ERROR;
#endif
}

int mg::SslComponent::receive(mg::Buffer &output, int &saveError)
{
#ifdef MG_HAVE_OPENSSL
    int ret = 0, sum = 0;
    size_t chunkSize = 5120;
    output.ensureWriteSpace(chunkSize);
    do
    {
        ret = ::SSL_read(this->_ssl, output.writePeek(), output.writeableBytes());
        if (ret < 0)
        {
            saveError = ::SSL_get_error(this->_ssl, ret);
            if (saveError == SSL_ERROR_SYSCALL)
                return -1;
            else if (saveError == SSL_ERROR_WANT_READ ||
                     saveError == SSL_ERROR_WANT_WRITE ||
                     saveError == SSL_ERROR_ZERO_RETURN)
            {
                return sum;
            }
            else
            {
                char *err = ::ERR_error_string(saveError, nullptr);
                LOG_ERROR("socket[{}] SSL_read error: {}", _socket, err);
                return -1;
            }
        }
        output.addWriteBytes(ret);
        if (output.writeableBytes() == 0)
            output.ensureWriteSpace(chunkSize);
        sum += ret;
    } while (ret > 0);
    if (sum == 0 && ret == 0)
        saveError = ::SSL_get_error(_ssl, ret);
    return sum;
#else
    return -1;
#endif
}

int mg::SslComponent::send(mg::Buffer &output, int &saveError)
{
    return this->send(output.readPeek(), output.readableBytes(), saveError);
}

int mg::SslComponent::send(const void *data, int total, int &saveError)
{
#ifdef MG_HAVE_OPENSSL
    if (total == 0)
        return 0;
    int ret = ::SSL_write(this->_ssl, data, total);
    if (ret < 0)
    {
        saveError = ::SSL_get_error(this->_ssl, ret);
        char *err = ::ERR_error_string(saveError, nullptr);
        LOG_ERROR("socket[{}] SSL_read error: {} errno:{}", _socket, err, saveError);
        return -1;
    }
    return ret;
#else
    return -1;
#endif
}

mg::SslComponent::SHUTDOWN_STATE mg::SslComponent::shutdown()
{
#ifdef MG_HAVE_OPENSSL
    int ret = SSL_shutdown(_ssl);
    if (ret < 0)
    {
        int error = SSL_get_error(_ssl, ret);
        switch (error)
        {
        case SSL_ERROR_WANT_READ:
        case SSL_ERROR_WANT_WRITE:
            return SHUTDOWN_STATE::SHUTDOWN_COMPLETE;
        default:
            LOG_ERROR("socket[{}] SSL shutdown error: {}", this->_socket, error);
            return SHUTDOWN_STATE::SHUTDOWN_ERROR;
        }
    }
    else if (ret == 0)
        return SHUTDOWN_STATE::SHUTDOWN_CONTINUE;
    else
        return SHUTDOWN_STATE::SHUTDOWN_COMPLETE;
#else
    return SHUTDOWN_STATE::SHUTDOWN_COMPLETE;
#endif
}