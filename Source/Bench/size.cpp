/* Program using only one library, or none, for the measure of its size */
#include FORMAT

int main(int argc, char* argv[])
{
    std::string Data(argv[argc - 1]);
    const size_t Size = Data.size();
    Data.append(64, '\0');
    sink Sink;
    Sink.Check = argc > 2;
    Sink.add('0', argv[0]);
    Sink.number(argc);
#if LIBRARY >= 0
    Libraries[0]->Read({ Data.data(), Size }, Sink);
#endif
    return (int)Sink.Sum + (int)Sink.Hash;
}
