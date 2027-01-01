/* Common part of the benchmarks of the XML and JSON parsers: what is read is sent to a sink,
 * so it is possible to check that all the libraries read the same content */
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

/* LIBRARY selects only one of the libraries (for the size of the code), else all are included */
#if defined(LIBRARY)
    #define WITH(INDEX) (LIBRARY == INDEX)
#elif defined(BENCH_OTHERS)
    #define WITH(INDEX) 1
#else
    #define WITH(INDEX) (INDEX < 2) /* Only the C and C++ interfaces of this library */
#endif

#if defined(__GNUC__)
    #define NOINLINE __attribute__((noinline))
    #define INLINE inline __attribute__((always_inline))
    #define COLD __attribute__((noinline, cold))
#else
    #define NOINLINE
    #define INLINE inline
    #define COLD
#endif

struct sink
{
    bool         Check = false;     /* Compare the whole content, else only what forces the library to provide it */
    std::string* Dump = nullptr;    /* Readable form */
    uint64_t     Sum = 0;
    uint64_t     Hash = 14695981039346656037ULL;

    void hash(const char* Data, size_t Size) { for (size_t i = 0; i < Size; i++) Hash = (Hash ^ (unsigned char)Data[i]) * 1099511628211ULL; }

    /* Name, value... Type is any character, different for each kind of content */
    void add(char Type, std::string_view Value = std::string_view())
    {
        Sum += (unsigned char)Type + Value.size() + (Value.empty() ? 0 : (unsigned char)Value.back());
        if (Check || Dump)
            store(Type, Value);
    }
    void number(double Value)
    {
        Sum += (uint64_t)(int64_t)Value;
        if (Check || Dump)
            store(Value);
    }
    void boolean(bool Value) { add("ft"[Value]); } /* No jump, for all the libraries: the value can not be predicted by the processor */

private:
    /* Not used during the measures, so not inline: the code of the measures is only a few instructions */
    COLD void store(char Type, std::string_view Value)
    {
        if (Check)
        {
            const uint32_t Size = (uint32_t)Value.size();
            hash(&Type, 1);
            hash((const char*)&Size, sizeof(Size));
            hash(Value.data(), Value.size());
        }
        if (Dump)
        {
            *Dump += Type;
            *Dump += Value;
            *Dump += ' ';
        }
    }
    COLD void store(double Value)
    {
        if (Check)
            hash((const char*)&Value, sizeof(Value));
        if (Dump)
            *Dump += "#" + std::to_string(Value) + ' ';
    }
};

/* Buffer kept between the calls, for the libraries decoding in a buffer provided by the caller */
struct buffer
{
    std::vector<char> Data;
    char* reserve(size_t Size)
    {
        if (Data.size() < Size)
            Data.resize(Size * 2);
        return Data.data();
    }
};

struct content
{
    char*  Data; /* Followed by at least 64 NUL characters (requested by simdjson). It is a copy, the libraries working in place modify it */
    size_t Size;
};

struct library
{
    const char* Name;
    bool (*Read)(const content& Content, sink& Sink); /* Everything, decoded. Return false if there is an error */
    bool (*Find)(const content& Content, sink& Sink); /* Only the title in the info part, at the end of the content */
};

/* Random but always the same, the next contents are different if the same generator is used */
struct generator
{
    unsigned long long Random = 88172645463325252ULL; /* xorshift64 */
    unsigned random(unsigned Max) { Random ^= Random << 13; Random ^= Random >> 7; Random ^= Random << 17; return (unsigned)(Random % Max); }
    std::string words(unsigned Count, unsigned Special_Rate, const char* Special0, const char* Special1)
    {
        static const char* const Words[] = { "Notes", "on", "Clocks", "for", "the", "Morning", "Engineer", "caf\xC3\xA9", "of", "Small", "Rivers", "and", "Bridges" };
        std::string Text;
        for (unsigned i = 0; i < Count; i++)
        {
            if (i)
                Text += random(Special_Rate) ? " " : random(2) ? Special0 : Special1;
            Text += Words[random(sizeof(Words) / sizeof(*Words))];
        }
        return Text;
    }
};

/* Other contents, only for Read */
enum { content_long, content_values, content_small, contents_count };

static const int Depth_Max = 1000; /* Limit of the recursion in this program, it is not the one of the libraries */
