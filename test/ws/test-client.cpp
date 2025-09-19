#include "log.h"
#include "ws-client.h"

int main()
{
    mg::EventLoop loop("loop");
    std::shared_ptr<mg::ws::WsClient> client = std::make_shared<mg::ws::WsClient>(mg::IPV4_DOMAIN, mg::TCP_SOCKET,
                                                                                  &loop, mg::InternetAddress("192.168.71.27", 18889), "ws-client");

    client->setConnectionCallback([](const mg::WebSocketConnectionPointer &connection)
                                  {
                                      if (connection->connected())
                                      {
                                          std::cout << "connected to " << connection->peerAddress().toIpPort() << std::endl;
                                          connection->send("hello world", mg::ws::FRAMETYPE::TEXT_FRAME);
                                          connection->runEvery(1.5, [connection]()
                                                               {
                                                                   connection->send("hello world", mg::ws::FRAMETYPE::TEXT_FRAME); //
                                                               });
                                      }
                                      else
                                          std::cout << "disconnected from " << connection->peerAddress().toIpPort() << std::endl; //
                                  });

    client->setMessageCallback([](const mg::WebSocketConnectionPointer &con, mg::Buffer *message,
                                  mg::TimeStamp time, mg::ws::FRAMETYPE type)
                               {
                                   if (type == mg::ws::FRAMETYPE::TEXT_FRAME)
                                       std::cout << "received:" << message->retrieveAllAsString() << std::endl; //
                               });
    client->enableRetry();
    client->connect();
    loop.loop();
    return 0;
}