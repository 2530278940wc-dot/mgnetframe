#ifndef __MG_HTTP_PACKET_PARSER_H__
#define __MG_HTTP_PACKET_PARSER_H__

#include "singleton.h"
#include "function-callbacks.h"
#include "picohttpparser.h"
#include "http-type.h"
#include "buffer.h"

#include <vector>
#include <tuple>
#include <algorithm>
#include <unordered_map>

namespace mg
{
    namespace http
    {
        enum class HttpType
        {
            REQUEST = 1,
            RESPONSE
        };

        class HttpData
        {
            friend int parse(mg::Buffer &buf, HttpData &package);

        public:
            HttpData(HttpType type) : type(type), status(HttpStatus::INVALID_STATUS),
                                      isComplete(false), lastCheckIndex(0), version(1) {}

            HttpData &operator=(HttpData &&other);

            void setVersion(int version);

            int getVersion() const;

            void setMethod(HttpMethod method);

            const std::string &getMethod() const;

            void setPath(const std::string &path);

            const std::string &getPath() const;

            bool hasHeader(const std::string &key) const;

            const std::string &getHeader(const std::string &key, bool decode = false);

            const std::string &getBody() const;

            void setStatus(HttpStatus status);

            HttpStatus getStatus() const;

            template <typename T, typename U>
            void setHeader(T &&key, U &&value)
            {
                this->headers.insert(std::make_pair(std::forward<T>(key), std::make_pair(std::forward<U>(value), 0)));
            }

            template <typename T>
            void setBody(T &&body)
            {
                if (this->type != HttpType::RESPONSE)
                    return;
                this->body = std::forward<T>(body);
            }

            std::string responseHead() const;

            std::string response() const;

            std::string requestHead() const;

            std::string request() const;

            inline HttpType getType() { return this->type; }

        private:
            HttpStatus status;
            std::string method;
            std::string path;
            std::string message;
            std::unordered_map<std::string, std::pair<std::string, uint8_t>> headers;
            std::string body;
            int version;

        private: // only use for parse data
            HttpType type;
            bool isComplete;
            size_t lastCheckIndex;
        };

        int parse(mg::Buffer &buf, HttpData &request);

        bool urlDecode(const std::string &str, std::string &result);

        std::string urlEncode(const std::string &str);
    }

    std::vector<std::string> split(const std::string &str, const std::string &delimiter);
    std::vector<std::string> split(const std::string &str, const std::vector<char> &delimiters);
    std::vector<std::string> split(const std::string &str, const std::initializer_list<char> &delimiters);
}

#endif //__MG_HTTP_PACKET_PARSER_H__