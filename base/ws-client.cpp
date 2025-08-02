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

#include "ws-client.h"

mg::ws::WsClient::WsClient(int domain, int type, EventLoop *loop,
                           const InternetAddress &address, const std::string &name)
    : TcpClient(domain, type, loop, address, name)
{
    ;
}

void mg::ws::WsClient::setConnectionCallback(const WsConnectionCallback &callback)
{
    this->_wsConnectionCallback = callback;
}

void mg::ws::WsClient::setMessageCallback(const WsMessageCallback &callback)
{
    this->_wsMessageCallback = callback;
}

void mg::ws::WsClient::setWriteCompleteCallback(const WsWriteCompleteCallback &callback)
{
    this->_wsWriteCompleteCallback = callback;
}

void mg::ws::WsClient::newConnection(int sockfd)
{
    assert(_loop->isInOwnerThread());
    InternetAddress localAddress(mg::Socket::getLocalAddress(sockfd));
    InternetAddress peerAddress(mg::Socket::getPeerAddress(sockfd));
    char buf[1024] = {0};
    snprintf(buf, sizeof(buf), "-%s#%d", localAddress.toIpPort().c_str(), ++_connectionID);
    std::string connectionName = _name + buf;

    WebSocketConnectionPointer connection = std::make_shared<WebSocketConnection>(_loop, connectionName, sockfd, true,
                                                                                  localAddress, peerAddress);
    connection->setConnectionCallback(_wsConnectionCallback);
    connection->setMessageCallback(_wsMessageCallback);
    connection->setWriteCompleteCallback(_wsWriteCompleteCallback);
    connection->setCloseCallback(std::bind(&WsClient::removeConntction, this, std::placeholders::_1));
    {
        std::lock_guard<std::mutex> guard(_mutex);
        this->_connection = connection;
    }

#ifdef MG_HAVE_OPENSSL
    if (this->_sslContext)
    {
        auto component = std::make_shared<SslComponent>(sockfd, this->_sslContext->createSsl(), false);
        connection->setComponent(std::move(component));
    }
#endif

    connection->connectionEstablished();
}
