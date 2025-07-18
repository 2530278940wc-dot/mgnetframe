#include "log.h"
#include "ws-client.h"

int main()
{
    mg::EventLoop loop("loop");
    mg::ws::WsClient client(mg::IPV4_DOMAIN, mg::TCP_SOCKET,
                            &loop, mg::InternetAddress("127.0.0.1", 18888), "ws-client");

    client.setConnectionCallback([](const mg::WebSocketConnectionPointer &connection)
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

    client.setMessageCallback([](const mg::WebSocketConnectionPointer &con, mg::Buffer *message,
                                 mg::TimeStamp time, mg::ws::FRAMETYPE type)
                              {
                                  if (type == mg::ws::FRAMETYPE::TEXT_FRAME)
                                      std::cout << "received:" << message->retrieveAllAsString() << std::endl; //
                              });
    client.enableRetry();
    client.connect();
    loop.loop();
    return 0;
}