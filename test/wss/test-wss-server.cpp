#include "ws-server.h"
#include "log.h"

#include <csignal>

std::shared_ptr<mg::EventLoop> loop;
std::shared_ptr<mg::ws::WsServer> server;

void onMessage(const mg::WebSocketConnectionPointer &link, mg::Buffer *buffer, mg::TimeStamp time, mg::ws::FRAMETYPE type)
{
    std::string data = buffer->retrieveAllAsString();
    link->send(data, type);
}

void sighandle(int sig)
{
    if (sig != SIGINT && sig != SIGTERM)
        return;

    loop->quit();
    server.reset();
    loop.reset();
    SHUTDOWNLOG();
    mg::Logger::destroyInstance();
    ::exit(0);
}

int main()
{
    signal(SIGINT, sighandle);
    signal(SIGTERM, sighandle);

    mg::LogConfig logConfig("debug", "./log", "server.log");
    INITLOG(logConfig);
    loop = std::make_shared<mg::EventLoop>("ws-loop");
    server = std::make_shared<mg::ws::WsServer>(loop.get(), mg::InternetAddress(18889), "ws-server");

    auto context = mg::SslContext::createServer("./server.crt", "./server.key");
    if (!server->enableTLS(std::move(context)))
        return false;

    server->setMessageCallback(onMessage);

    server->setConnectionCallback([](const mg::WebSocketConnectionPointer &connection)
                                  {
                                      if (connection->connected())
                                          LOG_DEBUG("{} connected", connection->name());
                                      else
                                          LOG_DEBUG("{} disconnected", connection->name()); //
                                  });

    server->setWriteCompleteCallback([](const mg::WebSocketConnectionPointer &connection)
                                     {
                                         LOG_DEBUG("{} write complete", connection->name()); //
                                     });

    server->start();
    loop->loop();
    return 0;
}