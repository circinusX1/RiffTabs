#include "ScoreDocument.h"

#include <QFile>
#include <QFileInfo>
#include <QXmlStreamReader>
#include <QProcess>
#include <QTemporaryDir>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace {

uint32_t readBE32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

uint16_t readBE16(const uint8_t* p) {
    return (uint16_t(p[0]) << 8) | uint16_t(p[1]);
}

uint32_t readVLQ(const uint8_t* data, size_t size, size_t& pos) {
    uint32_t value = 0;
    while (pos < size) {
        uint8_t b = data[pos++];
        value = (value << 7) | (b & 0x7F);
        if ((b & 0x80) == 0) break;
    }
    return value;
}

class GpBinaryReader {
public:
    explicit GpBinaryReader(const QByteArray& data) : data_(data), pos_(0) {}

    bool atEnd() const { return pos_ >= static_cast<int>(data_.size()); }
    int pos() const { return pos_; }
    int size() const { return static_cast<int>(data_.size()); }

    void seek(int newPos) {
        pos_ = std::clamp(newPos, 0, static_cast<int>(data_.size()));
    }

    void skip(int count) {
        if (count > 0) {
            pos_ = std::min(static_cast<int>(data_.size()), pos_ + count);
        }
    }

    uint8_t readU8() {
        if (pos_ >= static_cast<int>(data_.size())) return 0;
        return static_cast<uint8_t>(data_[pos_++]);
    }

    int8_t readS8() {
        return static_cast<int8_t>(readU8());
    }

    int16_t readS16() {
        if (pos_ + 2 > static_cast<int>(data_.size())) {
            pos_ = static_cast<int>(data_.size());
            return 0;
        }
        uint16_t v = uint8_t(data_[pos_]) | (uint8_t(data_[pos_ + 1]) << 8);
        pos_ += 2;
        return static_cast<int16_t>(v);
    }

    int32_t readS32() {
        if (pos_ + 4 > static_cast<int>(data_.size())) {
            pos_ = static_cast<int>(data_.size());
            return 0;
        }
        uint32_t v = uint8_t(data_[pos_]) |
                     (uint8_t(data_[pos_ + 1]) << 8) |
                     (uint8_t(data_[pos_ + 2]) << 16) |
                     (uint8_t(data_[pos_ + 3]) << 24);
        pos_ += 4;
        return static_cast<int32_t>(v);
    }

    QString readByteSizeString(int fixedLen) {
        uint8_t len = readU8();
        int actual = std::min(static_cast<int>(len), fixedLen);
        int dataSize = static_cast<int>(data_.size());
        if (pos_ + actual > dataSize) {
            actual = std::max(0, dataSize - pos_);
        }
        QString s = QString::fromLatin1(data_.constData() + pos_, actual);
        skip(fixedLen);
        return s;
    }

    QString readIntSizeString() {
        int len = readS32();
        if (len <= 0) return {};
        int dataSize = static_cast<int>(data_.size());
        if (pos_ + len > dataSize) {
            len = std::max(0, dataSize - pos_);
        }
        QString s = QString::fromLatin1(data_.constData() + pos_, len);
        skip(len);
        return s;
    }

    QString readIntByteSizeString() {
        int blockLen = readS32();
        if (blockLen <= 0 || atEnd()) return {};
        uint8_t strLen = readU8();
        int payload = std::max(0, blockLen - 1);
        int actual = std::min(static_cast<int>(strLen), payload);
        int dataSize = static_cast<int>(data_.size());
        if (pos_ + actual > dataSize) {
            actual = std::max(0, dataSize - pos_);
        }
        QString s = QString::fromLatin1(data_.constData() + pos_, actual);
        skip(payload);
        return s;
    }

private:
    const QByteArray& data_;
    int pos_;
};

