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

#include "ws-connection.h"
#include "event-loop.h"
#include "log.h"
#include "sha1.h"
#include "base64.h"

static const int WS_MAX_FRAME_SIZE = 1024 * 1024 * 1;

#define WS_HANDSHAKE_TIMEOUT 10

#include <random>
#include <sstream>

static uint32_t generateMaskKey()
{
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<uint32_t> dist(0, 0xffffffff);
    return dist(gen);
}

static std::string generateWebSocketKey()
{
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, 255);

    u_char key[16] = {0};
    for (int i = 0; i < 16; ++i)
        key[i] = static_cast<unsigned char>(dist(gen));

    return base64_encode(key, sizeof(key));
}

static bool frameToOpcode(mg::ws::FRAMETYPE type, mg::ws::OPCODE &opcode)
{
    using namespace mg::ws;
    switch (type)
    {
    case FRAMETYPE::TEXT_FRAME:
        opcode = OPCODE::TEXT;
        break;
    case FRAMETYPE::BINARY_FRAME:
        opcode = OPCODE::BINARY;
        break;
    case FRAMETYPE::PING_FRAME:
        opcode = OPCODE::PING;
        break;
    case FRAMETYPE::PONG_FRAME:
        opcode = OPCODE::PONG;
        break;
    case FRAMETYPE::CLOSE_FRAME:
        opcode = OPCODE::CLOSE;
        break;
    case FRAMETYPE::CONTINUATION_FRAME:
        opcode = OPCODE::CONTINUATION;
        break;
    default:
        return false;
    }
    return true;
}

// https://www.cl.cam.ac.uk/~mgk25/ucs/utf8_check.c
static u_char *utf8_check(unsigned char *s, size_t len)
{
    unsigned char *end = s + len;
    while (s < end && *s)
    {
        if (*s < 0x80) /* 0xxxxxxx */
            s++;
        else if ((s[0] & 0xe0) == 0xc0) /* 110XXXXx 10xxxxxx */
        {
            if ((s + 1) >= end)
                return s;

            if ((s[1] & 0xc0) != 0x80 || (s[0] & 0xfe) == 0xc0) /* overlong? */
                return s;
            else
                s += 2;
        }
        else if ((s[0] & 0xf0) == 0xe0) /* 1110XXXX 10Xxxxxx 10xxxxxx */
        {
            if ((s + 2) >= end)
                return s;

            if ((s[1] & 0xc0) != 0x80 || (s[2] & 0xc0) != 0x80 ||
                (s[0] == 0xe0 && (s[1] & 0xe0) == 0x80) || /* overlong? */
                (s[0] == 0xed && (s[1] & 0xe0) == 0xa0) || /* surrogate? */
                (s[0] == 0xef && s[1] == 0xbf &&
                 (s[2] & 0xfe) == 0xbe)) /* U+FFFE or U+FFFF? */
            {
                return s;
            }
            else
                s += 3;
        }
        else if ((s[0] & 0xf8) == 0xf0) /* 11110XXX 10XXxxxx 10xxxxxx 10xxxxxx */
        {
            if ((s + 3) >= end)
                return s;

            if ((s[1] & 0xc0) != 0x80 ||
                (s[2] & 0xc0) != 0x80 ||
                (s[3] & 0xc0) != 0x80 ||
                (s[0] == 0xf0 && (s[1] & 0xf0) == 0x80) ||    /* overlong? */
                (s[0] == 0xf4 && s[1] > 0x8f) || s[0] > 0xf4) /* > U+10FFFF? */
            {
                return s;
            }
            else
                s += 4;
        }
        else
            return s;
    }

    return s == end ? NULL : s;
}

