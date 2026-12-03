#include "AudioSynthEngine.h"

#include <QMediaDevices>
#include <QByteArray>
#include <cmath>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

AudioSynthEngine::AudioSynthEngine(QObject* parent)
    : QObject(parent), rng_(std::random_device{}()) {
    format_.setSampleRate(SAMPLE_RATE);
    format_.setChannelCount(1);
    format_.setSampleFormat(QAudioFormat::SampleFormat::Int16);
}

AudioSynthEngine::~AudioSynthEngine() {
    stopAllVoices();
}

double AudioSynthEngine::midiToFreq(int midi) {
    return 440.0 * std::pow(2.0, (midi - 69) / 12.0);
}

void AudioSynthEngine::playNote(int midi, double durationSec, int stringIdx, const QString& instrument) {
    double freq = midiToFreq(midi);
    std::vector<float> samples;

    if (instrument == "distorted_guitar") {
        int total = static_cast<int>(SAMPLE_RATE * (durationSec + 1.0));
        samples = karplusStrong(freq, total, stringIdx >= 3, 0.45, 0.50, true);
        const double drive = 6.5;
        const double norm = std::tanh(drive);
        int decayStart = static_cast<int>(SAMPLE_RATE * (durationSec + 0.2));
        for (int i = 0; i < total; ++i) {
            double s = std::tanh(samples[i] * drive) / norm;
            if (i > decayStart) {
                double t = static_cast<double>(i - decayStart) / (total - decayStart);
                s *= std::pow(1.0 - t, 2.0);
            }
            samples[i] = static_cast<float>(s * 0.34);
        }
    } else if (instrument == "organ") {
        int total = static_cast<int>(SAMPLE_RATE * (durationSec + 0.14));
        samples.resize(total, 0.0f);
        struct Bar { double ratio; double gain; };
        const Bar bars[] = {{0.5, 0.28}, {1.0, 0.42}, {1.5, 0.22}, {2.0, 0.30}, {3.0, 0.14}, {4.0, 0.12}};
        int att = std::max(1, static_cast<int>(SAMPLE_RATE * 0.012));
        int rel = std::max(1, static_cast<int>(SAMPLE_RATE * 0.12));
        for (int i = 0; i < total; ++i) {
            double t = static_cast<double>(i) / SAMPLE_RATE;
            double val = 0.0;
            for (const auto& b : bars) {
                val += b.gain * std::sin(2.0 * M_PI * freq * b.ratio * t);
            }
            double env = 1.0;
            if (i < att) env = static_cast<double>(i) / att;
            else if (i > total - rel) env = static_cast<double>(total - i) / rel;
            samples[i] = static_cast<float>(val * env * 0.34);
        }
    } else if (instrument == "piano") {
        int total = static_cast<int>(SAMPLE_RATE * (durationSec + 0.85));
        samples.resize(total, 0.0f);
        struct Partial { double ratio; double detuneCents; double weight; };
        const Partial partials[] = {
            {1.0, -3.0, 0.55}, {1.0, 3.0, 0.55},
            {2.0,  1.0, 0.28}, {3.0, -2.0, 0.14}, {4.0, 2.0, 0.07}
        };
        for (int i = 0; i < total; ++i) {
            double t = static_cast<double>(i) / SAMPLE_RATE;
            double val = 0.0;
            for (const auto& p : partials) {
                double f = freq * p.ratio * std::pow(2.0, p.detuneCents / 1200.0);
                val += p.weight * std::sin(2.0 * M_PI * f * t);
            }
            double env = (t < 0.008) ? (t / 0.008) : std::exp(-(t - 0.008) * 3.8);
            samples[i] = static_cast<float>(val * env * 0.42);
        }
    } else if (instrument == "violin") {
        int total = static_cast<int>(SAMPLE_RATE * (durationSec + 0.22));
        samples.resize(total, 0.0f);
        double attTime = std::min(0.09, durationSec * 0.35);
        for (int i = 0; i < total; ++i) {
            double t = static_cast<double>(i) / SAMPLE_RATE;
            double vibDepth = (t > attTime) ? std::min(1.0, (t - attTime) / 0.12) * 0.005 : 0.0;
            double fInst = freq * (1.0 + vibDepth * std::sin(2.0 * M_PI * 5.5 * t));
            double phase = std::fmod(fInst * t, 1.0);
            double saw = 2.0 * phase - 1.0;
            double env = 1.0;
            if (t < attTime) env = t / std::max(0.001, attTime);
            else if (t > durationSec) env = std::max(0.0, 1.0 - (t - durationSec) / 0.22);
            samples[i] = static_cast<float>(saw * env * 0.22);
        }
    } else {
        int total = static_cast<int>(SAMPLE_RATE * (durationSec + 0.95));
        samples = karplusStrong(freq, total, stringIdx >= 3, 1.0, -1.0, false);
        int decayStart = static_cast<int>(SAMPLE_RATE * (durationSec + 0.35));
        for (int i = 0; i < total; ++i) {
            double env = 1.0;
            if (i > decayStart) {
                double t = static_cast<double>(i - decayStart) / (total - decayStart);
                env = std::pow(1.0 - t, 2.0);
            }
            samples[i] = static_cast<float>(samples[i] * env * 0.62);
        }
    }

    playPcm(samples);
}

