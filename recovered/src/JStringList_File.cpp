#include "recovered_map.hpp"

#include <cstdio>

int GetStringListFromFile(JStringList& list, const JString& file) {
    FILE* stream = std::fopen(file.c_str(), "r");
    if (stream == nullptr) return 0;

    list.Empty();
    char lineBuffer[1000];
    JString line;
    while (std::fgets(lineBuffer, static_cast<int>(sizeof(lineBuffer)), stream) != nullptr) {
        line = JString(lineBuffer);
        const unsigned int length = line.Length();
        if (length != 0 && line.c_str()[length - 1] == '\n') {
            line.ReplaceChar('\r', ' ');
            line.ReplaceChar('\n', ' ');
            list.Append(line);
            line = JString("");
        }
    }

    if (line.Length() != 0) list.Append(line);
    std::fclose(stream);
    return 1;
}

int PutStringListToFile(const JStringList& list, const JString& file) {
    FILE* stream = std::fopen(file.c_str(), "w");
    if (stream == nullptr) return 0;

    for (DWORD index = 0; index < list.Count(); ++index)
        std::fprintf(stream, "%s\n", list.GetString(index).c_str());

    std::fclose(stream);
    return 1;
}

// These stubs in the supplied EXE always return zero and leave the list/file
// untouched; the binary persistence format was never implemented there.
int GetStringListFromBinaryFile(JStringList&, const JString&) { return 0; }
int PutStringListToBinaryFile(const JStringList&, const JString&) { return 0; }