mg::ws::WebSocketConnection::WebSocketConnection(EventLoop *loop, const std::string &name,
                                                 int sockfd, bool isClient,
                                                 const InternetAddress &localAddress,
                                                 const InternetAddress &peerAddress)
    : TcpConnection(loop, name, sockfd, localAddress, peerAddress), _isClient(isClient),
      _hasUpdate(false), _origin(""), _request(isClient ? http::HttpType::RESPONSE : http::HttpType::REQUEST),
      _type(FRAMETYPE::NONE_FRAME), _deflate(new WebSocketDeflate()), _compress(false)
{
    ;
}

void mg::ws::WebSocketConnection::send(const std::string &data, FRAMETYPE type)
{
    this->send(data.data(), data.size(), type);
}

void mg::ws::WebSocketConnection::send(const void *data, size_t len, FRAMETYPE type)
{
    if (type == FRAMETYPE::TEXT_FRAME &&
        utf8_check((u_char *)data, len))
    {
        LOG_ERROR("{} invalid utf-8 string", this->name());
        return;
    }

    mg::Buffer buffer;
    int chunk = (len > 0) ? (len + WS_MAX_FRAME_SIZE - 1) / WS_MAX_FRAME_SIZE : 1;
    for (int i = 0; i < chunk; i++)
    {
        int current = std::min<int>(len - i * WS_MAX_FRAME_SIZE, WS_MAX_FRAME_SIZE);
        if (!this->makeFrame(static_cast<const char *>(data) + i * WS_MAX_FRAME_SIZE,
                             current, buffer, i == 0, i == chunk - 1, type))
        {
            this->shutdown(STATUS_CODE_INTERNAL_ERROR, "");
            return;
        }
        this->mg::TcpConnection::send(buffer);
    }
}

void mg::ws::WebSocketConnection::onRead(TimeStamp time)
{
    while (1)
    {
        if (this->_hasUpdate) // websocket frame
        {
            FRAMETYPE type = this->getFrame();
            switch (type)
            {
            case FRAMETYPE::BINARY_FRAME:
            case FRAMETYPE::TEXT_FRAME:
            {
                if (this->_type == FRAMETYPE::NONE_FRAME) // a complete message
                {
                    if (this->_wsMessageCallback)
                        this->_wsMessageCallback(this->shared_from_this(), &this->_messageBuffer, time, type);
                    this->_messageBuffer.retrieveAll();
                }
                break;
            }
            case FRAMETYPE::CLOSE_FRAME:
            {
                uint16_t reason = this->_messageBuffer.readUInt16();
                this->shutdown();
                LOG_INFO("{} receive close frame, code: {}", this->name(), reason);
                return;
            }
            case FRAMETYPE::PING_FRAME:
            {
                this->send(this->_messageBuffer.readPeek(), this->_messageBuffer.readableBytes(), FRAMETYPE::PONG_FRAME);
                this->_messageBuffer.retrieveAll();
                break;
            }
            case FRAMETYPE::PONG_FRAME:
            {
                break;
            }
            case FRAMETYPE::INVALID_FRAME:
                this->shutdown(STATUS_CODE_PROTOCOL_ERROR, "");
                LOG_ERROR("[{}] invalid websocket frame", this->name());
            case FRAMETYPE::INCOMPLETE_FRAME:
                return;
            case FRAMETYPE::CONTINUATION_FRAME:
                break;
            }
        }
        else // http data
        {
            int ret = mg::http::parse(this->_readBuffer, this->_request);
            if (ret < 0)
            {
                if (ret == -1)
                {
                    LOG_ERROR("[{}] invalid http message", this->name());
                    this->forceClose();
                }
                return;
            }

            if (!this->handshake())
            {
                this->forceClose();
                LOG_ERROR("[{}] handshake failed", this->name());
                return;
            }

            if (_wsConnectionCallback)
                _wsConnectionCallback(this->shared_from_this());
            this->_hasUpdate = true;
            LOG_INFO("[{}] handshake success, upgrade to websocket protocal", this->name());
            return;
        }
    }
}

const std::string &mg::ws::WebSocketConnection::origin() const
{
    return this->_origin;
}

