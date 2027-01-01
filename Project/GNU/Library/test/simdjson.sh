#!/bin/sh

# simdjson compatibility layer: unit tests, and expected results of the test files
# Test files: see regression.sh
files="${TFSXML_TESTING_FILES:-${srcdir:-.}/../../../../tfsxml-RegressionTestingFiles}/Json"
if test ! -d "${files}" ; then
    echo "Test files not found in ${files}, only the unit tests are run"
    exec ./test/RegressionTest_Simdjson
fi
exec ./test/RegressionTest_Simdjson "${files}"
