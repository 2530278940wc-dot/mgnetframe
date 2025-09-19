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

#ifndef __MG_WEBSOCKET_CONNECTION_H__
#define __MG_WEBSOCKET_CONNECTION_H__

#include "tcp-connection.h"
#include "http-parser.h"
#include "zlib.h"

// https://github.com/disconnect/apache-websocket/blob/master/mod_websocket.c#L531
#define WEBSOCKET_GUID "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
#define WEBSOCKET_GUID_LEN 36

#define FRAME_GET_FIN(BYTE)         (((BYTE) >> 7) & 0x01)
#define FRAME_GET_RSV1(BYTE)        (((BYTE) >> 6) & 0x01)
#define FRAME_GET_RSV2(BYTE)        (((BYTE) >> 5) & 0x01)
#define FRAME_GET_RSV3(BYTE)        (((BYTE) >> 4) & 0x01)
#define FRAME_GET_OPCODE(BYTE)      ( (BYTE)       & 0x0F)
#define FRAME_GET_MASK(BYTE)        (((BYTE) >> 7) & 0x01)
#define FRAME_GET_PAYLOAD_LEN(BYTE) ( (BYTE)       & 0x7F)

#define FRAME_SET_FIN(BYTE)         (((BYTE) & 0x01) << 7)
#define FRAME_SET_OPCODE(BYTE)      ((BYTE) & 0x0F)
#define FRAME_SET_MASK(BYTE)        (((BYTE) & 0x01) << 7)
#define FRAME_SET_RSV1(BYTE)        (((BYTE) & 0x01) << 6)

#define STATUS_CODE_OK                1000
#define STATUS_CODE_GOING_AWAY        1001
#define STATUS_CODE_PROTOCOL_ERROR    1002
#define STATUS_CODE_RESERVED          1004
#define STATUS_CODE_INVALID_UTF8      1007
#define STATUS_CODE_POLICY_VIOLATION  1008
#define STATUS_CODE_MESSAGE_TOO_LARGE 1009
#define STATUS_CODE_INTERNAL_ERROR    1011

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

        class WebSocketDeflate;

        class WebSocketConnection final : public TcpConnection
        {
        public:
            WebSocketConnection(EventLoop *loop, const std::string &name, int sockfd, bool isClient,
                                const InternetAddress &localAddress, const InternetAddress &peerAddress);

            void send(const std::string &data, FRAMETYPE type);

            void send(const void *data, size_t len, FRAMETYPE type);

            const std::string &origin() const;

            const std::string &host() const;

            void setConnectionCallback(WsConnectionCallback callback);

            void setMessageCallback(WsMessageCallback callback);

            void setWriteCompleteCallback(WsWriteCompleteCallback callback);

            void shutdown() override;

        private:
            void onRead(TimeStamp time) override;

            void onWriteComplete() override;

            void onClose() override;

            void onConnectionEstablished() override;

            /**
             * @brief do the websocket handshake, http upgrade to websocket protocal
             */
            bool handshake();

            /**
             * @brief upgrade the connection to websocket protocal
             */
            void upgrade();

            /**
             * @brief only used for server side
             */
            bool handshakeServer();

            /**
             * @brief only used for client side
             */
            bool handshakeClient();

            /**
             * @brief generate the accept key for websocket handshake
             */
            std::string generateAcceptKey(const std::string &key);

            /**
             * @brief get a complete websocket frame
             */
            FRAMETYPE getFrame();

            bool makeFrame(const char *input, size_t len, mg::Buffer &output, 
                           bool isStart, bool isEnd, FRAMETYPE type);

            WebSocketConnectionPointer shared_from_this();

            void shutdown(int status, const std::string &reason);

        private:
            bool _isClient;
            bool _hasUpdate;
            std::string _origin;
            std::string _host;
            mg::http::HttpData _request;    //only used for handshake
            mg::Buffer _messageBuffer;
            FRAMETYPE _type;
            WsConnectionCallback _wsConnectionCallback;
            WsMessageCallback _wsMessageCallback;            
            WsWriteCompleteCallback _wsWriteCompleteCallback;
            std::string _secKey;
            std::shared_ptr<WebSocketDeflate> _deflate;
            bool _compress;
        };

        class WebSocketDeflate
        {
        public:
            WebSocketDeflate();

            ~WebSocketDeflate();

            bool isEnable() const;

            bool initial(bool client);
            
            bool compress(const std::string& input, mg::Buffer& output);
            bool compress(const char *input, size_t length, mg::Buffer& output);
            
            bool decompress(const std::string& input, mg::Buffer& output);
            bool decompress(const char *input, size_t length, mg::Buffer& output);

            bool parseExtensions(const std::string& extensionsHeader);

            std::string generateResponse();

        public:
            //reference: https://datatracker.ietf.org/doc/html/rfc7692
            static uint8_t const defaultServerMaxWindowBits = 15;
            static uint8_t const defaultClientMaxWindowBits = 15;
            static uint8_t const maxServerMaxWindowBits = 15;
            static uint8_t const maxClientMaxWindowBits = 15;
            static uint8_t const minServerMaxWindowBits = 8;
            static uint8_t const minClientMaxWindowBits = 8;

        private:
            bool _isInitial;
            bool _enable;
            uint8_t _serverMaxWindowsBits;
            uint8_t _clientMaxWindowsBits;
            int _flush;
            bool _serverNoContextTakeover;
            bool _clientNoContextTakeover;
            z_stream _compress;
            z_stream _decompress;
        };
    }
}

#endif // __MG_WEBSOCKET_CONNECTION_H__