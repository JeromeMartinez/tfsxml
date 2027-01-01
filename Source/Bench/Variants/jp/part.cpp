/* Lecture partielle : part MODE TOURS fichiers... ; MODE 0 : tout lire, 1 : ne pas lire les valeurs simples (les noms seulement), 2 : lire 1 valeur sur 4 (selon la longueur du nom), 3 : ne pas entrer au-dela du 2e niveau */
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#ifdef JSON
#include "tfsjson/tfsjson.h"
static uint64_t Sum;
template<int MODE> static void level(tfsjson_parser* p, int depth) {
    tfsjson_string n, v;
    while (!tfsjson_next(p, &n)) {
        const unsigned t = tfsjson_type(&n);
        Sum += n.len;
        if (t == TFSJSON_OBJECT || t == TFSJSON_ARRAY) {
            if ((MODE != 3 || depth < 2) && !tfsjson_enter(p)) level<MODE>(p, depth + 1);
        }
        else if (MODE == 0 || MODE == 3 || (MODE == 2 && !(n.len & 3))) {
            if (!tfsjson_value(p, &v)) Sum += v.len;
        }
    }
}
template<int MODE> static void read(const std::string& s) { tfsjson_parser p; if (tfsjson_init(&p, s.data(), (unsigned)s.size(), 0)) return; tfsjson_finish(&p); level<MODE>(&p, 0); }
#else
#include "tfsxml/tfsxml.h"
static uint64_t Sum;
template<int MODE> static void level(tfsxml_parser* p, int depth) {
    tfsxml_string n, v, w;
    while (!tfsxml_next(p, &n)) {
        Sum += n.len;
        if (MODE == 0) { while (!tfsxml_attr(p, &v, &w)) Sum += w.len; }
        if (tfsxml_type(&n) != TFSXML_ELEMENT) continue;
        if (MODE == 3 && depth >= 2) continue;
        if (!tfsxml_enter(p)) { level<MODE>(p, depth + 1); }
    }
}
template<int MODE> static void read(const std::string& s) { tfsxml_parser p; if (tfsxml_init(&p, s.data(), (unsigned)s.size(), 0)) return; tfsxml_finish(&p); level<MODE>(&p, 0); }
#endif
int main(int argc, char** argv)
{
    std::vector<std::string> D; for (int i = 3; i < argc; i++) { std::ifstream F(argv[i], std::ios::binary); std::stringstream T; T << F.rdbuf(); D.push_back(T.str()); }
    std::vector<double> Best(D.size(), 1e9); const int Mode = atoi(argv[1]);
    for (int r = atoi(argv[2]); r; r--) for (size_t i = 0; i < D.size(); i++) { const auto T0 = std::chrono::steady_clock::now(); Mode == 0 ? read<0>(D[i]) : Mode == 1 ? read<1>(D[i]) : Mode == 2 ? read<2>(D[i]) : read<3>(D[i]); Best[i] = std::min(Best[i], std::chrono::duration<double>(std::chrono::steady_clock::now() - T0).count()); }
    for (size_t i = 0; i < D.size(); i++) { const char* n = strrchr(argv[i + 3], '/'); printf("%s %.0f\n", n ? n + 1 : argv[i + 3], D[i].size() / 1e6 / Best[i]); } return Sum == 42;
}
