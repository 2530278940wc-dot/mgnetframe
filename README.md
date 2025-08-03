# mgnetframe

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](https://opensource.org/licenses/MIT)
[![C++](https://img.shields.io/badge/C++-11-blue.svg)](https://en.wikipedia.org/wiki/C%2B%2B11)
[![Platform](https://img.shields.io/badge/platform-Linux--x86__64-orange.svg)](#)

一个基于C++11的高性能网络通信框架，支持HTTP、WebSocket协议。

## 开发背景
mgnetframe 网络框架是在参考 [muduo](https://github.com/chenshuo/muduo) 网络库的基础上开发完成的。muduo 是一个知名的 C++ 网络库，以其高性能、简洁的设计和良好的代码可读性著称。在开发 mgnetframe 时，借鉴了 muduo 的以下优秀设计：

1. **基于 Reactor 模式的事件驱动架构**：采用 muduo 的单线程 Reactor 模式，并在此基础上支持了多线程和线程池模型，以充分利用多核性能。
2. **非阻塞 I/O 和 epoll 的使用**：继承了 muduo 对 epoll 的高效封装，实现了高性能的 I/O 多路复用。
3. **内存管理优化**：参考 muduo 的缓冲区设计，实现了高效的 Buffer 管理机制。
4. **清晰的事件回调机制**：采用了 muduo 的事件驱动编程模型，提供清晰的连接和消息回调接口。

在参考 muduo 的基础上，mgnetframe 进行了多项拓展和优化，包括：

1. **多协议支持**：除了基础的 TCP 通信，还实现了 HTTP 和 WebSocket 协议的支持。
2. **连接池管理**：新增了 Redis 和 MySQL 连接池的实现，提升数据库访问效率。
3. **更丰富的定时任务机制**：扩展了定时器功能将定时器生命周期与链接生命周期绑定，支持周期性和单次任务调度。
5. **第三方库集成**：集成了 Protobuf、spdlog、hiredis 和 MySQL client 等库，提供更完整的网络解决方案。

通过参考 muduo 网络库的设计思想并进行持续优化，mgnetframe 已经发展成为一个功能丰富、性能优异的网络通信框架，能够满足现代高性能网络服务的开发需求。

## 特性

- **多协议支持**：提供TCP、HTTP和WebSocket协议的完整实现
- **高性能架构**：基于epoll的I/O多路复用技术，支持高并发连接
- **连接池管理**：内置Redis和MySQL连接池，提升数据库访问效率
- **定时任务**：完善的定时器机制支持周期性和单次任务调度
- **线程模型**：灵活的线程池和多线程支持，充分利用多核性能

## 技术栈

- C++11
- Redis
- MySQL

## 安装指南

### 系统要求

- Linux系统（推荐Ubuntu 18.04+或CentOS 7+）
- GCC 5.4+ 或 Clang 3.8+
- CMake 3.10+

### 编译步骤

```bash
# 克隆仓库
$ git clone https://github.com/yourname/mgnetframe.git
$ cd mgnetframe

# 创建构建目录
$ mkdir build && cd build

# 配置项目
$ cmake ..

# 编译项目
$ make -j$(nproc)
```

## 使用示例

### 1. 创建TCP服务器
```cpp
#include "tcp-server.h"
#include "event-loop.h"

int main()
{
    mg::EventLoop loop("loop");
    mg::TcpServer server(&loop, mg::InternetAddress("0.0.0.0", 8080), "tcp-server");

    server.setConnectionCallback([](const mg::TcpConnectionPointer &conn)
                                 {
                                     if (conn->connected())
                                         std::cout << "New connection from " << conn->peerAddress().toIpPort() << std::endl;
                                     else
                                         std::cout << conn->peerAddress().toIpPort() << " disconnected" << std::endl; //
                                 });

    server.setMessageCallback([](const mg::TcpConnectionPointer &conn, mg::Buffer *buf, mg::TimeStamp receiveTime)
                              {
                                  std::string msg(buf->retrieveAllAsString());
                                  std::cout << "Received: " << msg;
                                  conn->send(msg); //
                              });

    server.start();
    loop.loop();
    return 0;
}
```

### 2. 创建websocket服务器
```cpp
#include "ws-server.h"

void onMessage(const mg::WebSocketConnectionPointer &link, mg::Buffer *buffer, mg::TimeStamp time, mg::ws::FRAMETYPE type)
{
    std::string data = buffer->retrieveAllAsString();
    if (type == mg::ws::FRAMETYPE::TEXT_FRAME)
        std::cout << "Receive: " << data << std::endl;
    link->send(data, type);
}

int main()
{
    mg::EventLoop loop("ws-loop");
    mg::ws::WsServer server(&loop, mg::InternetAddress(18888), "ws-server");

    // use ssl for wss
    // auto context = mg::SslContext::createServer("server.crt", "server.key");
    // if (!server.enableTLS(std::move(context)))
    //     return false;

    server.setMessageCallback(std::bind(&onMessage, std::placeholders::_1, std::placeholders::_2,
                                        std::placeholders::_3, std::placeholders::_4));

    server.setConnectionCallback([](const mg::WebSocketConnectionPointer &connection)
                                 {
                                     if (connection->connected())
                                         std::cout << connection->name() << " connected" << std::endl;
                                     else
                                         std::cout << connection->name() << " disconnected" << std::endl; //
                                 });

    server.setWriteCompleteCallback([](const mg::WebSocketConnectionPointer &connection)
                                    {
                                        std::cout << connection->name() << " write complete" << std::endl; //
                                    });

    server.start();
    loop.loop();
    return 0;
}
```

## 许可证

本项目采用MIT许可证。详情请参阅[LICENSE](LICENSE)文件。