const std::string &mg::ws::WebSocketConnection::host() const
{
    return this->_host;
}

void mg::ws::WebSocketConnection::setConnectionCallback(WsConnectionCallback callback)
{
    this->_wsConnectionCallback = std::move(callback);
}

void mg::ws::WebSocketConnection::setMessageCallback(WsMessageCallback callback)
{
    this->_wsMessageCallback = std::move(callback);
}

void mg::ws::WebSocketConnection::setWriteCompleteCallback(WsWriteCompleteCallback callback)
{
    this->_wsWriteCompleteCallback = std::move(callback);
}

mg::WebSocketConnectionPointer mg::ws::WebSocketConnection::shared_from_this()
{
    return std::static_pointer_cast<WebSocketConnection>(TcpConnection::shared_from_this());
}

void mg::ws::WebSocketConnection::shutdown()
{
    if (this->_state != CONNECTED)
        return;
    this->shutdown(STATUS_CODE_OK, "Normal Close");
}

void mg::ws::WebSocketConnection::shutdown(int status, const std::string &reason)
{
    if (this->_state != CONNECTED)
        return;
    uint16_t code = static_cast<uint16_t>(status);
    code = ::htobe16(code);
    mg::Buffer buffer;
    buffer.append(reinterpret_cast<char *>(&code), sizeof(code));
    buffer.append(reason);
    this->send(buffer.readPeek(), buffer.readableBytes(), FRAMETYPE::CLOSE_FRAME);
    this->mg::TcpConnection::shutdown();
}

bool mg::ws::WebSocketConnection::handshake()
{
    return this->_isClient ? this->handshakeClient() : this->handshakeServer();
}

void mg::ws::WebSocketConnection::upgrade()
{
    mg::http::HttpData request(mg::http::HttpType::REQUEST);
    request.setMethod(mg::http::HttpMethod::GET);
    request.setVersion(1);
    request.setPath("/");
    request.setHeader("Host", this->peerAddress().toIpPort());
    request.setHeader("Upgrade", "websocket");
    request.setHeader("Connection", "Upgrade");
    request.setHeader("Sec-WebSocket-Version", "13");
    this->_secKey = generateWebSocketKey();
    request.setHeader("Sec-WebSocket-Key", this->_secKey);
    request.setHeader("Sec-WebSocket-Extensions", "permessage-deflate; client_max_window_bits");
    request.setHeader("server", "mgnetframe");
    this->mg::TcpConnection::send(request.request());

    std::weak_ptr<WebSocketConnection> self = shared_from_this();
    this->runAfter(WS_HANDSHAKE_TIMEOUT, [self]()
                   {
                       auto owner = self.lock();
                       if (!owner || owner->_hasUpdate)
                           return;
                       owner->forceClose();
                       LOG_ERROR("{} handshake timeout", owner->name()); //
                   });
}

