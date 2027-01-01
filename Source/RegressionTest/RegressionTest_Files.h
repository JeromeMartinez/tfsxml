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
 * Files and directories, for the tests in C++
 */

#ifndef REGRESSIONTEST_FILES_H
#define REGRESSIONTEST_FILES_H

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#ifdef _WIN32
    #include <windows.h>
#else
    #include <dirent.h>
    #include <sys/stat.h>
#endif

namespace regressiontest_files
{

inline bool read_file(const std::string& name, std::string& data)
{
    FILE* f = fopen(name.c_str(), "rb");
    if (!f) {
        return false;
    }
    char buf[65536];
    size_t size;
    data.clear();
    while ((size = fread(buf, 1, sizeof(buf), f))) {
        data.append(buf, size);
    }
    fclose(f);
    return true;
}

inline bool write_file(const std::string& name, const std::string& data)
{
    FILE* f = fopen(name.c_str(), "wb");
    if (!f) {
        return false;
    }
    const bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
    return fclose(f) == 0 && ok;
}

inline bool ends_with(const std::string& s, const char* suffix)
{
    const size_t len = strlen(suffix);
    return s.size() >= len && !s.compare(s.size() - len, len, suffix);
}

/* Files of a directory (recursive) or the file itself, sorted */
inline void list_files(const std::string& path, std::vector<std::string>& files)
{
#ifdef _WIN32
    WIN32_FIND_DATAA data;
    HANDLE h = FindFirstFileA((path + "\\*").c_str(), &data);
    if (h == INVALID_HANDLE_VALUE) {
        files.push_back(path);
        return;
    }
    std::vector<std::string> names;
    do {
        if (strcmp(data.cFileName, ".") && strcmp(data.cFileName, "..")) {
            names.push_back(data.cFileName);
        }
    } while (FindNextFileA(h, &data));
    FindClose(h);
    std::sort(names.begin(), names.end());
    for (size_t i = 0; i < names.size(); i++) {
        list_files(path + "\\" + names[i], files);
    }
#else
    struct stat st;
    if (stat(path.c_str(), &st) || !S_ISDIR(st.st_mode)) {
        files.push_back(path);
        return;
    }
    DIR* dir = opendir(path.c_str());
    if (!dir) {
        return;
    }
    std::vector<std::string> names;
    while (struct dirent* entry = readdir(dir)) {
        if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..")) {
            names.push_back(entry->d_name);
        }
    }
    closedir(dir);
    std::sort(names.begin(), names.end());
    for (size_t i = 0; i < names.size(); i++) {
        list_files(path + "/" + names[i], files);
    }
#endif
}

} /* namespace */

#endif
