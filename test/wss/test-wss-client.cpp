#include "log.h"
#include "ws-client.h"

#include <csignal>
#include <queue>

std::shared_ptr<mg::EventLoop> loop;
std::shared_ptr<mg::ws::WsClient> client;
std::queue<std::string> sendQueue;
int maxsize = 1048576;
std::string prev;

void sighandle(int sig)
{
    if (sig != SIGINT && sig != SIGTERM)
        return;

    client->stop();
    loop->quit();
}

int main()
{
    signal(SIGINT, sighandle);
    signal(SIGTERM, sighandle);

    loop = std::make_shared<mg::EventLoop>("loop");
    client = std::make_shared<mg::ws::WsClient>(mg::IPV4_DOMAIN, mg::TCP_SOCKET,
                                                loop.get(), mg::InternetAddress("192.168.71.27", 18889), "ws-client");

    auto context = mg::SslContext::createClient("./server.crt");
    if (!client->enableTLS(std::move(context)))
        return false;

    client->setConnectionCallback([](const mg::WebSocketConnectionPointer &connection)
                                  {
                                      if (connection->connected())
                                      {
                                          std::cout << "connected to " << connection->peerAddress().toIpPort() << std::endl;
                                          connection->runEvery(0.1, [connection]()
                                                               {
                                                                   if (sendQueue.size() > 10)
                                                                       return;
                                                                   int size = ::rand() % maxsize;
                                                                   prev.resize(size);
                                                                   for (int i = 0; i < prev.size(); i++)
                                                                       prev[i] = '0' + rand() % 26;
                                                                   sendQueue.push(prev);
                                                                   connection->send(sendQueue.back(), mg::ws::FRAMETYPE::BINARY_FRAME); //
                                                               });
                                      }
                                      else
                                      {
                                          std::queue<std::string>().swap(sendQueue);
                                          std::cout << mg::TimeStamp::now().toFormatString() << " "
                                                    << "disconnected from " << connection->peerAddress().toIpPort() << std::endl;
                                      } //
                                  });

    client->setMessageCallback([](const mg::WebSocketConnectionPointer &con, mg::Buffer *message,
                                  mg::TimeStamp time, mg::ws::FRAMETYPE type)
                               {
                                   std::string msg = message->retrieveAllAsString();
                                   std::cout << "received:" << msg.size() << std::endl;
                                   assert(sendQueue.front() == msg);
                                   sendQueue.pop(); //
                               });

    client->enableRetry();
    client->connect();
    loop->loop();
    return 0;
}