bool mg::ws::WebSocketConnection::handshakeServer()
{
    if (this->_request.getVersion() != 1) // is not Http/1.1
        return false;

    // must be get request
    if (::strcasecmp(this->_request.getMethod().c_str(),
                     http::methodToString(http::HttpMethod::GET)) != 0)
    {
        return false;
    }

    // must have "Connection: Upgrade"
    if (!this->_request.hasHeader("connection"))
        return false;
    if (this->_request.getHeader("connection") != "Upgrade")
        return false;

    // must have "Upgrade: websocket"
    if (!this->_request.hasHeader("upgrade"))
        return false;
    if (this->_request.getHeader("upgrade") != "websocket")
        return false;

    // optional origin fileld
    if (this->_request.hasHeader("origin"))
        this->_origin = this->_request.getHeader("origin");

    // must have "host: www.example.com"
    if (!this->_request.hasHeader("host"))
        return false;
    this->_host = this->_request.getHeader("host");

    // must have "sec-websocket-key"
    if (!this->_request.hasHeader("sec-websocket-key"))
        return false;
    const std::string &key = this->_request.getHeader("sec-websocket-key");
    if (key.empty())
        return false;
    std::string acceptKey = key + WEBSOCKET_GUID;

    // must have "sec-websocket-version : 13"
    if (!this->_request.hasHeader("sec-websocket-version") ||
        this->_request.getHeader("sec-websocket-version") != "13")
    {
        return false;
    }

    // chech if client need to use compression
    if (this->_request.hasHeader("sec-websocket-extensions"))
    {
        const std::string &extensions = this->_request.getHeader("sec-websocket-extensions");
        if (this->_deflate->parseExtensions(extensions))
        {
            this->_deflate->initial(this->_isClient);
        }
    }

    // calculate Sec-Websocket-Accept key
    acceptKey = this->generateAcceptKey(acceptKey);

    http::HttpData response(http::HttpType::RESPONSE);
    response.setStatus(http::HttpStatus::SWITCHING_PROTOCOLS);
    response.setHeader("Sec-Websocket-Accept", std::move(acceptKey));
    response.setHeader("Connection", "Upgrade");
    response.setHeader("Upgrade", "websocket");
    response.setHeader("Date", mg::TimeStamp::now().toFormatString());

    std::string extensions = this->_deflate->generateResponse();
    if (!extensions.empty())
        response.setHeader("Sec-WebSocket-Extensions", std::move(extensions));

    this->TcpConnection::send(response.response());

    // clear http data
    this->_request = http::HttpData(http::HttpType::REQUEST);
    return true;
}

bool mg::ws::WebSocketConnection::handshakeClient()
{
    if (this->_request.getVersion() != 1) // is not Http/1.1
        return false;

    if (this->_request.getStatus() != http::HttpStatus::SWITCHING_PROTOCOLS)
        return false;

    // must have "Connection: Upgrade"
    if (this->_request.getHeader("connection") != "Upgrade")
        return false;

    // must have "Upgrade: websocket"
    if (this->_request.getHeader("upgrade") != "websocket")
        return false;

    // must have "Sec-WebSocket-Accept"
    if (!this->_request.hasHeader("sec-websocket-accept"))
        return false;
    if (this->_request.getHeader("sec-websocket-accept") !=
        this->generateAcceptKey(this->_secKey + WEBSOCKET_GUID))
    {
        return false;
    }

    // check server support compression
    if (this->_request.hasHeader("sec-websocket-extensions"))
    {
        if (this->_deflate->parseExtensions(this->_request.getHeader("sec-websocket-extensions")))
            this->_deflate->initial(this->_isClient);
    }

    return true;
}

std::string mg::ws::WebSocketConnection::generateAcceptKey(const std::string &key)
{
    uint32_t digest[5] = {0};
    class SHA1 sha;
    sha.Input(key.data(), key.size());
    sha.Result((unsigned *)digest);
    for (int i = 0; i < 5; i++)
    {
        uint32_t value = digest[i];
        char *bytes = (char *)&digest[i];
        bytes[0] = (value >> 24) & 0xff;
        bytes[1] = (value >> 16) & 0xff;
        bytes[2] = (value >> 8) & 0xff;
        bytes[3] = value & 0xff;
    }
    return base64_encode((const u_char *)digest, 20);
}

