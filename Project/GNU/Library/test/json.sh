#!/bin/sh

# tfsjson: unit tests, expected traces of the test files, traces with data in chunks
# Test files: see regression.sh
files="${TFSXML_TESTING_FILES:-${srcdir:-.}/../../../../tfsxml-RegressionTestingFiles}/Json"
if test ! -d "${files}" ; then
    echo "Test files not found in ${files}, skipped"
    exit 77
fi
./test/HowToUse_Json "${files}/Formats/Report.json" || exit 1
exec ./test/RegressionTest --no-time "${files}"
