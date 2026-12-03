#ifndef SCOREDOCUMENT_H
#define SCOREDOCUMENT_H

#include <QString>
#include <algorithm>
#include <vector>

struct ScoreNote {
    double startSec = 0.0;
    double durationSec = 0.25;
    int midi = 60;
    int stringIdx = -1; // 0 = High E ... 5 = Low E (-1 for standard MIDI staff)
    int fret = -1;      // 0..24 (-1 for standard MIDI staff)
    int channel = 0;
};

struct ScoreTrack {
    QString name;
    bool isPercussion = false;
    std::vector<int> tuning = {64, 59, 55, 50, 45, 40}; // High E to Low E
    std::vector<ScoreNote> notes;
};

struct ScoreDocument {
    enum class Mode {
        None,
        MidiStaff,
        GuitarProTab
    };

    Mode mode = Mode::None;
    QString filePath;
    QString title;
    double bpm = 120.0;
    double totalDurationSec = 0.0;
    int activeTrackIndex = 0;

    std::vector<ScoreTrack> tracks;
    std::vector<ScoreNote> notes; // Active track notes (kept synced with tracks[activeTrackIndex])
    std::vector<double> measureStartTimes;

    bool isValid() const {
        return mode != Mode::None && !notes.empty();
    }

    void selectTrack(int idx) {
        if (tracks.empty()) return;
        activeTrackIndex = std::clamp(idx, 0, static_cast<int>(tracks.size()) - 1);
        notes = tracks[activeTrackIndex].notes;
    }
};

class ScoreFileLoader {
public:
    static bool loadFile(const QString& filePath, ScoreDocument& outDoc, QString& outError);

private:
    static bool loadMidiFile(const QString& filePath, ScoreDocument& outDoc, QString& outError);
    static bool loadGuitarProFile(const QString& filePath, ScoreDocument& outDoc, QString& outError);
    static bool parseGpifXml(const QByteArray& xmlData, ScoreDocument& outDoc, QString& outError);
    static bool parseLegacyGpBinary(const QByteArray& data, ScoreDocument& outDoc, QString& outError);
};

#endif // SCOREDOCUMENT_H
