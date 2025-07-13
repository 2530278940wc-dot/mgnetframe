#include "event-loop.h"
#include "ws-connection.h"
#include "acceptor.h"
#include "log.h"
#include "connector.h"

int main()
{
    mg::WebSocketConnectionPointer connection;
    mg::EventLoop loop("ws-client-loop");
    std::shared_ptr<mg::Connector> connector = std::make_shared<mg::Connector>(mg::IPV4_DOMAIN, mg::TCP_SOCKET,
                                                                               &loop, mg::InternetAddress("127.0.0.1", 18888));
    connector->setNewConnectionCallback([&](int sockfd)
                                        {
                                            assert(loop.isInOwnerThread());
                                            mg::InternetAddress localAddress(mg::Socket::getLocalAddress(sockfd));
                                            mg::InternetAddress peerAddress(mg::Socket::getPeerAddress(sockfd));
                                            char buf[1024] = {0};
                                            snprintf(buf, sizeof(buf), "-%s#%d", localAddress.toIpPort().c_str(), 1);
                                            std::string connectionName = buf;

                                            connection = std::make_shared<mg::ws::WebSocketConnection>(&loop, connectionName,
                                                                                                       sockfd, true, localAddress, peerAddress);

                                            connection->setConnectionCallback([](const mg::TcpConnectionPointer &link)
                                                                              {
                                                                                  auto connection = std::static_pointer_cast<mg::ws::WebSocketConnection>(link);
                                                                                  if (connection->connected())
                                                                                  {
                                                                                      std::cout << "connected to " << connection->peerAddress().toIpPort() << std::endl;
                                                                                      connection->send("hello world", mg::ws::FRAMETYPE::TEXT_FRAME);
                                                                                  }
                                                                                  else
                                                                                      std::cout << "disconnected from " << connection->peerAddress().toIpPort() << std::endl; //
                                                                              });

                                            connection->connectionEstablished(); //
                                        });
    connector->start();
    loop.loop();
    return 0;
}