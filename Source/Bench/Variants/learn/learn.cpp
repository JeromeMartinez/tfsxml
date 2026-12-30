/* learn FORMAT CONTENU SECONDES : documents tous identiques, puis tous differents (le processeur ne peut pas apprendre les longueurs), 6 Mo en tout */
#include FORMAT
#include <chrono>
static const library& Library = *Libraries[0];
int main(int argc, char** argv)
{
    const char* k = argv[1]; const double Max = argc > 2 ? atof(argv[2]) : 0.3; const size_t Size = atoi(k) ? atoi(k) : 100000, N = 6000000 / Size;
    for (int Different = 0; Different < 2; Different++)
    {
        std::vector<std::string> D; size_t Bytes = 0;
        for (size_t i = 0; i < N; i++)
        {
            generator::seed() = 88172645463325252ULL + (Different ? i * 0x9E3779B97F4A7C15ULL : 0);
            sink E[2];
            D.push_back(!strcmp(k, "small") ? generate_other(content_small, Size, E[0]) : !strcmp(k, "num") ? generate_other(content_values, Size, E[0]) : !strcmp(k, "long") ? generate_other(content_long, Size, E[0]) : generate(Size, E[0], E[1]));
            Bytes += D.back().size();
        }
        std::vector<char> B; std::vector<size_t> P; for (size_t i = 0; i < N; i++) { P.push_back(B.size()); B.resize(B.size() + (D[i].size() + 64 + 63) / 64 * 64); }
        double Best = 1e9, Total = 0; uint64_t Sum = 0;
        while (Total < Max) { for (size_t i = 0; i < N; i++) memcpy(&B[P[i]], D[i].data(), D[i].size()); sink Sk; const auto T = std::chrono::steady_clock::now(); for (size_t i = 0; i < N; i++) Library.Read({ &B[P[i]], D[i].size() }, Sk); const double T2 = std::chrono::duration<double>(std::chrono::steady_clock::now() - T).count(); Sum += Sk.Sum; Total += T2; Best = std::min(Best, T2); }
        printf("%s%.0f", Different ? " " : "", Bytes / 1e6 / Best); if (Sum == 42) return 1;
    }
    printf("\n"); return 0;
}
