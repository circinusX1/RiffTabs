#ifndef AUDIOSYNTHENGINE_H
#define AUDIOSYNTHENGINE_H

#include <QObject>
#include <QString>
#include <QAudioFormat>
#include <QAudioSink>
#include <QBuffer>
#include <vector>
#include <random>

class AudioSynthEngine : public QObject {
    Q_OBJECT
public:
    static constexpr int SAMPLE_RATE = 44100;

    explicit AudioSynthEngine(QObject* parent = nullptr);
    ~AudioSynthEngine() override;

    static double midiToFreq(int midi);

    void playNote(int midi, double durationSec, int stringIdx, const QString& instrument);
    void playMetronomeBell(double volume);
    void stopAllVoices();

private:
    struct ActiveVoice {
        QAudioSink* sink = nullptr;
        QBuffer* buffer = nullptr;
    };

    std::vector<ActiveVoice> voices_;
    QAudioFormat format_;
    std::mt19937 rng_;

    void cleanupVoices();
    void playPcm(const std::vector<float>& samples);

    std::vector<float> karplusStrong(double freq, int totalSamples, bool isWound,
                                     double dampingScale, double brightnessOverride,
                                     bool hasBrightnessOverride);
};

#endif // AUDIOSYNTHENGINE_H
