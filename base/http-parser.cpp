#include "http-parser.h"
#include <sstream>
#include <iomanip>
#include <strings.h>

#include <unordered_set>

mg::http::HttpData &mg::http::HttpData::operator=(HttpData &&other)
{
    if (this != &other)
    {
        this->status = other.status;
        this->method = std::move(other.method);
        this->path = std::move(other.path);
        this->headers = std::move(other.headers);
        this->body = std::move(other.body);
        this->isComplete = other.isComplete;
        this->lastCheckIndex = other.lastCheckIndex;
    }
    return *this;
}

void mg::http::HttpData::setVersion(int version)
{
    this->version = version;
}

int mg::http::HttpData::getVersion() const
{
    return this->version;
}

void mg::http::HttpData::setMethod(HttpMethod method)
{
    if (this->type != HttpType::REQUEST)
        return;
    this->method = methodToString(method);
}

const std::string &mg::http::HttpData::getMethod() const
{
    return this->method;
}

void mg::http::HttpData::setPath(const std::string &path)
{
    if (this->type != HttpType::REQUEST)
        return;
    this->path = path;
}

const std::string &mg::http::HttpData::getPath() const
{
    return this->path;
}

bool mg::http::HttpData::hasHeader(const std::string &key) const
{
    return this->headers.count(key);
}

const std::string &mg::http::HttpData::getHeader(const std::string &key, bool decode)
{
    static thread_local const std::string memo;
    auto it = this->headers.find(key);
    if (it == this->headers.end())
        return memo;

    if (decode)
    {
        if (it->second.second == 1)
            return it->second.first;

        if (it->second.second == 2)
            return memo;

        std::string temp = std::move(it->second.first);
        if (!urlDecode(temp, it->second.first))
        {
            it->second.second = 2;
            return memo;
        }
    }

    return it->second.first;
}

const std::string &mg::http::HttpData::getBody() const
{
    return this->body;
}

void mg::http::HttpData::setStatus(HttpStatus status)
{
    if (this->type != HttpType::RESPONSE)
        return;
    this->status = status;
}

mg::http::HttpStatus mg::http::HttpData::getStatus() const
{
    return this->status;
}

std::string mg::http::HttpData::responseHead() const
{
    if (this->type != HttpType::RESPONSE)
        return "";
    std::stringstream response;
    response << "HTTP/1." << this->version << " "
             << static_cast<uint16_t>(status) << " "
             << statusToString(status) << "\r\n";
    for (const auto &val : headers)
        response << val.first << ": " << val.second.first << "\r\n";
    return response.str();
}

std::string mg::http::HttpData::response() const
{
    if (this->type != HttpType::RESPONSE)
        return "";
    std::stringstream response;
    response << this->responseHead();
    if (body.size() > 0)
        response << "Content-Length: " << std::to_string(body.size()) << "\r\n";
    response << "\r\n" << body;
    return response.str();
}

std::string mg::http::HttpData::requestHead() const
{
    if (this->type != HttpType::REQUEST)
        return "";
    std::stringstream request;
    request << this->method << " "
            << this->path << " "
            << "HTTP/1." << this->version << "\r\n";
    for (const auto &val : headers)
        request << val.first << ": " << val.second.first << "\r\n";
    return request.str();
}

std::string mg::http::HttpData::request() const
{
    if (this->type != HttpType::REQUEST)
        return "";
    std::stringstream request;
    request << this->requestHead();
    if (body.size() > 0)
        request << "Content-Length: " << std::to_string(body.size()) << "\r\n";
    request << "\r\n" << body;
    return request.str();
}

std::vector<std::string> mg::split(const std::string &str, const std::string &delimiter)
{
    if (delimiter.empty())
        return {str};
    std::vector<std::string> ret;

    size_t start = 0, end;
    while ((end = str.find(delimiter, start)) != std::string::npos)
    {
        std::string temp = str.substr(start, end - start);
        if (!temp.empty())
            ret.emplace_back(temp);
        start = end + delimiter.size();
    }
    std::string temp = str.substr(start);
    if (!temp.empty())
        ret.push_back(temp);
    return ret;
}

std::vector<std::string> mg::split(const std::string &str, const std::vector<char> &delimiters)
{
    std::vector<std::string> result;
    if (str.empty())
        return result;

    std::unordered_set<char> delimiterSet(delimiters.begin(), delimiters.end());

    size_t start = 0;
    for (size_t i = 0; i <= str.length(); ++i)
    {
        if (i == str.length() || delimiterSet.count(str[i]))
        {
            std::string temp = str.substr(start, i - start);
            if (!temp.empty())
                result.emplace_back(temp);
            start = i + 1;
        }
    }

    return result;
}

