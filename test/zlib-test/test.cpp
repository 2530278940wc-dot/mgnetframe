#include "zlib-wrapper.h"
#include "http-parser.h"
#include <cassert>

using namespace std;

void test_split()
{
    // 测试基本功能
    {
        std::vector<std::string> result = mg::split("a,b,c", ",");
        assert(result.size() == 3);
        assert(result[0] == "a");
        assert(result[1] == "b");
        assert(result[2] == "c");
        std::cout << "Test 1 passed: Basic split" << std::endl;
    }

    // 测试空分隔符
    {
        std::vector<std::string> result = mg::split("abc", "");
        assert(result.size() == 1);
        assert(result[0] == "abc");
        std::cout << "Test 2 passed: Empty delimiter" << std::endl;
    }

    // 测试没有分隔符的字符串
    {
        std::vector<std::string> result = mg::split("abc", ",");
        assert(result.size() == 1);
        assert(result[0] == "abc");
        std::cout << "Test 3 passed: No delimiter in string" << std::endl;
    }

    // 测试开头和结尾有分隔符的情况
    {
        std::vector<std::string> result = mg::split(",a,b,", ",");
        assert(result.size() == 2);
        assert(result[0] == "a");
        assert(result[1] == "b");
        std::cout << "Test 4 passed: Delimiters at start and end (empty strings ignored)" << std::endl;
    }

    // 测试连续分隔符
    {
        std::vector<std::string> result = mg::split("a,,b", ",");
        assert(result.size() == 2);
        assert(result[0] == "a");
        assert(result[1] == "b");
        std::cout << "Test 5 passed: Consecutive delimiters (empty strings ignored)" << std::endl;
    }

    // 测试多字符分隔符
    {
        std::vector<std::string> result = mg::split("a::b::c", "::");
        assert(result.size() == 3);
        assert(result[0] == "a");
        assert(result[1] == "b");
        assert(result[2] == "c");
        std::cout << "Test 6 passed: Multi-character delimiter" << std::endl;
    }

    std::cout << "All tests passed!" << std::endl;
}

int main()
{
    string input, output, result;
    for (int i = 0; i < 8096; i++)
        input += i % 26 + 'a';
    mg::zlib::compress(input, output);
    mg::zlib::decompress(output, result);
    assert(input == result);

    input.clear();
    for (int i = 0; i < 16635; i++)
        input += (i + rand()) % 26 + 'a';
    mg::zlib::compress(input, output);
    mg::zlib::decompress(output, result);
    assert(input == result);

    test_split();

    return 0;
}