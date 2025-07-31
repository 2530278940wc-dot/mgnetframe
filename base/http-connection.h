#ifndef __MG_HTTP_CONNECTION_H__
#define __MG_HTTP_CONNECTION_H__

#include "tcp-connection.h"
#include "http-parser.h"

namespace mg
{
    namespace http
    {
        class HttpConnection : public TcpConnection
        {
        public:
            HttpConnection(EventLoop *loop, const std::string &name, int sockfd,
                           const InternetAddress &localAddress, const InternetAddress &peerAddress);

            ~HttpConnection();

            void setConnectionCallback(HttpConnectionCallback callback);

            void setMessageCallback(HttpMessageCallback callback);

            void setWriteCompleteCallback(HttpCompleteCallback callback);

            void connectionDestoryed() override;

            void send(http::HttpData &data);

        private:
            void onRead(TimeStamp time) override;

            void handleClose() override;

            void onWriteComplete() override;

            void onConnectionEstablished() override;

        private:
            mg::http::HttpData _request;
            HttpMessageCallback _httpMessageCallback;
            HttpConnectionCallback _httpConnectionCallback;
            HttpCompleteCallback _httpWriteCompleteCallback;
        };
    }
}

#endif // __MG_HTTP_CONNECTION_H__