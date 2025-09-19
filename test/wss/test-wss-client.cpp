#include "mgnetframe.h"

#include <csignal>
#include <queue>

int maxsize = 1048576;
mg::EventLoop *_loop = nullptr;
mg::ws::WsClient *_client = nullptr;

void sighandle(int sig)
{
    if (sig != SIGINT && sig != SIGTERM)
        return;

    _client->stop();
    _client->disconnect();
}

int main()
{
    signal(SIGINT, sighandle);
    signal(SIGTERM, sighandle);

    {
        std::string prev;
        std::queue<std::string> sendQueue;
        mg::EventLoop loop("loop");
        mg::ws::WsClient client(mg::IPV4_DOMAIN, mg::TCP_SOCKET, &loop, mg::InternetAddress("192.168.71.27", 18889), "ws-client");

        _loop = &loop;
        _client = &client;
        auto context = mg::SslContext::createClient("./server.crt");
        if (!client.enableTLS(std::move(context)))
            return false;

        client.setConnectionCallback([&sendQueue, &prev](const mg::WebSocketConnectionPointer &connection)
                                     {
                                         if (connection->connected())
                                         {
                                             std::string().swap(prev);
                                             std::queue<std::string>().swap(sendQueue);
                                             std::cout << "connected to " << connection->peerAddress().toIpPort() << std::endl;
                                             connection->runEvery(0.1, [connection, &sendQueue, &prev]()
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
                                             std::cout << mg::TimeStamp::now().toFormatString() << " "
                                                       << "disconnected from " << connection->peerAddress().toIpPort() << std::endl;
                                         } //
                                     });

        client.setMessageCallback([&sendQueue](const mg::WebSocketConnectionPointer &con, mg::Buffer *message,
                                               mg::TimeStamp time, mg::ws::FRAMETYPE type)
                                  {
                                      std::string msg = message->retrieveAllAsString();
                                      std::cout << "received:" << msg.size() << std::endl;
                                      assert(sendQueue.front() == msg);
                                      sendQueue.pop(); //
                                  });

        client.setWriteCompleteCallback([](const mg::WebSocketConnectionPointer &connection)
                                        {
                                            if (!connection->connected())
                                            {
                                                mg::EventLoop *loop = connection->getLoop();
                                                loop->quit();
                                            } //
                                        });

        client.enableRetry();
        client.connect();
        loop.loop();
    }

    mg::shutdownMgnetframeLibrary();
    return 0;
}