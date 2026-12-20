#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include <iostream>
#include <fstream>
#include <string>
#include <map>
#include <vector>

std::vector<float> recBuffer;
std::map<std::string, double> frequencies;
std::map<std::string, int> durations;

bool appendToBuffer(std::vector<float> &buffer, std::string note, int duration)
{
    std::cout << note << " " << duration << "\n";
    return true;
}

int main(int argc, char* argv[])
{
    /// read key frequencies and durations
    std::ifstream freqIn ("frequencies.txt");
    std::ifstream durIn ("durations.txt");

    std::string key;
    while (freqIn >> key)
    {
        freqIn >> frequencies[key];
    }
    while (durIn >> key)
    {
        durIn >> durations[key];
    }

    const size_t sampleRate = 48000;
    if (argc == 1 || (argc - 2) % 2 == 1)
    {
        std::cerr << "use: ./notes [flags] [arguments] <string notes>\n";
        return -1;
    }
    for (int i = 0; i < (argc - 2) / 2; i++)
    {
        std::cout << "read an argument: " << argv[1 + i] << " " << argv[2 + i] << "\n";
    }
    std::string userString = argv[argc - 1];
    std::string note = "";
    bool passedNote = false;
    std::string durationString = "";

    for (size_t i = 0; i < userString.size(); i++)
    {
        if (userString[i] == ' ' && durationString != "" && passedNote)
        {
            appendToBuffer(recBuffer, note, durations[durationString]);
            passedNote = false;
            note = "";
            durationString = "";
        }
        else if (passedNote)
            durationString.push_back(userString[i]);
        else if (userString[i] == ':')
            passedNote = true;
        else
            note.push_back(userString[i]);
    }
    if (durationString != "" && passedNote)
        appendToBuffer(recBuffer, note, durations[durationString]);
    return 0;
}