bool isValidMeasureTrackHeader(const QByteArray& data, int offset, int version, int& outMeasures, int& outTracks) {
    int sz = static_cast<int>(data.size());
    int postMidiBytes = (version >= 5) ? 42 : 0;
    int midiTableStart = offset - postMidiBytes - 768;

    if (midiTableStart < 31 || offset + 12 > sz) return false;

    auto readS32At = [&](int p) -> int32_t {
        uint32_t v = uint8_t(data[p]) |
                     (uint8_t(data[p + 1]) << 8) |
                     (uint8_t(data[p + 2]) << 16) |
                     (uint8_t(data[p + 3]) << 24);
        return static_cast<int32_t>(v);
    };

    int32_t measures = readS32At(offset);
    int32_t tracks = readS32At(offset + 4);
    if (measures < 1 || measures > 4000 || tracks < 1 || tracks > 64) {
        return false;
    }

    int validEntries = 0;
    for (int ch = 0; ch < 64; ch += 4) {
        int ep = midiTableStart + ch * 12;
        int32_t inst = readS32At(ep);
        uint8_t vol = uint8_t(data[ep + 4]);
        uint8_t bal = uint8_t(data[ep + 5]);
        uint8_t cho = uint8_t(data[ep + 6]);
        uint8_t rev = uint8_t(data[ep + 7]);
        uint8_t pha = uint8_t(data[ep + 8]);
        uint8_t tre = uint8_t(data[ep + 9]);
        uint8_t b1  = uint8_t(data[ep + 10]);
        uint8_t b2  = uint8_t(data[ep + 11]);

        if (inst >= 0 && inst <= 128 &&
            vol <= 16 && bal <= 16 && cho <= 16 && rev <= 16 && pha <= 16 && tre <= 16 &&
            b1 == 0 && b2 == 0) {
            ++validEntries;
        }
    }

    if (validEntries < 12) return false;

    outMeasures = static_cast<int>(measures);
    outTracks = static_cast<int>(tracks);
    return true;
}

void skipBend(GpBinaryReader& r) {
    r.readU8();
    r.readS32();
    int pointCount = r.readS32();
    if (pointCount > 0 && pointCount < 256) {
        r.skip(pointCount * 9);
    }
}

void skipChord(GpBinaryReader& r, int version) {
    if (version == 3) {
        uint8_t header = r.readU8();
        if ((header & 0x01) == 0) {
            r.readIntByteSizeString();
            int firstFret = r.readS32();
            if (firstFret != 0) r.skip(6 * 4);
        } else {
            r.skip(25);
            r.readByteSizeString(34);
            r.skip(36);
        }
    } else if (version == 4) {
        uint8_t header = r.readU8();
        if ((header & 0x01) == 0) {
            r.readIntByteSizeString();
            int firstFret = r.readS32();
            if (firstFret != 0) r.skip(6 * 4);
        } else {
            r.skip(16);
            r.readByteSizeString(21);
            r.skip(4);
            r.readS32();
            r.skip(7 * 4);
            r.skip(32);
        }
    } else {
        r.skip(17);
        r.readByteSizeString(21);
        r.skip(4);
        r.readS32();
        r.skip(7 * 4);
        r.skip(32);
    }
}

void skipBeatEffects(GpBinaryReader& r, int version) {
    uint8_t flags1 = r.readU8();
    uint8_t flags2 = (version >= 4) ? r.readU8() : 0;

    if (flags1 & 0x20) {
        uint8_t effect = r.readU8();
        if (version == 3) {
            r.readS32();
            if (effect == 0) r.readS32();
        }
    }
    if (flags2 & 0x04) {
        skipBend(r);
    }
    if (flags1 & 0x40) {
        r.readU8();
        r.readU8();
    }
    if (flags2 & 0x02) {
        r.readU8();
    }
}

void skipMixTableChange(GpBinaryReader& r, int version) {
    r.readS8();
    if (version >= 5) {
        r.skip(16);
    }
    int8_t volume = r.readS8();
    int8_t balance = r.readS8();
    int8_t chorus = r.readS8();
    int8_t reverb = r.readS8();
    int8_t phaser = r.readS8();
    int8_t tremolo = r.readS8();
    if (version >= 5) {
        r.readIntByteSizeString();
    }
    int32_t tempo = r.readS32();

    if (volume >= 0) r.readS8();
    if (balance >= 0) r.readS8();
    if (chorus >= 0) r.readS8();
    if (reverb >= 0) r.readS8();
    if (phaser >= 0) r.readS8();
    if (tremolo >= 0) r.readS8();
    if (tempo >= 0) {
        r.readS8();
        if (version >= 5) r.readU8();
    }

    if (version >= 4) {
        r.readU8();
    }
    if (version >= 5) {
        r.readS8();
        r.readIntByteSizeString();
        r.readIntByteSizeString();
    }
}

void skipNoteEffects(GpBinaryReader& r, int version) {
    uint8_t flags1 = r.readU8();
    uint8_t flags2 = (version >= 4) ? r.readU8() : 0;

    if (flags1 & 0x01) {
        skipBend(r);
    }
    if (flags1 & 0x10) {
        r.skip(version >= 5 ? 5 : 4);
    }
    if (flags2 & 0x04) {
        r.readU8();
    }
    if (flags2 & 0x08) {
        r.readU8();
    }
    if (flags2 & 0x10) {
        uint8_t harmonicType = r.readU8();
        if (version >= 5) {
            if (harmonicType == 2) r.skip(3);
            else if (harmonicType == 3) r.readU8();
        }
    }
    if (flags2 & 0x20) {
        r.readU8();
        r.readU8();
    }
}

} // namespace

