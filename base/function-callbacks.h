#ifndef __MG_FUNCTION_CALLBACK_H__
#define __MG_FUNCTION_CALLBACK_H__

#include "time-stamp.h"

#include <functional>
#include <memory>

namespace mg
{
    namespace http
    {
        class HttpConnection;
        class HttpData;
    }

    namespace ws
    {
        class WebSocketConnection;
        enum class FRAMETYPE;
    }

    class Buffer;
    class TcpConnection;
    class Connector;
    using TcpConnectionPointer = std::shared_ptr<TcpConnection>;
    using HttpConnectionPointer = std::shared_ptr<http::HttpConnection>;
    using WebSocketConnectionPointer = std::shared_ptr<ws::WebSocketConnection>;
    using ConnectorPointer = std::shared_ptr<Connector>;

    template <typename... Args>
    using BaseHandler = std::function<void(Args...)>;

    using Handler = BaseHandler<>;
    using TcpConnectionCallback = BaseHandler<const TcpConnectionPointer &>;
    using HttpConnectionCallback = BaseHandler<const HttpConnectionPointer &>;
    using WsConnectionCallback = BaseHandler<const WebSocketConnectionPointer &>;
    using MessageDataCallback = BaseHandler<const TcpConnectionPointer &, Buffer *, TimeStamp>;
    using HttpMessageCallback = BaseHandler<const HttpConnectionPointer &, http::HttpData *, TimeStamp>;
    using WsMessageCallback = BaseHandler<const WebSocketConnectionPointer &, Buffer *, TimeStamp, ws::FRAMETYPE>;
    using WriteCompleteCallback = BaseHandler<const TcpConnectionPointer &>;
    using WsWriteCompleteCallback = BaseHandler<const WebSocketConnectionPointer &>;
    using HttpCompleteCallback = BaseHandler<const HttpConnectionPointer &>;
    using ConnectionClosedCallback = BaseHandler<const TcpConnectionPointer &>;
    using HighWaterMarkCallback = BaseHandler<const TcpConnectionPointer &, int>;
}

#endif //__MG_FUNCTION_CALLBACK_H__