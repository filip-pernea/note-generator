#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include <iostream>
#include <fstream>
#include <string>
#include <cmath>
#include <algorithm>
#include <map>
#include <vector>
#include <sstream>

constexpr double PI = 3.14159265358979323846;

std::vector<float> recBuffer;
std::map<std::string, double> frequencies;
std::map<std::string, int> durations;

/// ADSR related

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

/// wave related

double sineWave(double timePoint, double frequency)
{
    return std::sin(2.0 * PI * timePoint * frequency);
}

double squareWave(double timePoint, double frequency)
{
    if (std::fmod(timePoint * frequency, 1.0) < 0.5)
        return 1.0;
    else
        return -1.0;
}

double triangleWave(double timePoint, double frequency)
{
    return 4.0 * std::abs(std::fmod(timePoint * frequency + 0.25, 1.0) - 0.5) - 1.0;
}

double sawtoothWave(double timePoint, double frequency)
{
    return 2.0 * std::fmod(timePoint * frequency + 0.5, 1.0) - 1.0;
}

double getWave(double timePoint, double frequency, std::string waveType)
{
    if (waveType == "sine")
        return sineWave(timePoint, frequency);
    if (waveType == "square")
        return squareWave(timePoint, frequency);
    if (waveType == "triangle")
        return triangleWave(timePoint, frequency);
    if (waveType == "sawtooth")
        return sawtoothWave(timePoint, frequency);
    return 0;
}

bool appendToBuffer(std::vector<float> &buffer, std::string input, int duration, ADSR adsr, std::string waveType, size_t sampleRate = 48000, double bpm = 120.0)
{
    double noteDuration = (((60.0 / bpm) * 4.0) / duration);
    std::string note = "";
    std::vector<float> out(noteDuration * sampleRate, 0);

    /// note parser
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
            double amplitude = getWave(timePoint, frequencies[note], waveType);
            double envelope = getEnvelope(timePoint, noteDuration, adsr);
            float fAmplitude = static_cast<float>(0.3 * amplitude * envelope);
            out[i] += fAmplitude;
        }
        note = "";
    }
    for (size_t i = 0; i < out.size(); i++)
    {
        double timePoint = static_cast<double>(i) / sampleRate;
        double amplitude = getWave(timePoint, frequencies[note], waveType);
        double envelope = getEnvelope(timePoint, noteDuration, adsr);
        float fAmplitude = static_cast<float>(0.3 * amplitude * envelope);
        out[i] += fAmplitude;
    }

    /// append to record buffer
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

    /// project variables
    const size_t sampleRate = 48000;
    double bpm = 120.0;
    ADSR adsr;
    std::string waveType = "sine";
    std::vector<std::string> waveTypes = {"sine", "sawtooth", "square", "triangle"};
    std::string outputFile = "output.wav";
    std::string inputFile = "";
    bool useInput = false;

    /// argument parser
    for (int i = 1; i + 1 < argc; i+= 2)
    {
        std::cout << i << ": " << argv[i] << ", " << i + 1 << ": " << argv[i + 1] << "\n";
        try
        {
            std::string key = argv[i];
            std::string value = argv[i + 1];
            if (key == "-b" || key == "--bpm")
                bpm = std::stod(value);
            else if (key == "-a" || key == "--attack")
                adsr.attack = std::stod(value);
            else if (key == "-d" || key == "--decay")
                adsr.decay = std::stod(value);
            else if (key == "-s" || key == "--sustain")
                adsr.sustain = std::stod(value);
            else if (key == "-r" || key == "--release")
                adsr.release = std::stod(value);
            else if (key == "-w" || key == "--wave")
            {
                if (std::find(waveTypes.begin(), waveTypes.end(), value) != waveTypes.end())
                    waveType = value;
            }
            else if (key == "-o" || key == "--out" || key == "--output")
                outputFile = value;
            else if (key == "-i" || key == "--in" || key == "--input")
            {
                inputFile = value;
                useInput = true;
            }
        }
        catch (const std::exception&)
        {
            std::cerr << "invalid flag: \"" << argv[i] << " " << argv[i + 1] << "\"\n";
            return -1;
        }
    }

    /// note variables
    std::string userString;
    std::string note = "";
    bool passedNote = false;
    std::string durationString = "";

    /// detect input mode
    if (!useInput)
        userString = argv[argc - 1];
    else
    {
        std::ifstream inputIn (inputFile);
        if (!inputIn.is_open())
        {
            std::cerr << "error opening file: \"" << inputFile << "\"\n";
            return -1;
        }

        std::stringstream inStream;
        inStream << inputIn.rdbuf();
        userString = inStream.str();
    }

    /// note parser
    for (size_t i = 0; i < userString.size(); i++)
    {
        if ((userString[i] == ' ' || userString[i] == '\n') && durationString != "" && passedNote)
        {
            appendToBuffer(recBuffer, note, durations[durationString], adsr, waveType, sampleRate, bpm);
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
        appendToBuffer(recBuffer, note, durations[durationString], adsr, waveType, sampleRate, bpm);

    /// create output file
    ma_encoder_config config = ma_encoder_config_init(ma_encoding_format_wav, ma_format_f32, 2, sampleRate);

    if (outputFile.size() < 4 || outputFile.substr(outputFile.size() - 4) != ".wav")
        outputFile += ".wav";

    ma_encoder encoder;
    if (ma_encoder_init_file(outputFile.c_str(), &config, &encoder))
    {
        std::cerr << "failed to create file: \""<< outputFile << "\"\n";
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