std::vector<std::string> mg::split(const std::string &str, const std::initializer_list<char> &delimiters)
{
    std::vector<char> spilters = delimiters;
    return mg::split(str, spilters);
}

bool mg::http::urlDecode(const std::string &str, std::string &result)
{
    result.clear();
    result.reserve(str.size());

    for (size_t i = 0; i < str.size();)
    {
        if (str[i] == '%')
        {
            if (i + 2 >= str.size())
                return false;

            char hex1 = str[i + 1];
            char hex2 = str[i + 2];
            if (!std::isxdigit(hex1) || !std::isxdigit(hex2))
                return false;

            int value = 0;
            std::istringstream iss(str.substr(i + 1, 2));
            if (!(iss >> std::hex >> value))
                return false;

            result += static_cast<unsigned char>(value);
            i += 3;
        }
        else if (str[i] == '+')
        {
            result += ' ';
            i++;
        }
        else
        {
            result += str[i];
            i++;
        }
    }

    return true;
}

std::string mg::http::urlEncode(const std::string &input)
{
    const char hex[] = "0123456789ABCDEF";
    std::vector<char> escaped(input.size() * 3 + 1); // Worst case size
    const char *p = input.c_str();
    char *q = escaped.data();

    while (*p && (q - escaped.data() < static_cast<ptrdiff_t>(escaped.size() - 3)))
    {
        if (*p == ' ')
        {
            *q++ = '+';
            p++;
            continue;
        }
        if ((*p >= '0' && *p <= '9') ||
            (*p >= 'A' && *p <= 'Z') ||
            (*p >= 'a' && *p <= 'z'))
        {
            *q++ = *p++;
            continue;
        }
        *q++ = '%';
        *q++ = hex[(*p >> 4) & 0xf];
        *q++ = hex[*p & 0xf];

        p++;
    }
    *q = '\0';

    return escaped.data();
}

static std::string tolower(const std::string &str)
{
    std::string res = str;
    std::transform(res.begin(), res.end(), res.begin(), [](unsigned char c)
                   { return std::tolower(c); });
    return res;
}

int mg::http::parse(mg::Buffer &buf, mg::http::HttpData &package)
{
    if (package.isComplete)
    {
        package.isComplete = false;
        package.lastCheckIndex = 0;
    }

    const char *method, *path;
    const char *message;
    int minor_version = 0, status = 0;
    struct phr_header headers[256];
    size_t method_len, path_len, num_headers, message_len;
    num_headers = sizeof(headers) / sizeof(headers[0]);

    int ret = 0;
    if (package.type == HttpType::REQUEST)
    {
        ret = ::phr_parse_request(reinterpret_cast<char *>(buf.readPeek()), buf.readableBytes(),
                                  &method, &method_len, &path, &path_len, &minor_version, headers, &num_headers, package.lastCheckIndex);
    }
    else
    {
        ret = ::phr_parse_response(reinterpret_cast<char *>(buf.readPeek()), buf.readableBytes(),
                                   &minor_version, &status, &message, &message_len, headers, &num_headers, package.lastCheckIndex);
    }

    if (ret < 0)
    {
        if (ret == -2)
            package.lastCheckIndex = buf.readableBytes(); // for fast countermeasure
        return ret;
    }

    // get body size
    auto index = std::find_if(headers, headers + num_headers, [](const phr_header &header)
                              {
                                  char pattern[] = "content-length";
                                  if (header.name_len != sizeof(pattern) - 1)
                                      return false;
                                  return !::strncasecmp(header.name, pattern, header.name_len); //
                              });

    int body_size = 0;
    if (index != headers + num_headers)
    {
        int count_size = std::count_if(index->value, index->value + index->value_len, [](char c)
                                       { return std::isdigit(c); });
        if (count_size != index->value_len)
            return -1;

        std::string length = std::string(index->value, index->value_len);

        body_size = std::stoi(length);
        if (buf.readableBytes() < ret + body_size)
            return -2;

        package.headers["content-length"] = std::make_pair(std::move(length), 0);
    }

    package.isComplete = true;
    package.version = minor_version;

    if (package.type == HttpType::REQUEST)
    {
        // get path
        package.path = std::string(path, path_len);
        // get request method
        package.method = std::string(method, method_len);
    }
    else
    {
        // get status
        package.status = static_cast<HttpStatus>(status);
        // get message
        package.message = std::string(message, message_len);
    }

    // get all headers
    for (int i = 0; i < num_headers; i++)
    {
        if (headers + i == index)
            continue;

        std::string head = tolower(std::string(headers[i].name, headers[i].name_len));
        package.headers[std::move(head)] = std::make_pair(std::string(headers[i].value, headers[i].value_len), 0);
    }

    buf.retrieve(ret);
    package.body = buf.retrieveAsString(body_size);
    return ret;
}