bool ScoreFileLoader::loadFile(const QString& filePath, ScoreDocument& outDoc, QString& outError) {
    outDoc = ScoreDocument{};
    outDoc.filePath = filePath;
    outDoc.title = QFileInfo(filePath).fileName();

    QString ext = QFileInfo(filePath).suffix().toLower();
    if (ext == "mid" || ext == "midi") {
        return loadMidiFile(filePath, outDoc, outError);
    }
    if (ext == "gp" || ext == "gp3" || ext == "gp4" || ext == "gp5" || ext == "gpx") {
        return loadGuitarProFile(filePath, outDoc, outError);
    }

    outError = "Unsupported file extension: ." + ext;
    return false;
}

bool ScoreFileLoader::loadMidiFile(const QString& filePath, ScoreDocument& outDoc, QString& outError) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        outError = "Cannot open MIDI file: " + f.errorString();
        return false;
    }
    QByteArray raw = f.readAll();
    f.close();

    const auto* data = reinterpret_cast<const uint8_t*>(raw.constData());
    const size_t size = static_cast<size_t>(raw.size());

    if (size < 14 || std::memcmp(data, "MThd", 4) != 0) {
        outError = "Invalid MIDI header (missing MThd).";
        return false;
    }

    uint32_t headerLen = readBE32(data + 4);
    uint16_t numTracks = readBE16(data + 10);
    uint16_t division = readBE16(data + 12);
    if (division & 0x8000) {
        outError = "SMPTE timecode MIDI files are not supported.";
        return false;
    }
    double ticksPerQuarter = static_cast<double>(std::max(static_cast<uint16_t>(1), division));

    struct RawMidiEvent {
        uint64_t tick = 0;
        uint8_t status = 0;
        uint8_t data1 = 0;
        uint8_t data2 = 0;
        uint32_t tempoUs = 0;
    };

    std::vector<RawMidiEvent> events;
    std::map<int, QString> channelNames;
    size_t pos = static_cast<size_t>(8) + static_cast<size_t>(headerLen);

    for (uint16_t t = 0; t < numTracks && pos + 8 <= size; ++t) {
        if (std::memcmp(data + pos, "MTrk", 4) != 0) break;
        uint32_t trackLen = readBE32(data + pos + 4);
        pos += 8;
        size_t trackEnd = std::min(size, pos + static_cast<size_t>(trackLen));

        uint64_t absTick = 0;
        uint8_t runningStatus = 0;
        QString currentTrackName;
        int trackChannel = -1;

        while (pos < trackEnd) {
            uint32_t delta = readVLQ(data, trackEnd, pos);
            absTick += delta;
            if (pos >= trackEnd) break;

            uint8_t statusByte = data[pos];
            if (statusByte & 0x80) {
                pos++;
                if (statusByte < 0xF0) runningStatus = statusByte;
            } else {
                statusByte = runningStatus;
            }

            if (statusByte == 0xFF) {
                if (pos >= trackEnd) break;
                uint8_t metaType = data[pos++];
                uint32_t len = readVLQ(data, trackEnd, pos);
                if (metaType == 0x03 && pos + len <= trackEnd) {
                    currentTrackName = QString::fromLatin1(reinterpret_cast<const char*>(data + pos), static_cast<int>(len)).trimmed();
                } else if (metaType == 0x51 && len == 3 && pos + 3 <= trackEnd) {
                    uint32_t usPerQuarter = (uint32_t(data[pos]) << 16) |
                                            (uint32_t(data[pos + 1]) << 8) |
                                            uint32_t(data[pos + 2]);
                    events.push_back({absTick, 0xFF, 0x51, 0, usPerQuarter});
                }
                pos = std::min(trackEnd, pos + static_cast<size_t>(len));
            } else if (statusByte == 0xF0 || statusByte == 0xF7) {
                uint32_t len = readVLQ(data, trackEnd, pos);
                pos = std::min(trackEnd, pos + static_cast<size_t>(len));
            } else {
                uint8_t cmd = statusByte & 0xF0;
                uint8_t ch = statusByte & 0x0F;
                if (trackChannel < 0 && ch != 9) trackChannel = ch;
                uint8_t d1 = (pos < trackEnd) ? data[pos++] : 0;
                uint8_t d2 = (cmd != 0xC0 && cmd != 0xD0 && pos < trackEnd) ? data[pos++] : 0;
                events.push_back({absTick, statusByte, d1, d2, 0});
            }
        }
        if (trackChannel >= 0 && !currentTrackName.isEmpty() && !channelNames.count(trackChannel)) {
            channelNames[trackChannel] = currentTrackName;
        }
        pos = trackEnd;
    }

    std::stable_sort(events.begin(), events.end(), [](const RawMidiEvent& a, const RawMidiEvent& b) {
        return a.tick < b.tick;
    });

    double currentTempoUs = 500000.0;
    outDoc.bpm = 120.0;
    bool firstTempoCaptured = false;

    uint64_t lastTick = 0;
    double currentSec = 0.0;
    std::map<int, std::vector<double>> activeNotes;
    std::map<int, std::vector<ScoreNote>> notesByChannel;
    double maxEnd = 0.0;

    for (const auto& ev : events) {
        if (ev.tick > lastTick) {
            currentSec += (double(ev.tick - lastTick) / ticksPerQuarter) * (currentTempoUs / 1000000.0);
            lastTick = ev.tick;
        }

        if (ev.status == 0xFF && ev.data1 == 0x51 && ev.tempoUs > 0) {
            currentTempoUs = static_cast<double>(ev.tempoUs);
            if (!firstTempoCaptured) {
                outDoc.bpm = 60000000.0 / currentTempoUs;
                firstTempoCaptured = true;
            }
            continue;
        }

        uint8_t cmd = ev.status & 0xF0;
        uint8_t ch = ev.status & 0x0F;
        if (ch == 9) continue;

        int key = (int(ch) << 8) | int(ev.data1);
        if (cmd == 0x90 && ev.data2 > 0) {
            activeNotes[key].push_back(currentSec);
        } else if (cmd == 0x80 || (cmd == 0x90 && ev.data2 == 0)) {
            auto it = activeNotes.find(key);
            if (it != activeNotes.end() && !it->second.empty()) {
                double startT = it->second.front();
                it->second.erase(it->second.begin());
                ScoreNote note;
                note.startSec = startT;
                note.durationSec = std::max(0.06, currentSec - startT);
                note.midi = ev.data1;
                note.channel = ch;
                notesByChannel[ch].push_back(note);
                maxEnd = std::max(maxEnd, note.startSec + note.durationSec);
            }
        }
    }

    for (auto& [ch, chNotes] : notesByChannel) {
        if (chNotes.empty()) continue;
        std::sort(chNotes.begin(), chNotes.end(), [](const ScoreNote& a, const ScoreNote& b) {
            if (std::abs(a.startSec - b.startSec) > 1e-4) return a.startSec < b.startSec;
            return a.midi < b.midi;
        });

        ScoreTrack tr;
        tr.name = (channelNames.count(ch) && !channelNames[ch].isEmpty())
                  ? QString("Ch %1: %2").arg(ch + 1).arg(channelNames[ch])
                  : QString("MIDI Channel %1").arg(ch + 1);
        tr.notes = std::move(chNotes);
        outDoc.tracks.push_back(std::move(tr));
    }

    if (outDoc.tracks.empty()) {
        outError = "No playable melodic MIDI notes found in file.";
        return false;
    }

    outDoc.totalDurationSec = maxEnd;
    outDoc.mode = ScoreDocument::Mode::MidiStaff;
    outDoc.selectTrack(0);

    double barSec = (60.0 / outDoc.bpm) * 4.0;
    for (double t = 0.0; t <= maxEnd + 0.01; t += barSec) {
        outDoc.measureStartTimes.push_back(t);
    }
    return true;
}

