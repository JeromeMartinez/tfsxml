/* Speed and memory of a library, selected with LIBRARY. The result is a line for bench.sh
 * There is 1 program per library: with all of them in the same one, the compiler optimizes less some of them */
#include FORMAT
#include <algorithm>
#include <chrono>

/* Memory allocated by the libraries, with the interposition supported by glibc and Emscripten */
static size_t Memory_Current, Memory_Peak;
#if defined(__GLIBC__) || defined(__EMSCRIPTEN__)
#include <errno.h>
#include <malloc.h>
#ifdef __EMSCRIPTEN__
#include <emscripten/heap.h>
#define NOTHROW
#define __libc_malloc   emscripten_builtin_malloc
#define __libc_calloc   emscripten_builtin_calloc
#define __libc_realloc  emscripten_builtin_realloc
#define __libc_memalign emscripten_builtin_memalign
#define __libc_free     emscripten_builtin_free
#else
#define NOTHROW noexcept /* Same as in the headers of glibc */
extern "C"
{
    void* __libc_malloc(size_t);
    void* __libc_calloc(size_t, size_t);
    void* __libc_realloc(void*, size_t);
    void* __libc_memalign(size_t, size_t);
    void  __libc_free(void*);
}
#endif
static void* allocated(void* Pointer)
{
    Memory_Current += malloc_usable_size(Pointer);
    Memory_Peak = std::max(Memory_Peak, Memory_Current);
    return Pointer;
}
extern "C"
{
    void* malloc(size_t Size) NOTHROW { return allocated(__libc_malloc(Size)); }
    void* calloc(size_t Count, size_t Size) NOTHROW { return allocated(__libc_calloc(Count, Size)); }
    void* memalign(size_t Align, size_t Size) NOTHROW { return allocated(__libc_memalign(Align, Size)); }
    void* aligned_alloc(size_t Align, size_t Size) NOTHROW { return allocated(__libc_memalign(Align, Size)); }
    int posix_memalign(void** Pointer, size_t Align, size_t Size) NOTHROW { *Pointer = memalign(Align, Size); return *Pointer ? 0 : ENOMEM; }
    void free(void* Pointer) NOTHROW { Memory_Current -= malloc_usable_size(Pointer); __libc_free(Pointer); }
    void* realloc(void* Pointer, size_t Size) NOTHROW
    {
        const size_t Before = malloc_usable_size(Pointer);
        void* const New = __libc_realloc(Pointer, Size);
        if (New || !Size)
            Memory_Current -= Before;
        return allocated(New);
    }
}
#endif

static const size_t Size_Small = 1000;
static const size_t Size_Medium = 100000;
static const size_t Size_Big = 10000000;
static const size_t Size_Huge = 1000000000;
static const library& Library = *Libraries[0];
static volatile uint64_t Sink_Sum;
static bool Ok = true;

/* The content, several times. Some libraries modify it, so it is copied again before each measure, for all the libraries */
struct copies
{
    const std::string& Data;
    size_t             Count, Step;
    std::vector<char>  Buffer;

    explicit copies(const std::string& Data_) : Data(Data_), Count(std::max((size_t)1, 200000 / Data_.size())), Step((Data_.size() + 64 + 63) / 64 * 64), Buffer(Count * Step) {}
    content get(size_t Index) { return { Buffer.data() + Index * Step, Data.size() }; }
    void reset()
    {
        for (size_t i = 0; i < Count; i++)
        {
            memcpy(get(i).Data, Data.data(), Data.size());
            memset(get(i).Data + Data.size(), 0, Step - Data.size());
        }
    }
};

typedef bool (*function)(const content& Content, sink& Sink);

static void check(function Function, copies& Copies, const sink& Expected)
{
    sink Sink;
    Sink.Check = true;
    Copies.reset();
    if (!Function(Copies.get(0), Sink) || Sink.Hash != Expected.Hash)
    {
        fprintf(stderr, "Wrong result: %s, %zu bytes\n", Library.Name, Copies.Data.size());
        Ok = false;
    }
}

static void measure(function Function, copies& Copies, double& Speed)
{
    double Total = 0;
    for (int Run = 0; Run < 3 || Total < 0.05; Run++) /* The first one has to get the memory from the system */
    {
        sink Sink;
        Copies.reset();
        const auto Begin = std::chrono::steady_clock::now();
        for (size_t i = 0; i < Copies.Count; i++)
            Function(Copies.get(i), Sink);
        const double Time = std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count();
        Sink_Sum = Sink.Sum;
        Total += Time;
        Speed = std::max(Speed, (double)(Copies.Data.size() * Copies.Count) / 1e6 / Time);
    }
}

