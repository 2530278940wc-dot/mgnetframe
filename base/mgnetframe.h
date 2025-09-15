#ifndef __MG_MGNETFRAME_H__
#define __MG_MGNETFRAME_H__

#include "pch.h"
#include "event-loop.h"
#include "ws-server.h"
#include "ws-client.h"
#include "http-server.h"
#include "http-type.h"
#include "acceptor.h"
#include "eventloop-threadpool.h"
#include "json_fwd.hpp"
#include "mysql.h"
#include "redis.h"
#include "ssl-wrapper.h"
#include "threadpool.h"
#include "redis-connection-pool.h"
#include "mysql-connection-pool.h"
#include "common-server.h"
#include "function-callbacks.h"
#include "connector.h"
#include "buffer.h"
#include "acceptor.h"
#include "tcp-client.h"
#include "tcp-server.h"
#include "time-stamp.h"
#include "thread.h"
#include "ws-connection.h"
#include "zlib-wrapper.h"

namespace mg
{
    void shutdownMgnetframeLibrary();
};

#endif //__MG_MGNETFRAME_H__