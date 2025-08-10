#include "zlib-wrapper.h"
#include <cassert>

using namespace std;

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

    return 0;
}