bool ScoreFileLoader::loadGuitarProFile(const QString& filePath, ScoreDocument& outDoc, QString& outError) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        outError = "Cannot open Guitar Pro file: " + f.errorString();
        return false;
    }
    QByteArray raw = f.readAll();
    f.close();

    if (raw.size() >= 4 && raw[0] == 'P' && raw[1] == 'K') {
        QTemporaryDir tempDir;
        if (tempDir.isValid()) {
            QProcess proc;
            proc.setWorkingDirectory(tempDir.path());
            proc.start("unzip", {"-qq", filePath, "Content/score.gpif"});
            if (!proc.waitForFinished(3000) || proc.exitCode() != 0) {
                proc.start("python3", {"-c",
                    "import sys, zipfile; z=zipfile.ZipFile(sys.argv[1]); "
                    "open('score.gpif','wb').write(z.read('Content/score.gpif'))",
                    filePath});
                proc.waitForFinished(3000);
            }
            QString gpifPath = QFile::exists(tempDir.path() + "/Content/score.gpif")
                               ? (tempDir.path() + "/Content/score.gpif")
                               : (tempDir.path() + "/score.gpif");
            QFile gpifFile(gpifPath);
            if (gpifFile.open(QIODevice::ReadOnly)) {
                QByteArray xml = gpifFile.readAll();
                gpifFile.close();
                return parseGpifXml(xml, outDoc, outError);
            }
        }
        outError = "Could not extract Content/score.gpif from .gp archive.";
        return false;
    }

    if (raw.size() >= 31 && raw.left(31).contains("FICHIER GUITAR PRO")) {
        return parseLegacyGpBinary(raw, outDoc, outError);
    }

    outError = "Unrecognized Guitar Pro format (supports .gp3, .gp4, .gp5, and GP7/GP8 .gp).";
    return false;
}

