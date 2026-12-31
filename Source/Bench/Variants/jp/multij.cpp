/* Fichiers lus a tour de role (le processeur ne peut pas les apprendre par coeur) : multi TOURS fichiers... ; meilleure vitesse de chacun, en Mo/s */
#include "json.h"
#include <chrono>
#include <fstream>
#include <sstream>
int main(int argc, char** argv)
{
    std::vector<std::string> D; size_t Max = 0; for (int i = 2; i < argc; i++) { std::ifstream F(argv[i], std::ios::binary); std::stringstream T; T << F.rdbuf(); D.push_back(T.str()); Max = std::max(Max, D.back().size()); }
    std::vector<char> B(Max + 64); std::vector<double> Best(D.size(), 1e9); uint64_t Sum = 0;
    for (int r = atoi(argv[1]); r; r--) for (size_t i = 0; i < D.size(); i++) { sink Sk; memcpy(B.data(), D[i].data(), D[i].size()); const auto T0 = std::chrono::steady_clock::now(); lib0::Library.Read({ B.data(), D[i].size() }, Sk); Best[i] = std::min(Best[i], std::chrono::duration<double>(std::chrono::steady_clock::now() - T0).count()); Sum += Sk.Sum; }
    for (size_t i = 0; i < D.size(); i++) { const char* n = strrchr(argv[i + 2], '/'); printf("%s %.0f\n", n ? n + 1 : argv[i + 2], D[i].size() / 1e6 / Best[i]); } return Sum == 42;
}