mg::ws::FRAMETYPE mg::ws::WebSocketConnection::getFrame()
{
    size_t len = this->_readBuffer.readableBytes();
    if (len < 2) // at least 2 bytes
        return FRAMETYPE::INCOMPLETE_FRAME;

    u_char *peek = this->_readBuffer.readPeek();
    OPCODE code = static_cast<OPCODE>(FRAME_GET_OPCODE(peek[0]));
    bool isFin = FRAME_GET_FIN(peek[0]);
    bool mask = FRAME_GET_MASK(peek[1]);
    bool compress = FRAME_GET_RSV1(peek[0]);

    FRAMETYPE type = FRAMETYPE::INVALID_FRAME;
    switch (code)
    {
    case OPCODE::CLOSE:
        if (!isFin)
            return FRAMETYPE::INVALID_FRAME;
        type = FRAMETYPE::CLOSE_FRAME;
        break;
    case OPCODE::PING:
        if (!isFin)
            return FRAMETYPE::INVALID_FRAME;
        type = FRAMETYPE::PING_FRAME;
        break;
    case OPCODE::PONG:
        if (!isFin)
            return FRAMETYPE::INVALID_FRAME;
        type = FRAMETYPE::PONG_FRAME;
        break;
    case OPCODE::TEXT:
        type = FRAMETYPE::TEXT_FRAME;
        break;
    case OPCODE::BINARY:
        type = FRAMETYPE::BINARY_FRAME;
        break;
    case OPCODE::CONTINUATION:
        type = FRAMETYPE::CONTINUATION_FRAME;
        break;
    default:
        return FRAMETYPE::INVALID_FRAME;
    }

    // the first frame type is not define but receive continuation frame
    if (this->_type == FRAMETYPE::NONE_FRAME && type == FRAMETYPE::CONTINUATION_FRAME)
        return FRAMETYPE::INVALID_FRAME;

    // the current frame type is not equal to the previous frame type
    if ((this->_type == FRAMETYPE::TEXT_FRAME ||
         this->_type == FRAMETYPE::BINARY_FRAME) &&
        type != FRAMETYPE::CONTINUATION_FRAME &&
        this->_type != type)
    {
        return FRAMETYPE::INVALID_FRAME;
    }

    // The "Per-Message Compressed" framing header bit is used on the first fragment of data messages to indicate
    // whether the payload of the message is compressed by the PMCE or not.
    if (type == FRAMETYPE::CONTINUATION_FRAME && compress)
    {
        return FRAMETYPE::INVALID_FRAME;
    }

    int bodyLen = 0, headLen = 2; // at least 7 bits
    if (mask)
        headLen += 4;
    uint8_t payLoadlen = FRAME_GET_PAYLOAD_LEN(peek[1]);

    // All control frames MUST have a payload length of 125 bytes
    // or less and MUST NOT be fragmented
    if ((type == FRAMETYPE::CLOSE_FRAME ||
         type == FRAMETYPE::PING_FRAME ||
         type == FRAMETYPE::PONG_FRAME) &&
        payLoadlen > 125)
    {
        return FRAMETYPE::INVALID_FRAME;
    }

    if (this->_type == FRAMETYPE::NONE_FRAME &&
        (type == FRAMETYPE::TEXT_FRAME ||
         type == FRAMETYPE::BINARY_FRAME))
    {
        this->_type = type;
        this->_compress = compress;
    }

    if (payLoadlen <= 125)
        bodyLen = payLoadlen;
    else if (payLoadlen == 126)
    {
        headLen += 2; // 7 + 16bits
        if (this->_readBuffer.readableBytes() < headLen)
            return FRAMETYPE::INCOMPLETE_FRAME;

        uint16_t temp = 0;
        std::copy(peek + 2, peek + 4, reinterpret_cast<u_char *>(&temp));
        bodyLen = ::be16toh(temp);
        if (bodyLen < 126)
            return FRAMETYPE::INVALID_FRAME;
    }
    else // payLoadlen == 127
    {
        headLen += 8; // 7 + 64 bits
        uint64_t temp = 0;
        std::copy(peek + 2, peek + 10, reinterpret_cast<u_char *>(&temp));
        bodyLen = ::be64toh(temp);
        if (bodyLen < UINT16_MAX)
            return FRAMETYPE::INVALID_FRAME;
    }

    if (this->_readBuffer.readableBytes() < headLen + bodyLen)
        return FRAMETYPE::INCOMPLETE_FRAME;

    // if set mask we need unmask data
    if (mask)
    {
        u_char *p = peek + headLen - 4;
        u_char *start = peek + headLen;
        for (int i = 0; i < bodyLen; i++)
            start[i] = start[i] ^ p[i % 4];
    }

    // get header
    this->_readBuffer.retrieve(headLen);
    // get message data
    if (this->_compress)
    {
        if (!this->_deflate->isEnable())
            return FRAMETYPE::INVALID_FRAME;

        std::string temp = this->_readBuffer.retrieveAsString(bodyLen);
        if (isFin)
        {
            uint8_t trailer[4] = {0x00, 0x00, 0xff, 0xff};
            temp.append(reinterpret_cast<char *>(trailer), 4);
        }

        if (!this->_deflate->decompress(temp, this->_messageBuffer))
            return FRAMETYPE::INVALID_FRAME;
    }
    else
    {
        this->_messageBuffer.append(reinterpret_cast<char *>(this->_readBuffer.readPeek()), bodyLen);
        this->_readBuffer.retrieve(bodyLen);
    }

    // check we have received a complete frame
    if (isFin)
    {
        // if frame type is text we need verify utf-8
        if (this->_type == FRAMETYPE::TEXT_FRAME &&
            utf8_check(this->_messageBuffer.readPeek(), this->_messageBuffer.readableBytes()))
        {
            return FRAMETYPE::INVALID_FRAME;
        }

        // if we are in continuation frame we need to set the origin type
        if (type == FRAMETYPE::CONTINUATION_FRAME)
            type = this->_type;

        this->_type = FRAMETYPE::NONE_FRAME;
        this->_compress = false;
    }

    return type;
}

