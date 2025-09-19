#include <signal.h>
#include "mgnetframe.h"

mg::EventLoop *_loop = nullptr;

void onMessage(const mg::WebSocketConnectionPointer &link, mg::Buffer *buffer, mg::TimeStamp time, mg::ws::FRAMETYPE type)
{
    std::string data = buffer->retrieveAllAsString();
    link->send(data, type);
}

void sighandle(int sig)
{
    if (sig != SIGINT && sig != SIGTERM)
        return;
    _loop->quit();
}

int main()
{
    signal(SIGINT, sighandle);
    signal(SIGTERM, sighandle);

    {
        mg::LogConfig logConfig("debug", "./log", "server.log");
        INITLOG(logConfig);
        mg::EventLoop loop("ws-loop");
        _loop = &loop;
        mg::ws::WsServer server(&loop, mg::InternetAddress(18889), "ws-server");

        auto context = mg::SslContext::createServer("../wss/server.crt", "../wss/server.key");
        if (!server.enableTLS(std::move(context)))
            return false;

        server.setMessageCallback(std::bind(&onMessage, std::placeholders::_1, std::placeholders::_2,
                                            std::placeholders::_3, std::placeholders::_4));

        server.setConnectionCallback([](const mg::WebSocketConnectionPointer &connection)
                                     {
                                         if (connection->connected())
                                             LOG_DEBUG("{} connected", connection->name());
                                         else
                                             LOG_DEBUG("{} disconnected", connection->name()); //
                                     });

        server.setWriteCompleteCallback([](const mg::WebSocketConnectionPointer &connection)
                                        {
                                            LOG_DEBUG("{} write complete", connection->name()); //
                                        });

        server.start();
        loop.loop();
    }

    mg::shutdownMgnetframeLibrary();
    return 0;
}