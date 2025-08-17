#include "log.h"
#include "ws-client.h"

#include <csignal>
#include <queue>

mg::EventLoop loop("loop");
mg::ws::WsClient client(mg::IPV4_DOMAIN, mg::TCP_SOCKET,
                        &loop, mg::InternetAddress("192.168.71.27", 18889), "ws-client");

void sighandle(int sig)
{
    if (sig != SIGINT && sig != SIGTERM)
        return;

    loop.quit();
    client.stop();
    ::exit(0);
}

std::queue<std::string> sendQueue;
std::string prev(1048576, '0');

int main()
{
    signal(SIGINT, sighandle);
    signal(SIGTERM, sighandle);

    auto context = mg::SslContext::createClient("./server.crt");
    if (!client.enableTLS(std::move(context)))
        return false;

    client.setConnectionCallback([](const mg::WebSocketConnectionPointer &connection)
                                 {
                                     if (connection->connected())
                                     {
                                         std::cout << "connected to " << connection->peerAddress().toIpPort() << std::endl;
                                         connection->runEvery(0.1, [connection]()
                                                              {
                                                                  for (int i = 0; i < prev.size(); i++)
                                                                      prev[i] = '0' + rand() % 26;
                                                                  sendQueue.push(prev);
                                                                  connection->send(sendQueue.back(), mg::ws::FRAMETYPE::BINARY_FRAME); //
                                                              });
                                     }
                                     else
                                         std::cout << mg::TimeStamp::now().toFormatString() << " "
                                                   << "disconnected from " << connection->peerAddress().toIpPort() << std::endl; //
                                 });

    client.setMessageCallback([](const mg::WebSocketConnectionPointer &con, mg::Buffer *message,
                                 mg::TimeStamp time, mg::ws::FRAMETYPE type)
                              {
                                  std::string msg = message->retrieveAllAsString();
                                  std::cout << "received:" << msg.size() << std::endl;
                                  assert(sendQueue.front() == msg);
                                  sendQueue.pop(); //
                              });
    client.connect();
    loop.loop();
    return 0;
}