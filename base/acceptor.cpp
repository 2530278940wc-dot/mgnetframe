#include "acceptor.h"
#include "socket.h"
#include "log.h"
#include "event-loop.h"

#include <fcntl.h>

mg::Acceptor::Acceptor(int domain, int type, EventLoop *loop, const InternetAddress &listenAddress, bool reusePort)
    : _loop(loop), _socket(createNonBlockScoket(domain, type)), _channel(loop, _socket.fd()),
      _vacantFd(::open("/dev/null", O_RDWR | O_CLOEXEC))
{
    _socket.setReuseAddress(true);
    _socket.bind(listenAddress);
    _channel.setReadCallback(std::bind(&Acceptor::handleReadEvent, this));
    LOG_TRACE("EventLoop[{}] new Acceptor[{}]", this->_loop->getLoopName(), this->_socket.fd());
}

mg::Acceptor::~Acceptor()
{
    this->_channel.disableAllEvents();
    this->_channel.remove();
    TEMP_FAILURE_RETRY(::close(this->_vacantFd));
}

bool mg::Acceptor::isListening()
{
    return this->_listen;
}

void mg::Acceptor::listen()
{
    this->_listen = true;
    this->_socket.listen();
    this->enableListen();
}

void mg::Acceptor::enableListen()
{
    this->_channel.enableReading();
}

void mg::Acceptor::disableListen()
{
    this->_channel.disableReading();
}

void mg::Acceptor::setNewConnectionCallBack(const NewConnectionCallBack callback)
{
    this->_callback = std::move(callback);
}

int mg::Acceptor::createNonBlockScoket(int domain, int type)
{
    int sockfd = Socket::craeteSocket(domain, type);
    if (::fcntl(sockfd, F_SETFL, ::fcntl(sockfd, F_GETFL, 0) | O_NONBLOCK | O_CLOEXEC) < 0)
        LOG_ERROR("Acceptor[{}] create nonblocksocket failed", sockfd);
    return sockfd;
}

void mg::Acceptor::handleReadEvent()
{
    InternetAddress address;
    int acceptFd = this->_socket.accept(&address);
    if (acceptFd >= 0)
    {
        if (_callback)
            _callback(acceptFd, address);
        else
        {
            LOG_ERROR("Acceptor[{}] NewConnectionCallBack not set", this->_socket.fd());
            ::close(acceptFd);
        }
    }
    else
    {
        LOG_ERROR("Acceptor[{}] accept failed", this->_socket.fd());
        if (errno == EMFILE)
        {
            LOG_ERROR("EventLoop[{}] no vacant fileDescripter accept new connection", this->_loop->getLoopName());
            ::close(this->_vacantFd);
            TEMP_FAILURE_RETRY(this->_vacantFd = ::accept4(this->_socket.fd(), nullptr, nullptr, 0));
            ::close(this->_vacantFd);
            this->_vacantFd = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
        }
    }
}
