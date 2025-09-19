#include "connector.h"
#include "event-loop.h"
#include "log.h"

const int mg::Connector::_maxRetryDelayMileSeconds = 30000;
const int mg::Connector::_initialRetryDelayMileSeconds = 500;

mg::Connector::Connector(int domain, int type, EventLoop *loop, const InternetAddress &address, const std::string &name)
    : _loop(loop), _address(address), _state(DisConnected), _domain(domain), _type(type),
      _retryMileSeconds(_initialRetryDelayMileSeconds), _name(name)
{
    ;
}

mg::Connector::~Connector()
{
    assert(!this->_channel);
}

void mg::Connector::setNewConnectionCallback(const std::function<void(int sockfd)> &callback)
{
    this->_callback = callback;
}

void mg::Connector::start()
{
    this->_connect = true;
    this->_loop->run(std::bind(&Connector::startInLoop, shared_from_this()));
}

void mg::Connector::stop()
{
    this->_loop->run(std::bind(&Connector::stopInLoop, shared_from_this()));
}

void mg::Connector::restart()
{
    assert(this->_loop->isInOwnerThread());
    this->_connect = true;
    this->setState(DisConnected);
    this->startInLoop();
    this->_retryMileSeconds = _initialRetryDelayMileSeconds;
}

const mg::InternetAddress &mg::Connector::getAddress() const
{
    return _address;
}

void mg::Connector::tie(const std::shared_ptr<TcpClient> &owner)
{
    this->_tie = owner;
}

void mg::Connector::startInLoop()
{
    assert(this->_loop->isInOwnerThread());
    assert(this->_state == DisConnected);
    if (this->_connect)
        connect();
    else
        LOG_TRACE("Connector[{}] do not connect", this->_name);
}

void mg::Connector::stopInLoop()
{
    assert(this->_loop->isInOwnerThread());
    if (this->_state == Connecting)
    {
        this->setState(DisConnected);
        int sockfd = removeAndResetChannel();
        this->retry(sockfd);
    }
}

void mg::Connector::connect()
{
    int socket = createNonBlockScoket(this->_domain, this->_type);
    socklen_t len = 0;
    void *address = nullptr;
    if (_address.isIpv6())
    {
        len = sizeof(_address.getSockAddress_6());
        address = &_address.getSockAddress_6();
    }
    else
    {
        len = sizeof(_address.getSockAddress_4());
        address = &_address.getSockAddress_4();
    }
    int ret = ::connect(socket, (sockaddr *)address, len);
    int saveErrno = (ret == 0) ? 0 : errno;
    switch (saveErrno)
    {
    case 0:
    case EINPROGRESS:
    case EINTR:
    case EISCONN:
        connecting(socket);
        break;

    case EAGAIN:
    case EADDRINUSE:
    case EADDRNOTAVAIL:
    case ECONNREFUSED:
    case ENETUNREACH:
        retry(socket);
        break;

    case EACCES:
    case EPERM:
    case EAFNOSUPPORT:
    case EALREADY:
    case EBADF:
    case EFAULT:
    case ENOTSOCK:
        mg::Socket::closeSocket(socket);
        break;

    default:
        mg::Socket::closeSocket(socket);
        LOG_ERROR("Connector[{}] Unexpected error {}", this->_name, errno);
        break;
    }
}

void mg::Connector::connecting(int sockfd)
{
    this->setState(Connecting);
    assert(!this->_channel);
    this->_channel.reset(new Channel(_loop, sockfd));
    this->_channel->setWriteCallback(std::bind(&Connector::handleWrite, shared_from_this()));
    this->_channel->setErrorCallback(std::bind(&Connector::handleError, shared_from_this()));
    this->_channel->enableWriting();
}

void mg::Connector::setState(State st)
{
    this->_state = st;
}

int mg::Connector::removeAndResetChannel()
{
    this->_channel->disableAllEvents();
    this->_channel->remove();
    int sockfd = this->_channel->fd();
    this->_loop->push(std::bind(&Connector::resetChannel, shared_from_this()));
    return sockfd;
}

void mg::Connector::resetChannel()
{
    if (this->_loop->hasChannel(this->_channel.get()))
        this->_channel->remove();
    this->_channel.reset();
}

void mg::Connector::handleWrite()
{
    int state = _state;
    LOG_TRACE("Connector[{}] handle write state: {}", this->_name, state);
    if (_state == Connecting)
    {
        // 这里这样做的目的是将连接成功的socket从当前channel中移除，
        // 加入TcpConnection中的channel进行维护
        int sockfd = removeAndResetChannel();
        int error = 0;
        socklen_t len = sizeof(error);
        ::getsockopt(sockfd, SOL_SOCKET, SO_ERROR, &error, &len);
        if (error)
            retry(sockfd);
        else
        {
            this->setState(Connected);
            if (this->_connect && _callback)
            {
                if (this->_tie.lock())
                    _callback(sockfd);
                else
                    mg::Socket::closeSocket(sockfd);
            }
            else if (!this->_connect)
                mg::Socket::closeSocket(sockfd);
        }
    }
    else
        assert(_state == DisConnected);
}

void mg::Connector::handleError()
{
    LOG_TRACE("Connector[{}] handel error state: {}", this->_name, static_cast<int>(_state));
    if (_state == Connecting)
    {
        int error = 0;
        socklen_t len = sizeof(error);
        int socket = removeAndResetChannel();
        ::getsockopt(socket, SOL_SOCKET, SO_ERROR, &error, &len);
        LOG_TRACE("Connector[{}] SO_ERROR {}", this->_name, strerror(error));
        retry(socket);
    }
}

void mg::Connector::retry(int socket)
{
    mg::Socket::closeSocket(socket);
    this->setState(DisConnected);
    if (this->_connect)
    {
        LOG_DEBUG("Connector[{}] retry connnect to {}, next retrytime: {} seconds",
                  this->_name, _address.toIpPort(), _retryMileSeconds / 1000.0);
        _loop->runAfter(_retryMileSeconds / 1000.0, std::bind(&Connector::startInLoop, shared_from_this()));
        _retryMileSeconds = std::min(_retryMileSeconds * 2, Connector::_maxRetryDelayMileSeconds);
    }
    else
        LOG_TRACE("Connector[{}] do not connect", socket);
}

int mg::Connector::createNonBlockScoket(int domain, int type)
{
    int socket = Socket::craeteSocket(domain, type);
    if (::fcntl(socket, F_SETFL, ::fcntl(socket, F_GETFL, 0) | O_NONBLOCK | O_CLOEXEC) < 0)
        LOG_ERROR("Connector[{}] create nonblocksocket failed", this->_name);
    return socket;
}
