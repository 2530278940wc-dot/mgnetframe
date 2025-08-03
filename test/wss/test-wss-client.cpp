#include "log.h"
#include "ws-client.h"

int main()
{
    mg::EventLoop loop("loop");
    mg::ws::WsClient client(mg::IPV6_DOMAIN, mg::TCP_SOCKET,
                            &loop, mg::InternetAddress("0.0.0.0", 18889), "ws-client");

    auto context = mg::SslContext::createClient();
    if (!client.enableTLS(std::move(context)))
        return false;

    client.setConnectionCallback([](const mg::WebSocketConnectionPointer &connection)
                                 {
                                     if (connection->connected())
                                     {
                                         std::cout << "connected to " << connection->peerAddress().toIpPort() << std::endl;
                                         connection->send("123", mg::ws::FRAMETYPE::TEXT_FRAME);
                                         connection->runEvery(1.5, [connection]()
                                                              {
                                                                  std::string message(102400, '0');
                                                                  connection->send(message, mg::ws::FRAMETYPE::TEXT_FRAME); //
                                                              });
                                     }
                                     else
                                         std::cout << mg::TimeStamp::now().toFormatString() << " "
                                                   << "disconnected from " << connection->peerAddress().toIpPort() << std::endl; //
                                 });

    client.setMessageCallback([](const mg::WebSocketConnectionPointer &con, mg::Buffer *message,
                                 mg::TimeStamp time, mg::ws::FRAMETYPE type)
                              {
                                  if (type == mg::ws::FRAMETYPE::TEXT_FRAME)
                                      std::cout << "received:" << message->retrieveAllAsString() << std::endl; //
                              });
    client.connect();
    loop.loop();
    return 0;
}