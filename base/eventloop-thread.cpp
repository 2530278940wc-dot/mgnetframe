#include "eventloop-thread.h"

#include "event-loop.h"

mg::EventLoopThread::EventLoopThread(std::string name, ThreadInitialFunction function)
    : _name(name), _loop(nullptr), _quit(false),
      _thread(std::bind(&EventLoopThread::run, this), name),
      _callback(function)
{
    ;
}

mg::EventLoopThread::~EventLoopThread()
{
    this->_quit = true;
    if (this->_loop)
    {
        _loop->quit();
        _thread.join();
    }
}

mg::EventLoop *mg::EventLoopThread::startLoop()
{
    std::future<EventLoop *> future = this->_promise.get_future();
    this->_thread.start();
    this->_loop = future.get();
    return this->_loop;
}

void mg::EventLoopThread::run()
{
    EventLoop loop(this->_name);
    this->_promise.set_value(&loop);
    if (this->_callback)
        this->_callback(&loop);
    loop.loop();
}