bool ScoreFileLoader::parseGpifXml(const QByteArray& xmlData, ScoreDocument& outDoc, QString& outError) {
    struct NoteInfo { int stringIdx = 0; int fret = 0; };
    struct BeatInfo { QString rhythmId; std::vector<QString> noteIds; };
    struct VoiceInfo { std::vector<QString> beatIds; };
    struct BarInfo { std::vector<QString> voiceIds; };

    std::map<QString, NoteInfo> notesMap;
    std::map<QString, double> rhythmBeatsMap;
    std::map<QString, BeatInfo> beatsMap;
    std::map<QString, VoiceInfo> voicesMap;
    std::map<QString, BarInfo> barsMap;
    std::vector<std::vector<QString>> masterBarTrackBars;
    std::vector<QString> trackNames;
    double tempoBpm = 120.0;

    QXmlStreamReader xml(xmlData);
    while (!xml.atEnd() && !xml.hasError()) {
        xml.readNext();
        if (!xml.isStartElement()) continue;
        QStringView name = xml.name();

        if (name == u"Tempo") {
            bool ok = false;
            double val = xml.readElementText().toDouble(&ok);
            if (ok && val > 10.0) tempoBpm = val;
        } else if (name == u"Track") {
            QString tName;
            while (!(xml.isEndElement() && xml.name() == u"Track") && !xml.atEnd()) {
                xml.readNext();
                if (xml.isStartElement() && xml.name() == u"Name" && tName.isEmpty()) {
                    tName = xml.readElementText().trimmed();
                }
            }
            trackNames.push_back(tName);
        } else if (name == u"MasterBar") {
            while (!(xml.isEndElement() && xml.name() == u"MasterBar") && !xml.atEnd()) {
                xml.readNext();
                if (xml.isStartElement() && xml.name() == u"Bars") {
                    QStringList ids = xml.readElementText().split(' ', Qt::SkipEmptyParts);
                    masterBarTrackBars.emplace_back(ids.begin(), ids.end());
                }
            }
        } else if (name == u"Bar") {
            QString id = xml.attributes().value("id").toString();
            BarInfo b;
            while (!(xml.isEndElement() && xml.name() == u"Bar") && !xml.atEnd()) {
                xml.readNext();
                if (xml.isStartElement() && xml.name() == u"Voices") {
                    for (const QString& vid : xml.readElementText().split(' ', Qt::SkipEmptyParts)) {
                        if (vid != "-1") b.voiceIds.push_back(vid);
                    }
                }
            }
            barsMap[id] = b;
        } else if (name == u"Voice") {
            QString id = xml.attributes().value("id").toString();
            VoiceInfo v;
            while (!(xml.isEndElement() && xml.name() == u"Voice") && !xml.atEnd()) {
                xml.readNext();
                if (xml.isStartElement() && xml.name() == u"Beats") {
                    for (const QString& bid : xml.readElementText().split(' ', Qt::SkipEmptyParts)) {
                        if (bid != "-1") v.beatIds.push_back(bid);
                    }
                }
            }
            voicesMap[id] = v;
        } else if (name == u"Beat") {
            QString id = xml.attributes().value("id").toString();
            BeatInfo b;
            while (!(xml.isEndElement() && xml.name() == u"Beat") && !xml.atEnd()) {
                xml.readNext();
                if (xml.isStartElement() && xml.name() == u"Rhythm") {
                    b.rhythmId = xml.attributes().value("ref").toString();
                } else if (xml.isStartElement() && xml.name() == u"Notes") {
                    for (const QString& nid : xml.readElementText().split(' ', Qt::SkipEmptyParts)) {
                        if (nid != "-1") b.noteIds.push_back(nid);
                    }
                }
            }
            beatsMap[id] = b;
        } else if (name == u"Rhythm") {
            QString id = xml.attributes().value("id").toString();
            QString noteVal = "Quarter";
            int dots = 0;
            while (!(xml.isEndElement() && xml.name() == u"Rhythm") && !xml.atEnd()) {
                xml.readNext();
                if (xml.isStartElement() && xml.name() == u"NoteValue") {
                    noteVal = xml.readElementText();
                } else if (xml.isStartElement() && xml.name() == u"AugmentationDot") {
                    dots = xml.attributes().value("count").toInt();
                }
            }
            double q = 1.0;
            if (noteVal == "Whole") q = 4.0;
            else if (noteVal == "Half") q = 2.0;
            else if (noteVal == "Quarter") q = 1.0;
            else if (noteVal == "Eighth") q = 0.5;
            else if (noteVal == "16th") q = 0.25;
            else if (noteVal == "32nd") q = 0.125;
            else if (noteVal == "64th") q = 0.0625;
            if (dots == 1) q *= 1.5;
            else if (dots == 2) q *= 1.75;
            rhythmBeatsMap[id] = q;
        } else if (name == u"Note") {
            QString id = xml.attributes().value("id").toString();
            NoteInfo ni;
            while (!(xml.isEndElement() && xml.name() == u"Note") && !xml.atEnd()) {
                xml.readNext();
                if (xml.isStartElement() && xml.name() == u"Property") {
                    QString pName = xml.attributes().value("name").toString();
                    while (!(xml.isEndElement() && xml.name() == u"Property") && !xml.atEnd()) {
                        xml.readNext();
                        if (xml.isStartElement() && (xml.name() == u"String" || xml.name() == u"Fret")) {
                            int v = xml.readElementText().toInt();
                            if (pName == "String") ni.stringIdx = v;
                            else if (pName == "Fret") ni.fret = v;
                        }
                    }
                }
            }
            notesMap[id] = ni;
        }
    }

    size_t numTracks = masterBarTrackBars.empty() ? 0 : masterBarTrackBars[0].size();
    outDoc.tracks.resize(numTracks);
    for (size_t t = 0; t < numTracks; ++t) {
        outDoc.tracks[t].name = (t < trackNames.size() && !trackNames[t].isEmpty())
                                ? trackNames[t]
                                : QString("Track %1").arg(t + 1);
    }

    static const int STD_TUNING[6] = {64, 59, 55, 50, 45, 40};
    double secPerQuarter = 60.0 / tempoBpm;
    double cursorSec = 0.0;

    for (const auto& trackBars : masterBarTrackBars) {
        if (trackBars.empty()) continue;
        outDoc.measureStartTimes.push_back(cursorSec);
        double maxVoiceDur = 0.0;

        for (size_t t = 0; t < trackBars.size() && t < outDoc.tracks.size(); ++t) {
            const auto& bar = barsMap[trackBars[t]];
            for (const QString& vid : bar.voiceIds) {
                double vCursor = cursorSec;
                for (const QString& bid : voicesMap[vid].beatIds) {
                    const auto& beat = beatsMap[bid];
                    double q = rhythmBeatsMap.count(beat.rhythmId) ? rhythmBeatsMap[beat.rhythmId] : 0.5;
                    double durSec = q * secPerQuarter;

                    for (const QString& nid : beat.noteIds) {
                        if (!notesMap.count(nid)) continue;
                        const auto& ni = notesMap[nid];
                        int sIdx = std::clamp(5 - ni.stringIdx, 0, 5);
                        ScoreNote sn;
                        sn.startSec = vCursor;
                        sn.durationSec = durSec;
                        sn.stringIdx = sIdx;
                        sn.fret = std::clamp(ni.fret, 0, 24);
                        sn.midi = STD_TUNING[sIdx] + sn.fret;
                        sn.channel = static_cast<int>(t);
                        outDoc.tracks[t].notes.push_back(sn);
                    }
                    vCursor += durSec;
                }
                if (t == 0) {
                    maxVoiceDur = std::max(maxVoiceDur, vCursor - cursorSec);
                }
            }
        }
        cursorSec += (maxVoiceDur > 0.0) ? maxVoiceDur : (4.0 * secPerQuarter);
    }

    outDoc.tracks.erase(
        std::remove_if(outDoc.tracks.begin(), outDoc.tracks.end(), [](const ScoreTrack& tr) { return tr.notes.empty(); }),
        outDoc.tracks.end()
    );

    if (outDoc.tracks.empty()) {
        outError = "No tablature notes found in Guitar Pro GPIF score.";
        return false;
    }

    outDoc.bpm = tempoBpm;
    outDoc.totalDurationSec = cursorSec;
    outDoc.mode = ScoreDocument::Mode::GuitarProTab;
    outDoc.selectTrack(0);
    return true;
}

