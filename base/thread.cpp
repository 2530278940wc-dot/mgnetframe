#include "thread.h"
#include "current-thread.h"

#include <future>

std::atomic<int32_t> mg::Thread::_threadIndex(0);

mg::Thread::Thread(ThreadFunction cb, const std::string &name)
    : _start(false), _join(false), _tid(0),
      _name(name), _function(std::move(cb))
{
    setDefaultName();
}

mg::Thread::~Thread()
{
    if (_start && !_join)
        _thread->detach();
}

void mg::Thread::start()
{
    _start = true;
    std::promise<int> promise;
    std::future<int> future = promise.get_future();
    _thread = std::shared_ptr<std::thread>(new std::thread(
        [&]()
        {
            promise.set_value(currentThread::tid());
            this->_function();
        }));
    this->_tid = future.get();
}

void mg::Thread::join()
{
    this->_join = true;
    _thread->join();
}

void mg::Thread::setDefaultName()
{
    int num = _threadIndex++;
    if (this->_name.empty())
    {
        char buf[32] = {0};
        snprintf(buf, sizeof(buf), "Thread[%d]", num);
        this->_name = buf;
    }
}
