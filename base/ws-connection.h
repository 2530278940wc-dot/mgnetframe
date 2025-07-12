#ifndef __MG_WEBSOCKET_CONNECTION_H__
#define __MG_WEBSOCKET_CONNECTION_H__

#include "tcp-connection.h"
#include "http-parser.h"

#define WEBSOCKET_GUID "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
#define WEBSOCKET_GUID_LEN 36

#define FRAME_GET_FIN(BYTE)         (((BYTE) >> 7) & 0x01)
#define FRAME_GET_RSV1(BYTE)        (((BYTE) >> 6) & 0x01)
#define FRAME_GET_RSV2(BYTE)        (((BYTE) >> 5) & 0x01)
#define FRAME_GET_RSV3(BYTE)        (((BYTE) >> 4) & 0x01)
#define FRAME_GET_OPCODE(BYTE)      ( (BYTE)       & 0x0F)
#define FRAME_GET_MASK(BYTE)        (((BYTE) >> 7) & 0x01)
#define FRAME_GET_PAYLOAD_LEN(BYTE) ( (BYTE)       & 0x7F)

namespace mg
{
    namespace ws
    {
        /*
         reference RFC 6455 : https://datatracker.ietf.org/doc/html/rfc6455

          0                   1                   2                   3
          0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
         +-+-+-+-+-------+-+-------------+-------------------------------+
         |F|R|R|R| opcode|M| Payload len |    Extended payload length    |
         |I|S|S|S|  (4)  |A|     (7)     |             (16/64)           |
         |N|V|V|V|       |S|             |   (if payload len==126/127)   |
         | |1|2|3|       |K|             |                               |
         +-+-+-+-+-------+-+-------------+ - - - - - - - - - - - - - - - +
         |     Extended payload length continued, if payload len == 127  |
         + - - - - - - - - - - - - - - - +-------------------------------+
         |                               |Masking-key, if MASK set to 1  |
         +-------------------------------+-------------------------------+
         | Masking-key (continued)       |          Payload Data         |
         +-------------------------------- - - - - - - - - - - - - - - - +
         :                     Payload Data continued ...                :
         + - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - +
         |                     Payload Data continued ...                |
         +---------------------------------------------------------------+
        */

        enum class OPCODE
        {
            CONTINUATION =  0x0,    // continuation frame
            TEXT =          0x1,    // text frame
            BINARY =        0x2,    // binary frame
            RESERVED_3 =    0x3,    // reserved frame
            RESERVED_4 =    0x4,    // reserved frame
            RESERVED_5 =    0x5,    // reserved frame
            RESERVED_6 =    0x6,    // reserved frame
            RESERVED_7 =    0x7,    // reserved frame
            CLOSE =         0x8,    // close frame
            PING =          0x9,    // ping frame
            PONG =          0xA,    // pong frame
            RESERVED_B =    0xB,    // reserved frame
            RESERVED_C =    0xC,    // reserved frame
            RESERVED_D =    0xD,    // reserved frame
            RESERVED_E =    0xE,    // reserved frame
            RESERVED_F =    0xF,    // reserved frame
        };

        enum class FRAMETYPE
        {
            NONE_FRAME =            0,
            INCOMPLETE_FRAME =      1,
            TEXT_FRAME =            2,
            BINARY_FRAME =          3,
            CONTINUATION_FRAME =    4,
            CLOSE_FRAME =           6,
            PING_FRAME =            7,
            PONG_FRAME =            8,
            INVALID_FRAME =         9
        };

        class WebSocketConnection final : public TcpConnection
        {
        public:
            WebSocketConnection(EventLoop *loop, const std::string &name, int sockfd,
                                const InternetAddress &localAddress, const InternetAddress &peerAddress);

            const std::string &origin() const;

            const std::string &host() const;

            void setMessageCallback(WsMessageCallback callback);

            void connectionEstablished() override;

        private:
            void onRead(TimeStamp time) override;

            bool handshake();

            FRAMETYPE getFrame();

            WebSocketConnectionPointer shared_from_this();

        private:
            bool _hasUpdate;
            std::string _origin;
            std::string _host;
            mg::http::HttpData _request;    //only used for handshake
            mg::Buffer _messageBuffer;
            FRAMETYPE _type;
            WsMessageCallback _wsMessageCallback;
        };
    }
}

#endif // __MG_WEBSOCKET_CONNECTION_H__