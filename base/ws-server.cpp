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

#include "ws-server.h"

mg::ws::WsServer::WsServer(EventLoop *loop, const InternetAddress &listenAddress,
                           const std::string &name, int domain, int type)
    : TcpServer(loop, listenAddress, name, domain, type)
{
    ;
}

void mg::ws::WsServer::setConnectionCallback(const WsConnectionCallback &callback)
{
    this->_wsConnectionCallback = callback;
}

void mg::ws::WsServer::setMessageCallback(const WsMessageCallback &callback)
{
    this->_wsMessageCallback = callback;
}

void mg::ws::WsServer::setWriteCompleteCallback(const WsWriteCompleteCallback &callback)
{
    this->_wsWriteCompleteCallback = callback;
}

void mg::ws::WsServer::handleNewConnection(EventLoop *loop, const std::string &name,
                                           int fd, const mg::InternetAddress &local,
                                           const mg::InternetAddress &peer)
{
    mg::WebSocketConnectionPointer connection = std::make_shared<WebSocketConnection>(loop, name, fd, false,
                                                                                      local, peer);

#ifdef MG_HAVE_OPENSSL
    if (this->_sslContext)
    {
        auto component = std::make_shared<SslComponent>(fd, this->_sslContext->createSsl(), true);
        connection->setComponent(std::move(component));
    }
#endif

    connection->setConnectionCallback(_wsConnectionCallback);
    connection->setMessageCallback(_wsMessageCallback);
    connection->setWriteCompleteCallback(_wsWriteCompleteCallback);
    connection->setCloseCallback(std::bind(&WsServer::removeConnection, this, std::placeholders::_1));
    this->_connectionMemo[name] = connection;

    loop->run(std::bind(&TcpConnection::connectionEstablished, connection.get()));
}