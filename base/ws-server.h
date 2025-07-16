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

#ifndef _MG_WS_SERVER_H_
#define _MG_WS_SERVER_H_

#include "ws-connection.h"
#include "tcp-server.h"

namespace mg
{
    namespace ws
    {
        class WsServer final : public TcpServer
        {
        public:
            WsServer(EventLoop *loop, const InternetAddress &listenAddress,
                     const std::string &name, int domain = IPV4_DOMAIN, int type = TCP_SOCKET);

            void setConnectionCallback(const WsConnectionCallback &callback);

            void setMessageCallback(const WsMessageCallback &callback);

            void setWriteCompleteCallback(const WsWriteCompleteCallback &callback);

        private:
            void handleNewConnection(EventLoop *loop, const std::string &name, int fd,
                                     const mg::InternetAddress &local,
                                     const mg::InternetAddress &peer) override;

        private:
            WsConnectionCallback _wsConnectionCallback;
            WsMessageCallback _wsMessageCallback;
            WsWriteCompleteCallback _wsWriteCompleteCallback;
        };
    }
}

#endif // _MG_WS_SERVER_H_