/* Maximum allocated while reading a big content, compared to its size */
static void print_memory(int Kind)
{
    sink Expected;
    Expected.Check = true;
    const std::string Data = generate_other(Kind, Size_Big, Expected);
    copies Copies(Data);
    Memory_Peak = Memory_Current;
    const size_t Before = Memory_Current;
    check(Library.Read, Copies, Expected);
    printf("%.4f\n", (double)(Memory_Peak - Before) / (double)Data.size());
}

/* Speed with 1 GB. Fewer runs, the slowest libraries need 20 seconds for each one. The content is generated again before each of them instead
 * of being copied: it is only once in memory, the library can use the rest */
static void print_huge()
{
    double Speed = 0;
    for (int Run = 0; Run < 3; Run++)
    {
        sink Expected[2], Sink;
        Expected[0].Check = Expected[1].Check = Sink.Check = !Run; /* The first one is only for checking the result */
        std::string Data = generate(Size_Huge, Expected[0], Expected[1]);
        const size_t Size = Data.size();
        Data.resize(Size + 64); /* NUL characters, see content */
        const auto Begin = std::chrono::steady_clock::now();
        const bool Result = Library.Read({ &Data[0], Size }, Sink);
        const double Time = std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count();
        Sink_Sum = Sink.Sum;
        if (Run)
            Speed = std::max(Speed, (double)Size / 1e6 / Time);
        if (!Result || Sink.Hash != Expected[0].Hash)
        {
            fprintf(stderr, "Wrong result: %s, %zu bytes\n", Library.Name, Size);
            Ok = false;
        }
    }
    printf("%.0f\n", Speed);
}

/* Usage: bench [1 for keeping the freed memory in the program]: speeds
 *        bench huge: speed with 1 GB
 *        bench memory <kind of content>: memory, 1 kind per run because some libraries keep the memory between the contents */
int main(int argc, char* argv[])
{
    if (argc > 1 && !strcmp(argv[1], "huge"))
    {
        print_huge();
        return !Ok;
    }
    if (argc > 2 && !strcmp(argv[1], "memory"))
    {
        print_memory(atoi(argv[2]));
        return !Ok;
    }
    #ifdef __GLIBC__
    /* By default, the memory freed after a big content is given back to the system then requested again. Depending on the library
     * creating a tree, this is slower or faster than using again the same memory */
    if (argc > 1 && !strcmp(argv[1], "1"))
    {
        mallopt(M_MMAP_THRESHOLD, 32 * 1024 * 1024);
        mallopt(M_TRIM_THRESHOLD, 1024 * 1024 * 1024);
    }
    #endif
    static const int Rounds = 2;
    double Big = 0, Medium = 0, Small = 0, Find = 0, Others[contents_count] = {};
    for (const size_t Size : { Size_Big, Size_Medium, Size_Small }) /* The biggest one first, for the memory kept by the library between the calls */
    {
        sink Expected[2];
        Expected[0].Check = Expected[1].Check = true;
        const std::string Data = generate(Size, Expected[0], Expected[1]);
        copies Copies(Data);
        check(Library.Read, Copies, Expected[0]);
        check(Library.Find, Copies, Expected[1]);
        for (int Round = 0; Round < Rounds; Round++)
        {
            measure(Library.Read, Copies, Size == Size_Big ? Big : Size == Size_Medium ? Medium : Small);
            if (Size == Size_Big)
                measure(Library.Find, Copies, Find);
        }
    }
    for (int Kind = 0; Kind < contents_count; Kind++)
    {
        sink Expected;
        Expected.Check = true;
        const std::string Data = generate_other(Kind, Size_Medium, Expected);
        copies Copies(Data);
        check(Library.Read, Copies, Expected);
        for (int Round = 0; Round < Rounds; Round++)
            measure(Library.Read, Copies, Others[Kind]);
    }
    printf("%s\t%.0f\t%.0f\t%.0f", Library.Name, Small, Medium, Big);
    for (double Speed : Others)
        printf("\t%.0f", Speed);
    printf("\t%.0f\n", Find);
    return !Ok;
}
