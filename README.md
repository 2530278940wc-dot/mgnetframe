# mgnetframe

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](https://opensource.org/licenses/MIT)

一个基于C++11的高性能网络通信框架，支持TCP、HTTP和WebSocket协议。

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

## 许可证

本项目采用MIT许可证。详情请参阅[LICENSE](LICENSE)文件。