/* Speed and memory of a library, selected with LIBRARY. The result is a line for bench.sh
 * There is 1 program per library: with all of them in the same one, the compiler optimizes less some of them */
#include FORMAT
#include <algorithm>
#include <chrono>

/* Memory allocated by the libraries, with the interposition supported by glibc */
static size_t Memory_Current, Memory_Peak;
#ifdef __GLIBC__
#include <errno.h>
#include <malloc.h>
extern "C"
{
    void* __libc_malloc(size_t);
    void* __libc_calloc(size_t, size_t);
    void* __libc_realloc(void*, size_t);
    void* __libc_memalign(size_t, size_t);
    void  __libc_free(void*);
}
static void* allocated(void* Pointer)
{
    Memory_Current += malloc_usable_size(Pointer);
    Memory_Peak = std::max(Memory_Peak, Memory_Current);
    return Pointer;
}
extern "C"
{
    void* malloc(size_t Size) noexcept { return allocated(__libc_malloc(Size)); }
    void* calloc(size_t Count, size_t Size) noexcept { return allocated(__libc_calloc(Count, Size)); }
    void* memalign(size_t Align, size_t Size) noexcept { return allocated(__libc_memalign(Align, Size)); }
    void* aligned_alloc(size_t Align, size_t Size) noexcept { return allocated(__libc_memalign(Align, Size)); }
    int posix_memalign(void** Pointer, size_t Align, size_t Size) noexcept { *Pointer = memalign(Align, Size); return *Pointer ? 0 : ENOMEM; }
    void free(void* Pointer) noexcept { Memory_Current -= malloc_usable_size(Pointer); __libc_free(Pointer); }
    void* realloc(void* Pointer, size_t Size) noexcept
    {
        const size_t Before = malloc_usable_size(Pointer);
        void* const New = __libc_realloc(Pointer, Size);
        if (New || !Size)
            Memory_Current -= Before;
        return allocated(New);
    }
}
#endif

static const size_t Sizes[] = { 1000, 100000, 10000000 };
static const size_t Sizes_Count = sizeof(Sizes) / sizeof(*Sizes);
static const size_t Size_Other = 100000;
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

/* Usage: bench [1 for keeping the freed memory in the program] */
int main(int argc, char* argv[])
{
    #ifdef __GLIBC__
    /* By default, the memory freed after a big content is given back to the system then requested again. Depending on the library
     * creating a tree, this is slower or faster than using again the same memory */
    if (argc > 1 && !strcmp(argv[1], "1"))
    {
        mallopt(M_MMAP_THRESHOLD, 32 * 1024 * 1024);
        mallopt(M_TRIM_THRESHOLD, 1024 * 1024 * 1024);
    }
    #else
    (void)argc;
    (void)argv;
    #endif
    static const int Rounds = 2;
    double Speeds[Sizes_Count + 1] = {}, Memory = 0;
    for (size_t s = Sizes_Count; s--;) /* The biggest one first, for the memory kept by the library between the calls */
    {
        const bool Is_Last = s == Sizes_Count - 1;
        sink Expected[2];
        Expected[0].Check = Expected[1].Check = true;
        const std::string Data = generate(Sizes[s], Expected[0], Expected[1]);
        copies Copies(Data);
        Memory_Peak = Memory_Current;
        const size_t Before = Memory_Current;
        check(Library.Read, Copies, Expected[0]);
        if (Is_Last)
            Memory = (double)(Memory_Peak - Before) / (double)Data.size();
        check(Library.Find, Copies, Expected[1]);
        for (int Round = 0; Round < Rounds; Round++)
        {
            measure(Library.Read, Copies, Speeds[s]);
            if (Is_Last)
                measure(Library.Find, Copies, Speeds[s + 1]);
        }
    }
    printf("%s", Library.Name);
    for (double Speed : Speeds)
        printf("\t%.0f", Speed);
    printf("\t%.4f", Memory);
    for (int Kind = 0; Kind < contents_count; Kind++)
    {
        sink Expected;
        Expected.Check = true;
        const std::string Data = generate_other(Kind, Size_Other, Expected);
        copies Copies(Data);
        check(Library.Read, Copies, Expected);
        double Speed = 0;
        for (int Round = 0; Round < Rounds; Round++)
            measure(Library.Read, Copies, Speed);
        printf("\t%.0f", Speed);
    }
    printf("\n");
    return !Ok;
}