bool mg::ws::WebSocketConnection::makeFrame(const char *input, size_t len, mg::Buffer &output,
                                            bool isStart, bool isEnd, FRAMETYPE type)
{
    if (type != FRAMETYPE::TEXT_FRAME &&
        type != FRAMETYPE::BINARY_FRAME &&
        type != FRAMETYPE::PING_FRAME &&
        type != FRAMETYPE::PONG_FRAME &&
        type != FRAMETYPE::CLOSE_FRAME)
    {
        return false;
    }

    if (!isStart)
        type = FRAMETYPE::CONTINUATION_FRAME;

    OPCODE opcode = OPCODE::TEXT;
    if (!frameToOpcode(type, opcode))
        return false;

    bool compress = this->_deflate->isEnable() &&
                    (type == FRAMETYPE::TEXT_FRAME || type == FRAMETYPE::BINARY_FRAME);

    output.retrieveAll();
    u_char head = FRAME_SET_FIN(isEnd) |
                  FRAME_SET_OPCODE(static_cast<u_char>(opcode)) |
                  // only first frame can be set compressed
                  FRAME_SET_RSV1(isStart && compress);
    output.append(reinterpret_cast<char *>(&head), sizeof(head));

    uint32_t maskKey = 0;
    if (this->_isClient)
        maskKey = generateMaskKey();

    mg::Buffer temp;
    if (compress)
    {
        if (!this->_deflate->compress(input, len, temp))
            return false;
        input = reinterpret_cast<char *>(temp.readPeek());
        len = temp.readableBytes();
        assert(len >= 4);
        len -= 4;
    }

    if (len < 126)
    {
        head = FRAME_SET_MASK(this->_isClient) | (len & 0xff);
        output.append(reinterpret_cast<char *>(&head), sizeof(head));
    }
    else if (len <= UINT16_MAX)
    {
        head = FRAME_SET_MASK(this->_isClient) | 126;
        output.append(reinterpret_cast<char *>(&head), sizeof(head));
        uint16_t bodyLen = ::htobe16(len);
        output.append(reinterpret_cast<char *>(&bodyLen), sizeof(bodyLen));
    }
    else if (len <= UINT64_MAX)
    {
        head = FRAME_SET_MASK(this->_isClient) | 127;
        output.append(reinterpret_cast<char *>(&head), sizeof(head));
        uint64_t bodyLen = ::htobe64(len);
        output.append(reinterpret_cast<char *>(&bodyLen), sizeof(bodyLen));
    }
    else
        return false;

    if (this->_isClient)
        output.append(reinterpret_cast<char *>(&maskKey), sizeof(maskKey));
    output.append(input, len);

    if (this->_isClient)
    {
        u_char *payLoad = output.readPeek() + output.readableBytes() - len;
        u_char *mask = reinterpret_cast<u_char *>(&maskKey);
        for (int i = 0; i < len; i++)
            payLoad[i] ^= mask[i % 4];
    }

    return true;
}

