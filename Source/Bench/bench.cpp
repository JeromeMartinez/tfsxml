/* Speed and memory, optionally compared to other libraries (BENCH_OTHERS)
 * Usage: bench [file with the sizes of the code, from size.sh] */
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
static volatile uint64_t Sink_Sum;

int main(int argc, char* argv[])
{
    std::vector<double> Extra;
    if (argc > 1)
    {
        FILE* File = fopen(argv[1], "r");
        double Size;
        while (File && fscanf(File, "%lf", &Size) == 1)
            Extra.push_back(Size);
        if (File)
            fclose(File);
    }

    const size_t Libraries_Count = sizeof(Libraries) / sizeof(*Libraries) - 1;
    std::vector<std::vector<double>> Speeds(Libraries_Count, std::vector<double>(Sizes_Count + 1));
    std::vector<double> Memory(Libraries_Count);
    bool Ok = true;
    for (size_t s = Sizes_Count; s--;) /* The biggest one first, for the memory kept by a library between the calls */
    {
        sink Expected[2];
        Expected[0].Check = Expected[1].Check = true;
        std::string Data = generate(Sizes[s], Expected[0], Expected[1]);
        const content Content = { Data.data(), Data.size() };
        Data.append(64, '\0');
        const content Padded = { Data.data(), Content.Size };

        for (size_t i = 0; i < Libraries_Count; i++)
        {
            Memory_Peak = Memory_Current;
            const size_t Before = Memory_Current;
            sink Read, Find;
            Read.Check = Find.Check = true;
            const bool Read_Ok = Libraries[i]->Read(Padded, Read);
            if (s == Sizes_Count - 1)
                Memory[i] = (double)(Memory_Peak - Before) / (double)Padded.Size;
            if (!Read_Ok || Read.Hash != Expected[0].Hash || !Libraries[i]->Find(Padded, Find) || Find.Hash != Expected[1].Hash)
            {
                fprintf(stderr, "Wrong result: %s, %zu bytes\n", Libraries[i]->Name, Padded.Size);
                Ok = false;
            }
        }

        /* Several rounds, so a temporary load of the machine does not penalize a library */
        for (int Round = 0; Round < 5; Round++)
            for (size_t i = 0; i < Libraries_Count; i++)
                for (size_t Find = 0; Find < (s == Sizes_Count - 1 ? 2 : 1); Find++)
                {
                    double& Speed = Speeds[i][s + Find];
                    const size_t Loops = std::max((size_t)1, 200000 / Padded.Size);
                    double Total = 0;
                    #ifdef __GLIBC__
                    malloc_trim(0); /* Else the cleaning of what the previous library freed is done, and counted, during this measure */
                    #endif
                    for (int Run = 0; Run < 3 || Total < 0.05; Run++) /* The first one has to get the memory from the system */
                    {
                        sink Sink;
                        const auto Begin = std::chrono::steady_clock::now();
                        for (size_t Loop = 0; Loop < Loops; Loop++)
                            (Find ? Libraries[i]->Find : Libraries[i]->Read)(Padded, Sink);
                        const double Time = std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count();
                        Sink_Sum = Sink.Sum;
                        Total += Time;
                        Speed = std::max(Speed, (double)(Padded.Size * Loops) / 1e6 / Time);
                    }
                }
    }

    printf("| Library | Read, 1 KB | Read, 100 KB | Read, 10 MB | Find, 10 MB | Memory |%s\n|---|---:|---:|---:|---:|---:|%s\n", Extra.empty() ? "" : " Extra size |", Extra.empty() ? "" : "---:|");
    for (size_t i = 0; i < Libraries_Count; i++)
    {
        printf("| %s |", Libraries[i]->Name);
        for (double Speed : Speeds[i])
            printf(" %.0f |", Speed);
        Memory[i] < 0.001 ? printf(" 0 |") : printf(" %.1f x |", Memory[i]);
        if (i < Extra.size())
            printf(" %.1f KB |", Extra[i] / 1000);
        printf("\n");
    }
    return !Ok;
}
