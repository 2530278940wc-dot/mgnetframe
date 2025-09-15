#include "mgnetframe.h"

void mg::shutdownMgnetframeLibrary()
{
    RedisPoolManager::destroyInstance();
    MysqlConnectionPool::destroyInstance();
    CommonServer::destroyInstance();
    SHUTDOWNLOG();
}