#include "ws-connection.h"
#include "log.h"
#include "sha1.h"
#include "base64.h"

mg::ws::WebSocketConnection::WebSocketConnection(EventLoop *loop, const std::string &name,
                                                 int sockfd, const InternetAddress &localAddress,
                                                 const InternetAddress &peerAddress)
    : TcpConnection(loop, name, sockfd, localAddress, peerAddress), _hasUpdate(false),
      _origin(""), _request(mg::http::HttpType::REQUEST), _type(FRAMETYPE::NONE_FRAME)
{
    ;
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
                    this->_messageBuffer.retrieve(this->_messageBuffer.readableBytes());
                }
                break;
            }
            case FRAMETYPE::CLOSE_FRAME:
            {
                uint16_t reason = this->_messageBuffer.readUInt16();
                this->shutdown();
                LOG_INFO("{} reveive close frame, code: {}", reason);
                return;
            }
            case FRAMETYPE::PING_FRAME:
            {
                break;
            }
            case FRAMETYPE::PONG_FRAME:
            {
                break;
            }
            case FRAMETYPE::INVALID_FRAME:
                this->forceClose();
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

            if (_connectionCallback)
                _connectionCallback(this->shared_from_this());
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

void mg::ws::WebSocketConnection::setMessageCallback(WsMessageCallback callback)
{
    this->_wsMessageCallback = std::move(callback);
}

mg::WebSocketConnectionPointer mg::ws::WebSocketConnection::shared_from_this()
{
    return std::static_pointer_cast<WebSocketConnection>(TcpConnection::shared_from_this());
}

void mg::ws::WebSocketConnection::connectionEstablished()
{
    this->setConnectionState(CONNECTED);
    this->_channel->tie(shared_from_this());
    this->_channel->enableReading();
}

bool mg::ws::WebSocketConnection::handshake()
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

    // calculate Sec-Websocket-Accept key
    uint32_t digest[5] = {0};
    {
        SHA1 sha;
        sha.Input(acceptKey.data(), acceptKey.size());
        sha.Result((unsigned *)digest);
    }
    for (int i = 0; i < 5; i++)
    {
        uint32_t value = digest[i];
        char *bytes = (char *)&digest[i];
        bytes[0] = (value >> 24) & 0xff;
        bytes[1] = (value >> 16) & 0xff;
        bytes[2] = (value >> 8) & 0xff;
        bytes[3] = value & 0xff;
    }
    acceptKey = base64_encode((const u_char *)digest, 20);

    http::HttpData response(http::HttpType::RESPONSE);
    response.setStatus(http::HttpStatus::SWITCHING_PROTOCOLS);
    response.setHeader("Sec-Websocket-Accept", std::move(acceptKey));
    response.setHeader("Connection", "Upgrade");
    response.setHeader("Upgrade", "websocket");
    response.setHeader("Date", mg::TimeStamp::now().toFormatString());
    this->TcpConnection::send(response.response());

    // clear http data
    this->_request = http::HttpData(http::HttpType::REQUEST);
    return true;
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

    if (FRAME_GET_RSV1(peek[0]) ||
        FRAME_GET_RSV2(peek[0]) ||
        FRAME_GET_RSV3(peek[0]))
    {
        return FRAMETYPE::INVALID_FRAME;
    }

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

    int bodyLen = 0, headLen = 2; // at least 7 bits
    if (mask)
        headLen += 4;
    uint8_t payLoadlen = FRAME_GET_PAYLOAD_LEN(peek[1]);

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
    this->_messageBuffer.append(this->_readBuffer.retrieveAsString(bodyLen));

    if (this->_type == FRAMETYPE::NONE_FRAME &&
        (type == FRAMETYPE::TEXT_FRAME ||
         type == FRAMETYPE::BINARY_FRAME))
    {
        this->_type = type;
    }

    // check we have received a complete frame
    if (isFin)
    {
        // if frame type is text we need verify utf-8
        if (this->_type == FRAMETYPE::TEXT_FRAME)
        {
            ;
        }

        // if we are in continuation frame we need to set the origin type
        if (type == FRAMETYPE::CONTINUATION_FRAME)
            type = this->_type;

        this->_type = FRAMETYPE::NONE_FRAME;
    }

    return type;
}