void mg::ws::WebSocketConnection::onWriteComplete()
{
    if (_wsWriteCompleteCallback)
        _loop->push(std::bind(_wsWriteCompleteCallback, shared_from_this()));
}

void mg::ws::WebSocketConnection::onClose()
{
    auto temp = shared_from_this();
    if (this->_wsConnectionCallback)
        this->_wsConnectionCallback(temp);
    else
        LOG_WARN("{} _wsConnectionCallback not initial", this->_name);
    if (this->_closeCallback)
        this->_closeCallback(temp);
    else
        LOG_WARN("{} _closeCallback not initial", this->_name);
}

void mg::ws::WebSocketConnection::onConnectionEstablished()
{
    if (this->_isClient)
        this->upgrade();
}

mg::ws::WebSocketDeflate::WebSocketDeflate()
    : _enable(false), _isInitial(false),
      _serverMaxWindowsBits(15), _clientMaxWindowsBits(15),
      _serverNoContextTakeover(false), _clientNoContextTakeover(false)
{
    ::memset(&this->_compress, 0, sizeof(this->_compress));
    ::memset(&this->_decompress, 0, sizeof(this->_decompress));
}

mg::ws::WebSocketDeflate::~WebSocketDeflate()
{
    if (!this->_isInitial)
        return;
    ::deflateEnd(&this->_compress);
    ::inflateEnd(&this->_decompress);
}

bool mg::ws::WebSocketDeflate::isEnable() const
{
    return this->_enable;
}

bool mg::ws::WebSocketDeflate::initial(bool client)
{
    if (this->_isInitial)
        return true;

    uint8_t deflateBits = client ? _clientMaxWindowsBits : _serverMaxWindowsBits;
    uint8_t inflateBits = client ? _clientMaxWindowsBits : _serverMaxWindowsBits;

    int ret = ::deflateInit2(&this->_compress,
                             Z_DEFAULT_COMPRESSION,
                             Z_DEFLATED,
                             -1 * deflateBits,
                             4,
                             Z_DEFAULT_STRATEGY);
    if (ret != Z_OK)
    {
        LOG_ERROR("deflateInit2 error : {}", ::zError(ret));
        return false;
    }

    ret = ::inflateInit2(&this->_decompress, -1 * inflateBits);
    if (ret != Z_OK)
    {
        ::deflateEnd(&this->_compress);
        LOG_ERROR("deflateInit2 error : {}", ::zError(ret));
        return false;
    }

    if ((this->_serverNoContextTakeover && !client) ||
        (this->_clientNoContextTakeover && client))
    {
        this->_flush = Z_FULL_FLUSH;
    }
    else
        this->_flush = Z_SYNC_FLUSH;

    this->_isInitial = true;
    return true;
}

bool mg::ws::WebSocketDeflate::compress(const std::string &input, mg::Buffer &output)
{
    return this->compress(input.data(), input.size(), output);
}

