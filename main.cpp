#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include <iostream>
#include <fstream>
#include <string>
#include <cmath>
#include <algorithm>
#include <map>
#include <vector>

constexpr double PI = 3.14159265358979323846;

std::vector<float> recBuffer;
std::map<std::string, double> frequencies;
std::map<std::string, int> durations;

struct ADSR {
    double attack = 0.01;
    double decay = 0.15;
    double sustain = 0.4;
    double release = 0.05;
};

double getEnvelope(double timePoint, double noteDuration, ADSR env)
{
    double releaseStart = std::max(0.0, noteDuration - env.release);
    if (timePoint >= releaseStart)
    {
        double releaseProgress = (timePoint - releaseStart) / env.release;
        double initialVolume = env.sustain;
        if (releaseStart < env.attack)
            initialVolume = releaseStart / env.attack;
        else if (releaseStart < env.attack + env.decay)
            initialVolume = 1.0 - (releaseStart - env.attack) / env.decay * (1.0 - env.sustain);
        return std::max(0.0, initialVolume * (1.0 - releaseProgress));
    }
    else if (timePoint < env.attack)
        return timePoint / env.attack;
    else if (timePoint < env.attack + env.decay)
    {
        double decayProgress = (timePoint - env.attack) / env.decay;
        return 1.0 - decayProgress * (1.0 - env.sustain);
    }
    else
        return env.sustain;
}

bool appendToBuffer(std::vector<float> &buffer, std::string input, int duration, ADSR adsr, size_t sampleRate = 48000, double bpm = 120.0)
{
    /// std::cout << input << " " << duration << "\n";
    double noteDuration = (((60.0 / bpm) * 4.0) / duration);
    std::string note = "";
    std::vector<float> out(noteDuration * sampleRate, 0);
    for (size_t j = 0; j < input.size(); j++)
    {
        if (input[j] != '+')
        {
            note.push_back(input[j]);
            continue;
        }
        for (size_t i = 0; i < out.size(); i++)
        {
            double timePoint = static_cast<double>(i) / sampleRate;
            double amplitude = std::sin(2.0 * PI * frequencies[note] * timePoint);
            double envelope = getEnvelope(timePoint, noteDuration, adsr);
            float fAmplitude = static_cast<float>(0.5 * amplitude * envelope);
            out[i] += fAmplitude;
        }
        note = "";
    }
    for (size_t i = 0; i < out.size(); i++)
    {
        double timePoint = static_cast<double>(i) / sampleRate;
        double amplitude = std::sin(2.0 * PI * frequencies[note] * timePoint);
        double envelope = getEnvelope(timePoint, noteDuration, adsr);
        float fAmplitude = static_cast<float>(0.5 * amplitude * envelope);
        out[i] += fAmplitude;
    }
    for (size_t i = 0; i < out.size(); i++)
    {
        buffer.push_back(std::clamp(out[i], -1.0f, 1.0f));
        buffer.push_back(std::clamp(out[i], -1.0f, 1.0f));
    }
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
    double bpm = 120.0;
    ADSR adsr;
    if (argc == 1 || (argc - 2) % 2 == 1)
    {
        std::cerr << "use: ./notes [flags] [arguments] <string notes>\n";
        return -1;
    }
    for (int i = 1; i < argc - 1; i+= 2)
    {
        try
        {
            std::string key = argv[i];
            double value = std::stod(argv[i + 1]);
            if (key == "-bpm")
                bpm = value;
            else if (key == "-a")
                adsr.attack = value;
            else if (key == "-d")
                adsr.decay = value;
            else if (key == "-s")
                adsr.sustain = value;
            else if (key == "-r")
                adsr.release = value;
        }
        catch (const std::exception&)
        {
            std::cerr << "invalid flag: \"" << argv[i] << " " << argv[i + 1] << "\"\n";
            return -1;
        }
    }
    std::string userString = argv[argc - 1];
    std::string note = "";
    bool passedNote = false;
    std::string durationString = "";

    for (size_t i = 0; i < userString.size(); i++)
    {
        if (userString[i] == ' ' && durationString != "" && passedNote)
        {
            appendToBuffer(recBuffer, note, durations[durationString], adsr, sampleRate, bpm);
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
        appendToBuffer(recBuffer, note, durations[durationString], adsr, sampleRate, bpm);
    
        ma_encoder_config config = ma_encoder_config_init(ma_encoding_format_wav, ma_format_f32, 2, sampleRate);

        ma_encoder encoder;
        if (ma_encoder_init_file("output.wav", &config, &encoder))
        {
            std::cerr << "failed to create file: \"output.wav\"\n";
            return -1;
        }

        ma_uint64 totalFrames = recBuffer.size() / 2;
        ma_uint64 framesWritten = 0;

        ma_result res = ma_encoder_write_pcm_frames(&encoder, recBuffer.data(), totalFrames, &framesWritten);

        ma_encoder_uninit(&encoder);

        if (res != MA_SUCCESS || framesWritten != totalFrames)
        {
            std::cerr << "wrote only " << framesWritten << " frames, instead of " << totalFrames << "\n";
            return -1;
        }
    return 0;
}
