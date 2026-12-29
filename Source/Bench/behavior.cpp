/* Handling of unusual content by each library: what is read from it and if there is an error */
#define BEHAVIOR /* The names of the elements are not the ones of the benchmark */
#include FORMAT
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>

static std::string readable(const std::string& In)
{
    std::string Out;
    char Hex[8];
    for (char c : In)
        if (c == '\n')
            Out += "\\n";
        else if ((unsigned char)c < 0x20 || (unsigned char)c >= 0x80)
        {
            snprintf(Hex, sizeof(Hex), "\\x%02X", (unsigned char)c);
            Out += Hex;
        }
        else
            Out += c;
    return Out;
}

/* The C++ interfaces have the same parser as the C ones */
static bool is_skipped(const library* Library) { return strstr(Library->Name, ", C++") != NULL; }

int main()
{
    for (const auto& Behavior : Behaviors)
    {
        std::string Data = Behavior[1];
        const size_t Size = Data.size();
        Data.append(64, '\0');
        printf("%s: %s\n", Behavior[0], readable(Behavior[1]).c_str());
        for (const library* const* Library = Libraries; *Library; Library++)
        {
            if (is_skipped(*Library))
                continue;
            std::string Dump;
            sink Sink;
            Sink.Dump = &Dump;
            const bool Result = (*Library)->Read({ Data.data(), Size }, Sink);
            printf("  %-28s %-6s %s\n", (*Library)->Name, Result ? "ok" : "error", readable(Dump).c_str());
        }
    }
    for (size_t Depth : { 100, 200, 300, 1000, 1100, 3000, 100000, 1000000 })
    {
        std::string Data;
        for (int End = 0; End < 2; End++)
            for (size_t i = 0; i < Depth; i++)
                Data += Deep[End];
        const size_t Size = Data.size();
        Data.append(64, '\0');
        printf("%zu levels\n", Depth);
        for (const library* const* Library = Libraries; *Library; Library++)
        {
            if (is_skipped(*Library))
                continue;
            fflush(stdout);
            const pid_t Child = fork(); /* It may crash, or be very slow */
            if (!Child)
            {
                alarm(5);
                sink Sink;
                _exit(!(*Library)->Read({ Data.data(), Size }, Sink));
            }
            int Status = 0;
            waitpid(Child, &Status, 0);
            printf("  %-28s %s\n", (*Library)->Name, WIFSIGNALED(Status) ? WTERMSIG(Status) == SIGALRM ? "more than 5 seconds" : "crash" : WEXITSTATUS(Status) ? "error" : "ok");
        }
    }
}