bool mg::ws::WebSocketDeflate::compress(const char *input, size_t length, mg::Buffer &output)
{
    if (!this->_isInitial)
        return false;

    if (length == 0)
    {
        u_char buff[6] = {0x02, 0x00, 0x00, 0x00, 0xff, 0xff};
        output.append(reinterpret_cast<char *>(buff), 6);
        return true;
    }

    this->_compress.avail_in = length;
    this->_compress.next_in = reinterpret_cast<Byte *>(const_cast<char *>(input));

    size_t chunkSize = 2048;
    output.ensureWriteSpace(std::max(chunkSize, length));

    do
    {
        int len = output.writeableBytes();
        this->_compress.avail_out = len;
        this->_compress.next_out = output.writePeek();
        ::deflate(&this->_compress, this->_flush);
        output.addWriteBytes(len - this->_compress.avail_out);
        if (output.writeableBytes() == 0)
            output.ensureWriteSpace(chunkSize);
    } while (_compress.avail_out == 0);

    return true;
}

bool mg::ws::WebSocketDeflate::decompress(const std::string &input, mg::Buffer &output)
{
    return this->decompress(input.data(), input.size(), output);
}

bool mg::ws::WebSocketDeflate::decompress(const char *input, size_t length, mg::Buffer &output)
{
    if (!this->_isInitial)
        return false;

    this->_decompress.avail_in = length;
    this->_decompress.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(input));

    size_t chunkSize = 2048;
    output.ensureWriteSpace(std::max(chunkSize, length));

    int ret;
    do
    {
        int len = output.writeableBytes();
        this->_decompress.avail_out = len;
        this->_decompress.next_out = output.writePeek();
        ret = ::inflate(&_decompress, Z_SYNC_FLUSH);
        if (ret == Z_NEED_DICT || ret == Z_DATA_ERROR || ret == Z_MEM_ERROR)
        {
            LOG_ERROR("decompress error : {}", ::zError(ret));
            return false;
        }
        output.addWriteBytes(len - this->_decompress.avail_out);
        if (output.writeableBytes() == 0)
            output.ensureWriteSpace(chunkSize);
    } while (this->_decompress.avail_out == 0);

    return true;
}

bool mg::ws::WebSocketDeflate::parseExtensions(const std::string &extensionsHeader)
{
    std::vector<std::string> entry = mg::split(extensionsHeader, {';', ' '});
    for (const auto &value : entry)
    {
        if (value == "permessage-deflate")
            continue;
        else if (value == "server_no_context_takeover")
            this->_serverNoContextTakeover = true;
        else if (value == "client_no_context_takeover")
            this->_clientNoContextTakeover = true;
        else if (value.find("server_max_window_bits") != value.npos)
        {
            std::vector<std::string> pair = mg::split(value, {'=', ' '});
            int res = 0;
            if (pair.size() > 1)
                res = ::atoi(pair[1].c_str());
            if (res < minServerMaxWindowBits || res > maxServerMaxWindowBits)
                res = defaultServerMaxWindowBits;
            this->_serverMaxWindowsBits = res;
        }
        else if (value.find("client_max_window_bits") != value.npos)
        {
            std::vector<std::string> pair = mg::split(value, {'=', ' '});
            int res = 0;
            if (pair.size() > 1)
                res = ::atoi(pair[1].c_str());
            if (res < minClientMaxWindowBits || res > maxClientMaxWindowBits)
                res = defaultClientMaxWindowBits;
            this->_clientMaxWindowsBits = res;
        }
        else
            return false;
    }
    this->_enable = true;
    return true;
}

std::string mg::ws::WebSocketDeflate::generateResponse()
{
    std::stringstream ss;
    if (this->isEnable())
    {
        ss << "permessage-deflate";
        if (this->_serverNoContextTakeover)
            ss << "; server_no_context_takeover";
        if (this->_clientNoContextTakeover)
            ss << "; client_no_context_takeover";
        if (this->_serverMaxWindowsBits < defaultServerMaxWindowBits)
            ss << "; server_max_window_bits=" << this->_serverMaxWindowsBits;
        if (this->_clientMaxWindowsBits < defaultClientMaxWindowBits)
            ss << "; client_max_window_bits=" << this->_clientMaxWindowsBits;
    }
    return ss.str();
}