bool ScoreFileLoader::parseLegacyGpBinary(const QByteArray& data, ScoreDocument& outDoc, QString& outError) {
    GpBinaryReader r(data);

    QString header = r.readByteSizeString(30);
    int version = 5;
    int minorVersion = 0;
    if (header.contains("v3.")) {
        version = 3;
    } else if (header.contains("v4.")) {
        version = 4;
    } else if (header.contains("v5.")) {
        version = 5;
        minorVersion = header.contains("v5.00") ? 0 : 10;
    }

    int infoCount = (version >= 5) ? 9 : 8;
    for (int i = 0; i < infoCount; ++i) {
        QString s = r.readIntByteSizeString();
        if (i == 0 && !s.trimmed().isEmpty()) {
            outDoc.title = s.trimmed();
        }
    }

    int noticeCount = r.readS32();
    if (noticeCount >= 0 && noticeCount < 500) {
        for (int i = 0; i < noticeCount && !r.atEnd(); ++i) {
            r.readIntByteSizeString();
        }
    }

    if (version <= 4) {
        r.readU8();
    }

    if (version >= 4) {
        r.readS32();
        for (int i = 0; i < 5; ++i) {
            r.readS32();
            r.readIntSizeString();
        }
    }

    if (version >= 5) {
        if (minorVersion >= 10) {
            r.skip(19);
        }
        r.skip(32);
        for (int i = 0; i < 11; ++i) {
            r.readIntByteSizeString();
        }
    }

    int tempo = r.readS32();
    if (tempo <= 10 || tempo > 400) tempo = 120;
    outDoc.bpm = static_cast<double>(tempo);

    if (version >= 5) r.readU8();
    r.readS32();
    if (version >= 4) r.readU8();

    r.skip(64 * 12);
    if (version >= 5) {
        r.skip(42);
    }

    int expectedOffset = r.pos();
    int measureCount = 0;
    int trackCount = 0;

    if (!isValidMeasureTrackHeader(data, expectedOffset, version, measureCount, trackCount)) {
        bool recovered = false;
        int searchLimit = std::min(static_cast<int>(data.size()) - 12, 131072);
        for (int cand = 800; cand < searchLimit; ++cand) {
            if (isValidMeasureTrackHeader(data, cand, version, measureCount, trackCount)) {
                int tempoPos = cand - (version >= 5 ? 42 : 0) - 768 - (version >= 5 ? 10 : (version == 4 ? 9 : 8));
                if (tempoPos > 31) {
                    uint32_t tVal = uint8_t(data[tempoPos]) | (uint8_t(data[tempoPos + 1]) << 8) |
                                    (uint8_t(data[tempoPos + 2]) << 16) | (uint8_t(data[tempoPos + 3]) << 24);
                    if (tVal >= 20 && tVal <= 400) outDoc.bpm = static_cast<double>(static_cast<int32_t>(tVal));
                }
                r.seek(cand + 8);
                recovered = true;
                break;
            }
        }
        if (!recovered) {
            outError = QString("Invalid measure/track header (measures=%1, tracks=%2) at offset %3.")
                           .arg(measureCount).arg(trackCount).arg(expectedOffset);
            return false;
        }
    } else {
        measureCount = r.readS32();
        trackCount = r.readS32();
    }

    std::vector<int> numeratorPerMeasure(measureCount, 4);
    std::vector<int> denominatorPerMeasure(measureCount, 4);
    int curNum = 4;
    int curDen = 4;

    for (int m = 0; m < measureCount && !r.atEnd(); ++m) {
        if (version >= 5 && m > 0) {
            r.readU8();
        }
        uint8_t flags = r.readU8();
        if (flags & 0x01) curNum = r.readU8();
        if (flags & 0x02) curDen = r.readU8();
        if (flags & 0x08) r.readU8();
        if (flags & 0x10) r.readU8();
        if (flags & 0x20) {
            r.readIntByteSizeString();
            r.skip(4);
        }
        if (flags & 0x40) {
            r.readS8();
            r.readS8();
        }
        if (version >= 5) {
            if (flags & 0x03) r.skip(4);
            if ((flags & 0x10) == 0) r.readU8();
            r.readU8();
        }
        numeratorPerMeasure[m] = std::max(1, curNum);
        denominatorPerMeasure[m] = std::max(1, curDen);
    }

    outDoc.tracks.resize(trackCount);
    for (int t = 0; t < trackCount && !r.atEnd(); ++t) {
        if (version >= 5 && t == 0) {
            r.readU8();
        }
        uint8_t tFlags = r.readU8();
        outDoc.tracks[t].isPercussion = (tFlags & 0x01) != 0;

        QString tName = r.readByteSizeString(40).trimmed();
        outDoc.tracks[t].name = tName.isEmpty() ? QString("Track %1").arg(t + 1) : tName;

        r.readS32(); // string count
        for (int s = 0; s < 7; ++s) {
            int tuning = r.readS32();
            if (s < 6) outDoc.tracks[t].tuning[s] = tuning;
        }
        r.skip(12);
        r.readS32();
        r.readS32();
        r.skip(4);

        if (version >= 5) {
            r.skip(45);
            if (minorVersion >= 10) {
                r.skip(4);
                r.readIntByteSizeString();
                r.readIntByteSizeString();
            }
        }
    }

    if (version >= 5) {
        r.readU8();
    }

    int primaryTrack = 0;
    for (int t = 0; t < trackCount; ++t) {
        if (!outDoc.tracks[t].isPercussion) {
            primaryTrack = t;
            break;
        }
    }

    double secPerQuarter = 60.0 / outDoc.bpm;
    double cursorSec = 0.0;

    for (int m = 0; m < measureCount && !r.atEnd(); ++m) {
        outDoc.measureStartTimes.push_back(cursorSec);
        double nominalMeasureSec = numeratorPerMeasure[m] * (4.0 / denominatorPerMeasure[m]) * secPerQuarter;
        double primaryTrackDur = 0.0;

        for (int t = 0; t < trackCount && !r.atEnd(); ++t) {
            int voiceCount = (version >= 5) ? 2 : 1;

            for (int v = 0; v < voiceCount && !r.atEnd(); ++v) {
                int beatCount = r.readS32();
                if (beatCount < 0 || beatCount > 1024) {
                    r.skip(r.size());
                    break;
                }

                double voiceCursor = cursorSec;

                for (int b = 0; b < beatCount && !r.atEnd(); ++b) {
                    uint8_t bFlags = r.readU8();
                    if (bFlags & 0x40) {
                        r.readU8();
                    }

                    int8_t durCode = r.readS8();
                    double quarters = std::pow(2.0, -durCode);

                    if (bFlags & 0x01) {
                        quarters *= 1.5;
                    }
                    if (bFlags & 0x20) {
                        int tuplet = r.readS32();
                        if (tuplet == 3) quarters *= (2.0 / 3.0);
                        else if (tuplet == 5) quarters *= (4.0 / 5.0);
                        else if (tuplet == 6) quarters *= (4.0 / 6.0);
                        else if (tuplet == 7) quarters *= (4.0 / 7.0);
                    }

                    if (bFlags & 0x02) skipChord(r, version);
                    if (bFlags & 0x04) r.readIntByteSizeString();
                    if (bFlags & 0x08) skipBeatEffects(r, version);
                    if (bFlags & 0x10) skipMixTableChange(r, version);

                    uint8_t stringMask = r.readU8();
                    double durSec = quarters * secPerQuarter;

                    for (int s = 6; s >= 0; --s) {
                        if ((stringMask & (1 << s)) == 0) continue;

                        uint8_t nFlags = r.readU8();
                        uint8_t noteType = 1;
                        if (nFlags & 0x20) noteType = r.readU8();
                        if (version <= 4 && (nFlags & 0x01)) r.skip(2);
                        if (nFlags & 0x10) r.readS8();
                        int fret = 0;
                        if (nFlags & 0x20) fret = r.readS8();
                        if (nFlags & 0x80) r.skip(2);
                        if (version >= 5) {
                            if (nFlags & 0x01) r.skip(8);
                            r.readU8();
                        }
                        if (nFlags & 0x08) skipNoteEffects(r, version);

                        if (!outDoc.tracks[t].isPercussion && v == 0 && noteType != 2 && fret >= 0) {
                            int stringIdx = std::clamp(6 - s, 0, 5);
                            ScoreNote sn;
                            sn.startSec = voiceCursor;
                            sn.durationSec = durSec;
                            sn.stringIdx = stringIdx;
                            sn.fret = std::clamp(fret, 0, 24);
                            sn.midi = outDoc.tracks[t].tuning[stringIdx] + sn.fret;
                            sn.channel = t;
                            outDoc.tracks[t].notes.push_back(sn);
                        }
                    }

                    if (version >= 5) {
                        uint16_t flags2 = r.readU8() | (r.readU8() << 8);
                        if (flags2 & 0x0800) r.readU8();
                    }

                    voiceCursor += durSec;
                }

                if (t == primaryTrack && v == 0) {
                    primaryTrackDur = std::max(primaryTrackDur, voiceCursor - cursorSec);
                }
            }
        }

        if (version >= 5 && m < measureCount - 1) {
            r.readU8();
        }

        cursorSec += (primaryTrackDur > 0.01) ? primaryTrackDur : nominalMeasureSec;
    }

    outDoc.tracks.erase(
        std::remove_if(outDoc.tracks.begin(), outDoc.tracks.end(), [](const ScoreTrack& tr) { return tr.notes.empty(); }),
        outDoc.tracks.end()
    );

    if (outDoc.tracks.empty()) {
        outError = QString("Decoded 0 notes from GP%1 file (parsed to byte %2 / %3).")
                       .arg(version).arg(r.pos()).arg(r.size());
        return false;
    }

    outDoc.totalDurationSec = cursorSec;
    outDoc.mode = ScoreDocument::Mode::GuitarProTab;
    outDoc.selectTrack(0);
    return true;
}