void AudioSynthEngine::playMetronomeBell(double volume) {
    if (volume <= 0.0) return;
    const double baseFreq = 1568.0;
    const double decayTime = 0.55;
    int total = static_cast<int>(SAMPLE_RATE * (decayTime + 0.02));
    std::vector<float> samples(total, 0.0f);

    struct Partial { double ratio; double amp; double decayMult; };
    const Partial partials[] = {
        {1.0,  0.65, 1.00},
        {2.0,  0.48, 0.78},
        {2.42, 0.42, 0.60},
        {3.01, 0.30, 0.45},
        {4.18, 0.25, 0.32}
    };

    for (int i = 0; i < total; ++i) {
        double t = static_cast<double>(i) / SAMPLE_RATE;
        double sum = 0.0;
        for (const auto& p : partials) {
            double pEnd = decayTime * p.decayMult;
            if (t < pEnd) {
                double env = (t < 0.002) ? (t / 0.002) : std::exp(-6.5 * (t / pEnd));
                sum += p.amp * env * std::sin(2.0 * M_PI * baseFreq * p.ratio * t);
            }
        }
        samples[i] = static_cast<float>(sum * 0.75 * volume);
    }

    playPcm(samples);
}

void AudioSynthEngine::stopAllVoices() {
    for (auto& v : voices_) {
        if (v.sink) {
            v.sink->disconnect();
            v.sink->stop();
            delete v.sink;
            v.sink = nullptr;
        }
        if (v.buffer) {
            v.buffer->close();
            delete v.buffer;
            v.buffer = nullptr;
        }
    }
    voices_.clear();
}

void AudioSynthEngine::cleanupVoices() {
    auto it = voices_.begin();
    while (it != voices_.end()) {
        if (!it->sink || it->sink->state() != QAudio::ActiveState) {
            if (it->sink) {
                it->sink->disconnect();
                it->sink->stop();
                delete it->sink;
            }
            if (it->buffer) {
                it->buffer->close();
                delete it->buffer;
            }
            it = voices_.erase(it);
        } else {
            ++it;
        }
    }
}

void AudioSynthEngine::playPcm(const std::vector<float>& samples) {
    cleanupVoices();

    QByteArray raw;
    raw.resize(static_cast<qsizetype>(samples.size() * sizeof(int16_t)));
    auto* dst = reinterpret_cast<int16_t*>(raw.data());

    for (size_t i = 0; i < samples.size(); ++i) {
        float clamped = std::clamp(samples[i], -1.0f, 1.0f);
        dst[i] = static_cast<int16_t>(clamped * 32767.0f);
    }

    auto* buf = new QBuffer();
    buf->setData(raw);
    buf->open(QIODevice::ReadOnly);

    auto* sink = new QAudioSink(QMediaDevices::defaultAudioOutput(), format_);
    sink->start(buf);
    voices_.push_back({sink, buf});
}

std::vector<float> AudioSynthEngine::karplusStrong(double freq, int totalSamples, bool isWound,
                                                   double dampingScale, double brightnessOverride,
                                                   bool hasBrightnessOverride) {
    int delayLen = std::max(2, static_cast<int>(std::round(SAMPLE_RATE / freq)));
    int pickCombOffset = std::max(1, static_cast<int>(delayLen * 0.18));

    std::uniform_real_distribution<double> dist(-1.0, 1.0);
    std::vector<double> rawNoise(delayLen);
    for (int i = 0; i < delayLen; ++i) {
        rawNoise[i] = dist(rng_);
    }

    std::vector<double> delayLine(delayLen);
    for (int i = 0; i < delayLen; ++i) {
        double comb = (i >= pickCombOffset) ? rawNoise[i - pickCombOffset] : 0.0;
        delayLine[i] = rawNoise[i] - 0.65 * comb;
    }

    double baseDamping = isWound ? 0.994 : 0.996;
    double damping = std::min(0.9992, 1.0 - (1.0 - baseDamping) * dampingScale);
    double brightness = hasBrightnessOverride ? brightnessOverride : (isWound ? 0.42 : 0.50);

    std::vector<float> output(totalSamples);
    int ptr = 0;
    double prevSample = 0.0;

    for (int i = 0; i < totalSamples; ++i) {
        double current = delayLine[ptr];
        output[i] = static_cast<float>(current);

        double filtered = damping * (brightness * current + (1.0 - brightness) * prevSample);
        prevSample = current;
        delayLine[ptr] = filtered;

        ptr++;
        if (ptr >= delayLen) ptr = 0;
    }

    return output;
}
