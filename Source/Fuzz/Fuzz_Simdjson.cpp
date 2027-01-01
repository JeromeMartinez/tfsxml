/* Copyright (c) MediaArea.net SARL

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

(MIT License)

*/

/*
 * Fuzzing of the simdjson compatibility layer
 *
 * The values are read in several ways (see RegressionTest_Simdjson_Dump.h),
 * with the same results if the content is at the end of the readable memory.
 * TFSJSON_SIMDJSON_REFERENCE: differential fuzzing, the results must also be
 * the same as the ones of simdjson (simdjson.cpp and simdjson.h from the
 * simdjson project), the compatibility layer is then built with
 * TFSJSON_SIMDJSON_NAMESPACE=tfsjson_simdjson.
 */

#ifdef _MSC_VER
    #define _CRT_SECURE_NO_WARNINGS
#endif
#include "RegressionTest/RegressionTest_Simdjson.h"
#include <cstdio>
#include <cstdlib>

using namespace regressiontest_simdjson;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const std::string content((const char*)data, size);
    std::string difference = compare_sizes(content);
#ifdef TFSJSON_SIMDJSON_REFERENCE
    if (difference.empty()) {
        difference = compare_reference(content);
    }
#endif
    if (!difference.empty()) {
        fprintf(stderr, "simdjson compatibility issue (%u bytes)\ninput: \"%s\"\n%s\n", (unsigned)size, escape(content).c_str(), difference.c_str());
        abort();
    }
    return 0;
}
