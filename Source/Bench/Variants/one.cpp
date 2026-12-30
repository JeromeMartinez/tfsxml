/* One content in a loop: one <file.json|file.xml|size|long|num|small> <seconds> */
#include FORMAT
#include <chrono>
#include <fstream>
#include <sstream>
static const library& Library = *Libraries[0];
int main(int argc, char** argv)
{
    sink E[2]; std::string Data; const char* k = argv[1];
    if (strchr(k, '.')) { std::ifstream F(k, std::ios::binary); std::stringstream T; T << F.rdbuf(); Data = T.str(); }
    else if (!strcmp(k, "long")) Data = generate_other(content_long, 100000, E[0]);
    else if (!strcmp(k, "num")) Data = generate_other(content_values, 100000, E[0]);
    else if (!strcmp(k, "small")) Data = generate_other(content_small, 100000, E[0]);
    else Data = generate(atoi(k), E[0], E[1]);
    const size_t Count = std::max((size_t)1, 200000 / Data.size()), Step = (Data.size() + 64 + 63) / 64 * 64;
    std::vector<char> B(Count * Step);
    const double Max = argc > 2 ? atof(argv[2]) : 1; double Best = 1e9, Total = 0; uint64_t Sum = 0; unsigned Runs = 0;
    while (Total < Max) { for (size_t i = 0; i < Count; i++) memcpy(&B[i * Step], Data.data(), Data.size()); sink Sk; const auto T = std::chrono::steady_clock::now(); for (size_t i = 0; i < Count; i++) Library.Read({ &B[i * Step], Data.size() }, Sk); const double D = std::chrono::duration<double>(std::chrono::steady_clock::now() - T).count(); Sum = Sk.Sum; Total += D; Best = std::min(Best, D); Runs++; }
    printf("%.0f %u\n", Data.size() * Count / 1e6 / Best, (unsigned)(Sum % 1000000)); return Sum == 42;
}
