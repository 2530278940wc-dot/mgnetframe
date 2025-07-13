#include "event-loop.h"
#include "ws-connection.h"
#include "acceptor.h"
#include "log.h"

int connectionCount = 0;
std::unordered_map<std::string, mg::TcpConnectionPointer> _connectionMemo;

void onMessage(const mg::WebSocketConnectionPointer &link, mg::Buffer *buffer, mg::TimeStamp time, mg::ws::FRAMETYPE type)
{
    std::string data = buffer->retrieveAllAsString();
    link->send(data, type);
}

int main()
{
    mg::LogConfig logConfig("debug", "./log", "server.log");
    INITLOG(logConfig);
    mg::EventLoop loop("ws-loop");
    mg::Acceptor acceptor(mg::IPV4_DOMAIN, mg::TCP_SOCKET, &loop, mg::InternetAddress(18888), true);

    acceptor.setNewConnectionCallBack([&](int fd, const mg::InternetAddress &peerAddress)
                                      {
                                          char buf[1024] = {0};
                                          ::snprintf(buf, sizeof(buf), "-%s-%d", peerAddress.toIpPort().c_str(), ++connectionCount);
                                          std::string connectionName = buf;

                                          sockaddr_in local;
                                          ::memset(&local, 0, sizeof(local));
                                          socklen_t addresslen = sizeof(local);

                                          int ret = TEMP_FAILURE_RETRY(::getsockname(fd, (sockaddr *)&local, &addresslen));
                                          if (ret < 0)
                                              return;

                                          mg::WebSocketConnectionPointer connection = std::make_shared<mg::ws::WebSocketConnection>(&loop, connectionName, fd, false,
                                                                                                                                    mg::InternetAddress(local),
                                                                                                                                    peerAddress);

                                          connection->setMessageCallback(std::bind(&onMessage,
                                                                                   std::placeholders::_1,
                                                                                   std::placeholders::_2,
                                                                                   std::placeholders::_3,
                                                                                   std::placeholders::_4));

                                          connection->setCloseCallback([](const mg::TcpConnectionPointer &connection)
                                                                       {
                                                                           _connectionMemo.erase(connection->name());
                                                                           mg::EventLoop *loop = connection->getLoop();
                                                                           loop->push(std::bind(&mg::ws::WebSocketConnection::connectionDestoryed,
                                                                                                connection)); //
                                                                       });

                                          loop.run(std::bind(&mg::ws::WebSocketConnection::connectionEstablished,
                                                             static_cast<mg::ws::WebSocketConnection *>(connection.get())));
                                          _connectionMemo[connectionName] = connection; //
                                      });

    loop.run(std::bind(&mg::Acceptor::listen, &acceptor));
    loop.loop();
    return 0;
}