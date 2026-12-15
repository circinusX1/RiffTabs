#include <QApplication>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QFont>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIODevice>
#include <QIcon>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLinearGradient>
#include <QMediaDevices>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QOpenGLWidget>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QSlider>
#include <QSpinBox>
#include <QStatusBar>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <complex>
#include <deque>
#include <vector>

static constexpr double PI = 3.14159265358979323846;
static const char* NOTE_NAMES[12] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

struct DetectedNote {
    QString name;
    int midi = -1;
    double freq = 0.0;
    double cents = 0.0;
    double magnitude = 0.0;
};

struct AppPreset {
    int sampleRate = 44100;
    int fftSize = 4096;
    int zeroPad = 2;
    int interval = 40;
    double lowCut = 70.0;
    double highCut = 1400.0;
    double gate = 0.0040;
    int persistenceMs = 1400;
    int ignoreUnderMs = 150;
    int fretPersistenceMs = 1500;
    double waveGain = 3.5;
};

// Converts frequency (Hz) to Musical Note + Octave, MIDI note number, and Cents deviation
static DetectedNote freqToNote(double freq, double mag) {
    if (freq <= 0.0) {
        return {"--", -1, 0.0, 0.0, 0.0};
    }
    double midi = 69.0 + 12.0 * std::log2(freq / 440.0);
    int midiRound = static_cast<int>(std::round(midi));
    double cents = (midi - midiRound) * 100.0;
    int noteIdx = ((midiRound % 12) + 12) % 12;
    int octave = (midiRound / 12) - 1;
    QString label = QString("%1%2").arg(NOTE_NAMES[noteIdx]).arg(octave);
    return {label, midiRound, freq, cents, mag};
}

// In-place iterative Radix-2 Cooley-Tukey FFT (N must be a power of 2)
static void computeFFT(std::vector<std::complex<double>>& a) {
    size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(a[i], a[j]);
        }
    }

    for (size_t len = 2; len <= n; len <<= 1) {
        double ang = -2.0 * PI / static_cast<double>(len);
        std::complex<double> wlen(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0, 0.0);
            for (size_t j = 0; j < len / 2; ++j) {
                std::complex<double> u = a[i + j];
                std::complex<double> v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

static QPixmap createAppPixmap(int size = 128) {
    QPixmap pixmap(size, size);
    pixmap.fill(QColor("#111D30"));

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const double s = static_cast<double>(size) / 128.0;

    painter.setBrush(QColor("#0277BD"));
    painter.setPen(QPen(QColor("#7DD3FC"), 3.2 * s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

    QPainterPath pickPath;
    pickPath.moveTo(64.0 * s, 116.0 * s);
    pickPath.cubicTo(20.0 * s, 76.0 * s, 18.0 * s, 18.0 * s, 64.0 * s, 16.0 * s);
    pickPath.cubicTo(110.0 * s, 18.0 * s, 108.0 * s, 76.0 * s, 64.0 * s, 116.0 * s);
    painter.drawPath(pickPath);

    QPen wavePen(QColor("#F8FAFC"), 7.5 * s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(wavePen);
    painter.setBrush(Qt::NoBrush);

    QPainterPath wavePath;
    const int steps = 80;
    for (int i = 0; i <= steps; ++i) {
        double t = static_cast<double>(i) / steps;
        double x = (27.0 + t * 74.0) * s;
        double y = (56.0 - 13.0 * std::sin(t * 3.0 * PI)) * s;
        if (i == 0) {
            wavePath.moveTo(x, y);
        } else {
            wavePath.lineTo(x, y);
        }
    }
    painter.drawPath(wavePath);

    painter.end();
    return pixmap;
}

static QIcon createAppIcon() {
    QIcon icon;
    icon.addPixmap(createAppPixmap(16));
    icon.addPixmap(createAppPixmap(32));
    icon.addPixmap(createAppPixmap(64));
    icon.addPixmap(createAppPixmap(128));
    return icon;
}

// =============================================================================
// Interactive Guitar Fretboard Widget with Rectangular Selection & Fade-Out
// =============================================================================
class FretboardWidget : public QWidget {
public:
    explicit FretboardWidget(QWidget* parent = nullptr)
        : QWidget(parent) {
        setMinimumHeight(185);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setCursor(Qt::CrossCursor);

        m_clock.start();

        m_animTimer = new QTimer(this);
        connect(m_animTimer, &QTimer::timeout, this, [this]() {
            if (!m_markers.isEmpty()) {
                update();
            }
        });
        m_animTimer->start(33);
    }

    bool hasSelection() const {
        return m_hasSelection;
    }

    void clearSelection() {
        m_hasSelection = false;
        m_isDragging = false;
        m_selMinString = 0;
        m_selMaxString = 5;
        m_selMinFret = 0;
        m_selMaxFret = 22;
        update();
    }

    void setSelectionRange(int minStr, int maxStr, int minFret, int maxFret) {
        m_selMinString = std::clamp(std::min(minStr, maxStr), 0, 5);
        m_selMaxString = std::clamp(std::max(minStr, maxStr), 0, 5);
        m_selMinFret   = std::clamp(std::min(minFret, maxFret), 0, 22);
        m_selMaxFret   = std::clamp(std::max(minFret, maxFret), 0, 22);
        m_hasSelection = true;
        update();
    }

    int selMinString() const { return m_selMinString; }
    int selMaxString() const { return m_selMaxString; }
    int selMinFret() const   { return m_selMinFret; }
    int selMaxFret() const   { return m_selMaxFret; }

    // Checks whether a MIDI note falls anywhere within the active rectangular fretboard selection
    bool isMidiInSelectedRange(int midiNote) const {
        if (midiNote < 40 || midiNote > 88) return false;
        if (!m_hasSelection) return true;

        static constexpr int OPEN_STRING_MIDI[6] = {64, 59, 55, 50, 45, 40};
        for (int s = m_selMinString; s <= m_selMaxString; ++s) {
            int fret = midiNote - OPEN_STRING_MIDI[s];
            if (fret >= m_selMinFret && fret <= m_selMaxFret) {
                return true;
            }
        }
        return false;
    }

    void triggerNote(int midiNote, const QString& noteName, int rank = 0) {
        if (!isMidiInSelectedRange(midiNote)) return;

        qint64 now = m_clock.elapsed();
        for (auto& m : m_markers) {
            if (m.midi == midiNote && m.rank == rank) {
                m.lastActiveMs = now;
                m.isSustained = true;
                m.label = noteName;
                update();
                return;
            }
        }

        FretMarker marker;
        marker.midi = midiNote;
        marker.label = noteName;
        marker.rank = rank;
        marker.lastActiveMs = now;
        marker.isSustained = true;
        m_markers.append(marker);
        update();
    }

    void releaseSustainedNotes(int keepPrimaryMidi = -1, int keepSecondMidi = -1, int keepThirdMidi = -1) {
        qint64 now = m_clock.elapsed();
        for (auto& m : m_markers) {
            bool stillActive = (m.rank == 0 && m.midi == keepPrimaryMidi) ||
                               (m.rank == 1 && m.midi == keepSecondMidi) ||
                               (m.rank == 2 && m.midi == keepThirdMidi);
            if (!stillActive && m.isSustained) {
                m.isSustained = false;
                m.lastActiveMs = now;
            }
        }
    }

    void setFretPersistenceMs(int ms) {
        m_fretPersistenceMs = std::max(100, ms);
    }

protected:
    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton) {
            m_isDragging = true;
            m_dragStart = event->position();
            m_dragCurrent = m_dragStart;
            update();
        } else if (event->button() == Qt::RightButton) {
            clearSelection();
        }
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        if (m_isDragging) {
            m_dragCurrent = event->position();
            updateSelectionFromRect(QRectF(m_dragStart, m_dragCurrent).normalized());
            update();
        }
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && m_isDragging) {
            m_isDragging = false;
            m_dragCurrent = event->position();
            QRectF selRect = QRectF(m_dragStart, m_dragCurrent).normalized();
            // Tiny click without drag clears the active range filter
            if (selRect.width() < 6.0 && selRect.height() < 6.0) {
                clearSelection();
            } else {
                updateSelectionFromRect(selRect);
                update();
            }
        }
    }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const int w = width();
        const int h = height();

        // Outer frame background
        p.setPen(QPen(QColor("#1E293B"), 1));
        p.setBrush(QColor("#080E1C"));
        p.drawRoundedRect(1, 1, w - 2, h - 2, 10, 10);

        BoardMetrics bm = computeMetrics();
        static constexpr int OPEN_STRING_MIDI[6] = {64, 59, 55, 50, 45, 40};
        static const char* STRING_NAMES[6] = {"e4", "B3", "G3", "D3", "A2", "E2"};

        // Title header + active range badge
        p.setPen(QColor("#64748B"));
        QFont hdrFont("Segoe UI", 9, QFont::Bold);
        p.setFont(hdrFont);
        QString headerText = "GUITAR FRETBOARD (STANDARD E)";
        if (m_hasSelection) {
            headerText += QString("  —  ACTIVE RANGE: Strings %1–%2, Frets %3–%4 (Click or Right-Click to Clear)")
                              .arg(m_selMinString + 1)
                              .arg(m_selMaxString + 1)
                              .arg(m_selMinFret)
                              .arg(m_selMaxFret);
            p.setPen(QColor("#38BDF8"));
        }
        p.drawText(12, 16, headerText);

        // Fretboard wood/slate bed
        QLinearGradient woodGrad(bm.nutX, bm.topPad, bm.nutX, bm.topPad + bm.boardH);
        woodGrad.setColorAt(0.0, QColor("#161E2E"));
        woodGrad.setColorAt(0.5, QColor("#1B2538"));
        woodGrad.setColorAt(1.0, QColor("#131A29"));
        p.setPen(Qt::NoPen);
        p.setBrush(woodGrad);
        p.drawRoundedRect(QRectF(bm.leftPad, bm.topPad - 6.0, (bm.nutX - bm.leftPad) + bm.boardW, bm.boardH + 12.0), 4, 4);

        // Fret inlay dots
        const int singleDots[] = {3, 5, 7, 9, 15, 17, 19, 21};
        p.setBrush(QColor(148, 163, 184, 42));
        for (int f : singleDots) {
            if (f <= bm.numFrets) {
                double cx = bm.nutX + (f - 0.5) * bm.fretW;
                double cy = bm.topPad + bm.boardH * 0.5;
                p.drawEllipse(QPointF(cx, cy), 4.5, 4.5);
            }
        }
        if (bm.numFrets >= 12) {
            double cx12 = bm.nutX + (12 - 0.5) * bm.fretW;
            p.drawEllipse(QPointF(cx12, bm.topPad + bm.stringSpacing * 1.5), 4.5, 4.5);
            p.drawEllipse(QPointF(cx12, bm.topPad + bm.stringSpacing * 3.5), 4.5, 4.5);
        }

        // Draw Nut
        p.setPen(QPen(QColor("#E2E8F0"), 4.0));
        p.drawLine(QPointF(bm.nutX, bm.topPad - 6.0), QPointF(bm.nutX, bm.topPad + bm.boardH + 6.0));

        // Draw Fret Wires & Fret Numbers
        QFont fretNumFont("Segoe UI", 8);
        p.setFont(fretNumFont);
        for (int f = 1; f <= bm.numFrets; ++f) {
            double fx = bm.nutX + f * bm.fretW;
            p.setPen(QPen(QColor("#475569"), 1.3));
            p.drawLine(QPointF(fx, bm.topPad - 5.0), QPointF(fx, bm.topPad + bm.boardH + 5.0));

            if (f == 1 || f == 3 || f == 5 || f == 7 || f == 9 || f == 12 || f == 15 || f == 17 || f == 19 || f == 21) {
                p.setPen(QColor("#64748B"));
                double labelX = bm.nutX + (f - 0.5) * bm.fretW;
                p.drawText(QRectF(labelX - 12.0, bm.topPad + bm.boardH + 6.0, 24.0, 14.0),
                           Qt::AlignCenter, QString::number(f));
            }
        }

        // Draw 6 Guitar Strings & Left String Labels
        for (int s = 0; s < bm.numStrings; ++s) {
            double sy = bm.topPad + s * bm.stringSpacing;
            p.setPen(QColor("#94A3B8"));
            p.drawText(QRectF(4.0, sy - 8.0, 28.0, 16.0), Qt::AlignCenter, STRING_NAMES[s]);

            double thickness = 1.0 + (s * 0.32);
            p.setPen(QPen(QColor("#94A3B8"), thickness));
            p.drawLine(QPointF(bm.leftPad, sy), QPointF(bm.nutX + bm.boardW, sy));
        }

        // Highlight snapped selected rectangular region on the fretboard
        if (m_hasSelection) {
            double x1 = (m_selMinFret == 0) ? bm.leftPad : (bm.nutX + (m_selMinFret - 1) * bm.fretW);
            double x2 = (m_selMaxFret == 0) ? bm.nutX    : (bm.nutX + m_selMaxFret * bm.fretW);
            double y1 = bm.topPad + m_selMinString * bm.stringSpacing - bm.stringSpacing * 0.45;
            double y2 = bm.topPad + m_selMaxString * bm.stringSpacing + bm.stringSpacing * 0.45;

            QRectF snappedRect(QPointF(x1, y1), QPointF(x2, y2));
            p.setPen(QPen(QColor("#38BDF8"), 1.8, Qt::SolidLine));
            p.setBrush(QColor(56, 189, 248, 34));
            p.drawRoundedRect(snappedRect, 5, 5);
        }

        // Draw active mouse rubber-band rectangle while dragging
        if (m_isDragging) {
            QRectF rubberBand = QRectF(m_dragStart, m_dragCurrent).normalized();
            p.setPen(QPen(QColor("#FBBF24"), 1.5, Qt::DashLine));
            p.setBrush(QColor(251, 191, 36, 28));
            p.drawRect(rubberBand);
        }

        // Update & Render Fading Note Markers (restricted to selected string/fret range if active)
        qint64 now = m_clock.elapsed();
        QFont markerFont("Segoe UI", 8, QFont::Bold);
        p.setFont(markerFont);

        for (int i = m_markers.size() - 1; i >= 0; --i) {
            const FretMarker& m = m_markers[i];
            double alpha = 1.0;

            if (!m.isSustained) {
                qint64 elapsedFade = now - m.lastActiveMs;
                if (elapsedFade >= m_fretPersistenceMs) {
                    m_markers.removeAt(i);
                    continue;
                }
                alpha = 1.0 - (static_cast<double>(elapsedFade) / static_cast<double>(m_fretPersistenceMs));
                alpha = std::clamp(alpha, 0.0, 1.0);
            }

            QColor baseColor = (m.rank == 0) ? QColor("#38BDF8")
                             : (m.rank == 1) ? QColor("#A78BFA")
                                             : QColor("#34D399");
            QColor fillColor = baseColor;
            fillColor.setAlphaF(alpha * 0.92);

            QColor borderColor("#F8FAFC");
            borderColor.setAlphaF(alpha);

            QColor textColor("#090D16");
            textColor.setAlphaF(alpha);

            double radius = std::min(11.5, std::min(bm.fretW * 0.42, bm.stringSpacing * 0.44));

            for (int s = 0; s < bm.numStrings; ++s) {
                int fret = m.midi - OPEN_STRING_MIDI[s];
                if (fret >= 0 && fret <= bm.numFrets) {
                    if (m_hasSelection) {
                        if (s < m_selMinString || s > m_selMaxString ||
                            fret < m_selMinFret || fret > m_selMaxFret) {
                            continue;
                        }
                    }

                    double cx = (fret == 0)
                                    ? (bm.leftPad + (bm.nutX - bm.leftPad) * 0.5)
                                    : (bm.nutX + (fret - 0.5) * bm.fretW);
                    double sy = bm.topPad + s * bm.stringSpacing;

                    QColor glow = baseColor;
                    glow.setAlphaF(alpha * 0.28);
                    p.setPen(Qt::NoPen);
                    p.setBrush(glow);
                    p.drawEllipse(QPointF(cx, sy), radius + 3.5, radius + 3.5);

                    p.setPen(QPen(borderColor, 1.4));
                    p.setBrush(fillColor);
                    p.drawEllipse(QPointF(cx, sy), radius, radius);

                    p.setPen(textColor);
                    p.drawText(QRectF(cx - radius, sy - radius, radius * 2.0, radius * 2.0),
                               Qt::AlignCenter, m.label);
                }
            }
        }
    }

private:
    struct BoardMetrics {
        int numFrets = 22;
        int numStrings = 6;
        double leftPad = 38.0;
        double rightPad = 14.0;
        double topPad = 24.0;
        double bottomPad = 22.0;
        double nutX = 54.0;
        double boardW = 400.0;
        double boardH = 120.0;
        double fretW = 18.0;
        double stringSpacing = 24.0;
    };

    struct FretMarker {
        int midi = -1;
        QString label;
        int rank = 0;
        qint64 lastActiveMs = 0;
        bool isSustained = false;
    };

    BoardMetrics computeMetrics() const {
        BoardMetrics bm;
        bm.nutX = bm.leftPad + 16.0;
        bm.boardW = std::max(60.0, static_cast<double>(width()) - bm.nutX - bm.rightPad);
        bm.boardH = std::max(60.0, static_cast<double>(height()) - bm.topPad - bm.bottomPad);
        bm.fretW = bm.boardW / static_cast<double>(bm.numFrets);
        bm.stringSpacing = bm.boardH / static_cast<double>(bm.numStrings - 1);
        return bm;
    }

    int xToFret(double x, const BoardMetrics& bm) const {
        if (x < bm.nutX) return 0;
        int fret = static_cast<int>(std::floor((x - bm.nutX) / bm.fretW)) + 1;
        return std::clamp(fret, 0, bm.numFrets);
    }

    int yToString(double y, const BoardMetrics& bm) const {
        int strIdx = static_cast<int>(std::round((y - bm.topPad) / bm.stringSpacing));
        return std::clamp(strIdx, 0, bm.numStrings - 1);
    }

    void updateSelectionFromRect(const QRectF& rect) {
        BoardMetrics bm = computeMetrics();
        int f1 = xToFret(rect.left(), bm);
        int f2 = xToFret(rect.right(), bm);
        int s1 = yToString(rect.top(), bm);
        int s2 = yToString(rect.bottom(), bm);

        m_selMinFret   = std::min(f1, f2);
        m_selMaxFret   = std::max(f1, f2);
        m_selMinString = std::min(s1, s2);
        m_selMaxString = std::max(s1, s2);
        m_hasSelection = true;
    }

    QVector<FretMarker> m_markers;
    QElapsedTimer m_clock;
    QTimer* m_animTimer = nullptr;
    int m_fretPersistenceMs = 1500;

    bool m_isDragging = false;
    bool m_hasSelection = false;
    QPointF m_dragStart;
    QPointF m_dragCurrent;
    int m_selMinString = 0;
    int m_selMaxString = 5;
    int m_selMinFret = 0;
    int m_selMaxFret = 22;
};

// =============================================================================
// 120px Hardware-Accelerated OpenGL FFT Distribution / Waterfall Curtain Widget
// =============================================================================
class OpenGLFFTCurtainWidget : public QOpenGLWidget {
public:
    explicit OpenGLFFTCurtainWidget(QWidget* parent = nullptr)
        : QOpenGLWidget(parent), m_bins(128, 0.0f), m_peakHold(128, 0.0f) {
        setFixedHeight(120);
        setMinimumWidth(210);

        m_renderTimer = new QTimer(this);
        connect(m_renderTimer, &QTimer::timeout, this, [this]() {
            for (size_t i = 0; i < m_peakHold.size(); ++i) {
                m_peakHold[i] = std::max(m_bins[i], m_peakHold[i] * 0.93f);
            }
            update();
        });
        m_renderTimer->start(33);
    }

    void setCurtainMode(bool curtain) {
        m_isCurtainMode = curtain;
        update();
    }

    bool isCurtainMode() const {
        return m_isCurtainMode;
    }

    void updateSpectrum(const std::vector<double>& mag, int minBin, int maxBin, double lowHz, double highHz) {
        m_lowHz = lowHz;
        m_highHz = highHz;

        if (mag.empty() || minBin >= maxBin || maxBin >= static_cast<int>(mag.size())) {
            std::fill(m_bins.begin(), m_bins.end(), 0.0f);
            return;
        }

        const int numCols = static_cast<int>(m_bins.size());
        const int span = maxBin - minBin + 1;

        double maxVal = 1e-9;
        for (int i = minBin; i <= maxBin; ++i) {
            if (mag[i] > maxVal) maxVal = mag[i];
        }

        for (int c = 0; c < numCols; ++c) {
            int bStart = minBin + (c * span) / numCols;
            int bEnd = std::max(bStart, minBin + ((c + 1) * span) / numCols - 1);
            bEnd = std::min(bEnd, maxBin);

            double localPeak = 0.0;
            for (int b = bStart; b <= bEnd; ++b) {
                if (mag[b] > localPeak) localPeak = mag[b];
            }

            double ratio = localPeak / maxVal;
            float norm = static_cast<float>(std::log10(1.0 + 9.0 * ratio));
            m_bins[c] = std::clamp(norm, 0.0f, 1.0f);
        }

        m_waterfallHistory.push_front(m_bins);
        if (m_waterfallHistory.size() > 64) {
            m_waterfallHistory.pop_back();
        }
    }

    void clearSpectrum() {
        std::fill(m_bins.begin(), m_bins.end(), 0.0f);
    }

protected:
    static QColor heatColor(float v) {
        v = std::clamp(v, 0.0f, 1.0f);
        if (v < 0.25f) {
            float t = v / 0.25f;
            return QColor(4, static_cast<int>(8 + 52 * t), static_cast<int>(17 + 120 * t));
        } else if (v < 0.55f) {
            float t = (v - 0.25f) / 0.30f;
            return QColor(static_cast<int>(4 + 52 * t), static_cast<int>(60 + 129 * t), static_cast<int>(137 + 111 * t));
        } else if (v < 0.82f) {
            float t = (v - 0.55f) / 0.27f;
            return QColor(static_cast<int>(56 + 194 * t), static_cast<int>(189 + 35 * t), static_cast<int>(248 - 200 * t));
        } else {
            float t = (v - 0.82f) / 0.18f;
            return QColor(250, static_cast<int>(224 - 170 * t), static_cast<int>(48 - 30 * t));
        }
    }

    void paintGL() override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const int w = width();
        const int h = height();
        const int cols = static_cast<int>(m_bins.size());
        if (cols < 2 || w <= 0) return;

        p.fillRect(0, 0, w, h, QColor("#040811"));

        if (m_isCurtainMode) {
            // Waterfall Spectrogram View
            const int rows = std::max(1, static_cast<int>(m_waterfallHistory.size()));
            const float rowH = static_cast<float>(h) / 64.0f;
            const float colW = static_cast<float>(w) / static_cast<float>(cols);

            for (int r = 0; r < rows; ++r) {
                const auto& rowBins = m_waterfallHistory[r];
                float y = r * rowH;
                for (int c = 0; c < cols; ++c) {
                    if (rowBins[c] > 0.01f) {
                        p.fillRect(QRectF(c * colW, y, colW + 0.6f, rowH + 0.6f), heatColor(rowBins[c]));
                    }
                }
            }
            return;
        }

        // Current FFT Distribution with >= 10 Frequency Tick Markers
        const float bottomAxisH = 18.0f;
        const float plotH = h - bottomAxisH;
        const float colW = static_cast<float>(w) / static_cast<float>(cols);

        p.setPen(QPen(QColor("#142038"), 1));
        p.drawLine(0, static_cast<int>(plotH * 0.25f), w, static_cast<int>(plotH * 0.25f));
        p.drawLine(0, static_cast<int>(plotH * 0.50f), w, static_cast<int>(plotH * 0.50f));
        p.drawLine(0, static_cast<int>(plotH * 0.75f), w, static_cast<int>(plotH * 0.75f));
        p.drawLine(0, static_cast<int>(plotH), w, static_cast<int>(plotH));

        QPainterPath curtainPath;
        curtainPath.moveTo(0, plotH);
        for (int i = 0; i < cols; ++i) {
            float x = (i + 0.5f) * colW;
            float y = plotH - (m_bins[i] * (plotH - 6.0f));
            curtainPath.lineTo(x, y);
        }
        curtainPath.lineTo(w, plotH);
        curtainPath.closeSubpath();

        QLinearGradient curtainGrad(0, 0, 0, plotH);
        curtainGrad.setColorAt(0.0, QColor(56, 189, 248, 195));
        curtainGrad.setColorAt(0.55, QColor(14, 165, 233, 95));
        curtainGrad.setColorAt(1.0, QColor(2, 132, 199, 15));
        p.fillPath(curtainPath, curtainGrad);

        for (int i = 0; i < cols; ++i) {
            float x = i * colW;
            float barH = m_bins[i] * (plotH - 6.0f);
            float peakY = plotH - (m_peakHold[i] * (plotH - 6.0f));

            if (barH > 1.0f) {
                p.fillRect(QRectF(x + 0.5f, plotH - barH, std::max(1.0f, colW - 1.2f), barH),
                           QColor(125, 211, 252, 70));
            }
            if (m_peakHold[i] > 0.02f) {
                p.setPen(QPen(QColor("#38BDF8"), 1.5));
                p.drawLine(QPointF(x + 0.5f, peakY), QPointF(x + std::max(1.0f, colW - 1.0f), peakY));
            }
        }

        p.setPen(QPen(QColor("#7DD3FC"), 1.6));
        for (int i = 0; i < cols - 1; ++i) {
            float x1 = (i + 0.5f) * colW;
            float y1 = plotH - (m_bins[i] * (plotH - 6.0f));
            float x2 = (i + 1.5f) * colW;
            float y2 = plotH - (m_bins[i + 1] * (plotH - 6.0f));
            p.drawLine(QPointF(x1, y1), QPointF(x2, y2));
        }

        // Draw 11 Frequency Tick Markers (10 equal intervals across [m_lowHz, m_highHz])
        QFont tickFont("Segoe UI", 7);
        p.setFont(tickFont);
        const int numTicks = 10;
        for (int t = 0; t <= numTicks; ++t) {
            double frac = static_cast<double>(t) / static_cast<double>(numTicks);
            float tx = static_cast<float>(frac * (w - 1));
            double freqVal = m_lowHz + frac * (m_highHz - m_lowHz);

            p.setPen(QPen(QColor("#475569"), 1.0));
            p.drawLine(QPointF(tx, plotH), QPointF(tx, plotH + 4.0f));

            p.setPen(QColor("#94A3B8"));
            QString freqTxt = QString::number(static_cast<int>(std::round(freqVal)));
            QRectF labelRect(tx - 18.0f, plotH + 3.0f, 36.0f, 14.0f);
            if (t == 0) {
                labelRect.moveLeft(2.0f);
                p.drawText(labelRect, Qt::AlignLeft | Qt::AlignVCenter, freqTxt);
            } else if (t == numTicks) {
                labelRect.moveRight(w - 2.0f);
                p.drawText(labelRect, Qt::AlignRight | Qt::AlignVCenter, freqTxt);
            } else {
                p.drawText(labelRect, Qt::AlignCenter, freqTxt);
            }
        }
    }

private:
    std::vector<float> m_bins;
    std::vector<float> m_peakHold;
    std::deque<std::vector<float>> m_waterfallHistory;
    QTimer* m_renderTimer = nullptr;
    double m_lowHz = 70.0;
    double m_highHz = 1400.0;
    bool m_isCurtainMode = false;
};

// =============================================================================
// Hardware-Accelerated OpenGL Waveform Widget
// =============================================================================
class OpenGLWaveformWidget : public QOpenGLWidget {
public:
    explicit OpenGLWaveformWidget(QWidget* parent = nullptr)
        : QOpenGLWidget(parent), m_samples(512, 0.0f) {
        setMinimumSize(210, 68);
        setMaximumHeight(86);

        m_renderTimer = new QTimer(this);
        connect(m_renderTimer, &QTimer::timeout, this, QOverload<>::of(&QOpenGLWidget::update));
        m_renderTimer->start(33);
    }

    void setGain(float gain) {
        m_gain = gain;
    }

    void updateSnapshot(const std::vector<float>& ringBuffer, bool isActive) {
        if (!isActive || ringBuffer.size() < 1536) {
            std::fill(m_samples.begin(), m_samples.end(), 0.0f);
            return;
        }

        const size_t waveLen = m_samples.size();
        const size_t baseStart = ringBuffer.size() - 1536;
        const size_t searchEnd = ringBuffer.size() - waveLen - 1;
        size_t triggerOffset = baseStart;

        for (size_t i = baseStart; i < searchEnd; ++i) {
            if (ringBuffer[i] < 0.0f && ringBuffer[i + 1] >= 0.0f) {
                triggerOffset = i;
                break;
            }
        }

        std::copy(ringBuffer.begin() + triggerOffset,
                  ringBuffer.begin() + triggerOffset + waveLen,
                  m_samples.begin());
    }

protected:
    void paintGL() override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, false);

        const int w = width();
        const int h = height();
        const float midY = h * 0.5f;

        p.fillRect(0, 0, w, h, QColor("#040811"));

        p.setPen(QPen(QColor("#1B2842"), 1));
        p.drawLine(0, static_cast<int>(midY), w, static_cast<int>(midY));
        p.drawLine(0, static_cast<int>(h * 0.25f), w, static_cast<int>(h * 0.25f));
        p.drawLine(0, static_cast<int>(h * 0.75f), w, static_cast<int>(h * 0.75f));
        p.drawLine(w / 2, 0, w / 2, h);

        if (m_samples.size() < 2) return;

        p.setPen(QPen(QColor("#38BDF8"), 1.5));
        const size_t count = m_samples.size();
        m_polyline.resize(static_cast<int>(count));

        const float xScale = static_cast<float>(w - 1) / static_cast<float>(count - 1);
        const float yAmp = (h * 0.46f);

        for (size_t i = 0; i < count; ++i) {
            float normY = std::clamp(m_samples[i] * m_gain, -1.0f, 1.0f);
            float px = i * xScale;
            float py = midY - (normY * yAmp);
            m_polyline[static_cast<int>(i)] = QPointF(px, py);
        }

        p.drawPolyline(m_polyline);
    }

private:
    std::vector<float> m_samples;
    QPolygonF m_polyline;
    QTimer* m_renderTimer = nullptr;
    float m_gain = 3.5f;
};

// =============================================================================
// Hold-While-Sustained + Fade-On-Change / Silence Note Label
// =============================================================================
class PersistentNoteLabel : public QLabel {
public:
    PersistentNoteLabel(int fontPixelSize, const QString& colorHex, QWidget* parent = nullptr)
        : QLabel("--", parent) {
        setAlignment(Qt::AlignCenter);
        QFont font("Segoe UI");
        font.setPixelSize(fontPixelSize);
        font.setBold(true);
        font.setStyleHint(QFont::SansSerif);
        setFont(font);
        setStyleSheet(QString("color: %1; background: transparent; font-size: %2px; font-weight: bold; padding: 0px; margin: 0px;")
                          .arg(colorHex)
                          .arg(fontPixelSize));

        m_opacity = new QGraphicsOpacityEffect(this);
        m_opacity->setOpacity(0.12);
        setGraphicsEffect(m_opacity);

        m_anim = new QPropertyAnimation(m_opacity, "opacity", this);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
        m_anim->setDuration(1400);

        connect(m_anim, &QPropertyAnimation::finished, this, [this]() {
            if (m_isFading) {
                m_isFading = false;
                m_activeText.clear();
            }
        });
    }

    void flashAndHold(const QString& text) {
        m_anim->stop();
        m_isFading = false;
        m_activeText = text;
        setText(text);
        m_opacity->setOpacity(1.0);
    }

    void holdNote(const QString& text) {
        if (m_activeText == text && !m_isFading) {
            return;
        }
        flashAndHold(text);
    }

    void fadeOut(int persistenceMs) {
        if (m_isFading || m_activeText.isEmpty() || text() == "--") {
            return;
        }
        m_anim->stop();
        m_isFading = true;
        m_anim->setDuration(std::max(100, persistenceMs));
        m_anim->setStartValue(m_opacity->opacity());
        m_anim->setEndValue(0.12);
        m_anim->start();
    }

    QString activeNote() const { return m_activeText; }

private:
    QGraphicsOpacityEffect* m_opacity = nullptr;
    QPropertyAnimation* m_anim = nullptr;
    QString m_activeText;
    bool m_isFading = false;
};

// =============================================================================
// Custom About Dialog
// =============================================================================
class AboutNoteDetectorDialog : public QDialog {
public:
    explicit AboutNoteDetectorDialog(QWidget* parent = nullptr)
        : QDialog(parent) {
        setWindowTitle("About Guitar FFT Note Detector");
        setWindowIcon(createAppIcon());
        setFixedSize(460, 250);

        setStyleSheet(R"(
            QDialog {
                background-color: #0F172A;
                color: #E2E8F0;
                font-family: 'Segoe UI', sans-serif;
            }
            QLabel {
                color: #E2E8F0;
                font-size: 13px;
            }
            QPushButton {
                background-color: #0284C7;
                color: #FFFFFF;
                border: 1px solid #38BDF8;
                border-radius: 6px;
                padding: 6px 20px;
                font-size: 12px;
                font-weight: bold;
            }
            QPushButton:hover {
                background-color: #0369A1;
            }
        )");

        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(20, 18, 20, 16);
        root->setSpacing(14);

        auto* contentRow = new QHBoxLayout();
        contentRow->setSpacing(16);

        auto* iconLabel = new QLabel(this);
        iconLabel->setPixmap(createAppPixmap(84));
        iconLabel->setFixedSize(88, 88);
        iconLabel->setAlignment(Qt::AlignCenter);
        iconLabel->setStyleSheet("border: 1px solid #1E293B; border-radius: 14px; background-color: #111D30;");
        contentRow->addWidget(iconLabel, 0, Qt::AlignTop);

        auto* textCol = new QVBoxLayout();
        textCol->setSpacing(8);

        auto* appTitle = new QLabel("Guitar FFT Note Detector", this);
        appTitle->setStyleSheet("color: #38BDF8; font-size: 16px; font-weight: bold;");
        textCol->addWidget(appTitle);

        auto* infoLabel = new QLabel(this);
        infoLabel->setTextFormat(Qt::RichText);
        infoLabel->setTextInteractionFlags(Qt::TextBrowserInteraction);
        infoLabel->setOpenExternalLinks(true);
        infoLabel->setWordWrap(true);
        infoLabel->setText(
            "<p style='margin:0; line-height:1.5;'>"
            "Copyright 2026 <a href='https://ghitara.com' style='color:#38BDF8; text-decoration:underline; font-weight:bold;'>Ghitara .com</a> &amp; "
            "<a href='https://www.youtube.com/@AIurea-Music' style='color:#38BDF8; text-decoration:underline; font-weight:bold;'>AIurea-Music</a><br/>"
            "&nbsp;&nbsp;&nbsp;&nbsp;Author: O. Marius Chincisan / Gemini Hydrongen"
            "</p>"
        );
        textCol->addWidget(infoLabel);
        textCol->addStretch();

        contentRow->addLayout(textCol, 1);
        root->addLayout(contentRow);

        auto* btnRow = new QHBoxLayout();
        btnRow->addStretch();
        auto* okBtn = new QPushButton("Close", this);
        connect(okBtn, &QPushButton::clicked, this, &QDialog::accept);
        btnRow->addWidget(okBtn);
        root->addLayout(btnRow);
    }
};

// =============================================================================
// Main Single-Dialog Guitar FFT Note Detector
// =============================================================================
class GuitarNoteDetectorDialog : public QDialog {
public:
    explicit GuitarNoteDetectorDialog(QWidget* parent = nullptr)
        : QDialog(parent) {
        setWindowTitle("Guitar FFT Note Detector");
        setWindowIcon(createAppIcon());

        int targetWidth = 1040;
        int targetHeight = 880;
        if (QScreen* screen = QApplication::primaryScreen()) {
            QRect avail = screen->availableGeometry();
            targetWidth = static_cast<int>(std::round(avail.width() * (2.0 / 3.0)));
            targetHeight = std::min(avail.height() - 40, 880);
        }
        resize(targetWidth, targetHeight);

        setStyleSheet(R"(
            QDialog {
                background-color: #0F172A;
                color: #E2E8F0;
                font-family: 'Segoe UI', sans-serif;
            }
            QMenuBar {
                background-color: #0B1120;
                color: #E2E8F0;
                border-bottom: 1px solid #1E293B;
                padding: 2px 6px;
                font-size: 12px;
            }
            QMenuBar::item {
                background: transparent;
                padding: 4px 10px;
                border-radius: 4px;
            }
            QMenuBar::item:selected {
                background-color: #1E293B;
                color: #38BDF8;
            }
            QMenu {
                background-color: #1E293B;
                color: #F8FAFC;
                border: 1px solid #334155;
            }
            QMenu::item {
                padding: 6px 22px 6px 12px;
            }
            QMenu::item:selected {
                background-color: #0284C7;
                color: #FFFFFF;
            }
            QStatusBar {
                background-color: #0B1120;
                color: #94A3B8;
                border-top: 1px solid #1E293B;
                font-size: 11px;
            }
            QLabel {
                color: #94A3B8;
                font-size: 12px;
            }
            QComboBox, QSpinBox, QDoubleSpinBox {
                background-color: #1E293B;
                color: #F8FAFC;
                border: 1px solid #334155;
                border-radius: 5px;
                padding: 4px 8px;
                font-size: 12px;
            }
            QComboBox QAbstractItemView {
                background-color: #1E293B;
                color: #F8FAFC;
                selection-background-color: #0284C7;
                selection-color: #FFFFFF;
                border: 1px solid #38BDF8;
                outline: 0;
            }
            QComboBox:hover, QSpinBox:hover, QDoubleSpinBox:hover {
                border: 1px solid #38BDF8;
            }
            QPushButton {
                background-color: #1E293B;
                color: #F8FAFC;
                border: 1px solid #334155;
                border-radius: 6px;
                padding: 5px 12px;
                font-size: 12px;
                font-weight: bold;
            }
            QPushButton:hover {
                border-color: #38BDF8;
            }
            QPushButton:checked {
                background-color: #0284C7;
                border-color: #38BDF8;
                color: #FFFFFF;
            }
        )");

        m_ringBuffer.resize(32768, 0.0f);
        m_noteLifetimeClock.start();

        m_fftTimer = new QTimer(this);
        connect(m_fftTimer, &QTimer::timeout, this, &GuitarNoteDetectorDialog::processFFT);

        initBuiltInPresets();
        initUI();
        populateAudioDevices();
        loadSettingsLocally();
        refreshPresetCombo();
        updateGranularityLabel();
        updateCurtainToggleText();

        m_fftTimer->start(m_intervalSpin->value());
        restartAudioStream();
    }

    ~GuitarNoteDetectorDialog() override {
        saveSettingsLocally();
        stopAudioStream();
    }

private:
    struct CandidateTracker {
        int midi = -1;
        qint64 firstSeenMs = 0;
    };

    void initBuiltInPresets() {
        m_builtInPresets["Bass"]             = {44100, 8192, 4, 50,  35.0,  800.0, 0.0030, 1800, 150, 1800, 3.0};
        m_builtInPresets["Lead"]             = {48000, 2048, 2, 20, 130.0, 2200.0, 0.0045,  600, 100, 1000, 4.0};
        m_builtInPresets["Standard Guitar"]  = {44100, 4096, 2, 40,  70.0, 1400.0, 0.0040, 1400, 150, 1500, 3.5};
        m_builtInPresets["Distorted Guitar"] = {48000, 4096, 2, 30,  75.0, 1600.0, 0.0120, 1000, 150, 1400, 2.0};
        m_builtInPresets["Muted Guitar"]     = {48000, 2048, 2, 20,  80.0, 1200.0, 0.0080,  400,  50,  600, 5.0};
        m_builtInPresets["Voice"]            = {44100, 4096, 2, 35,  85.0, 1100.0, 0.0050,  800, 150, 1000, 4.5};
        m_builtInPresets["Drums"]            = {48000, 1024, 2, 15,  40.0, 1000.0, 0.0150,  300,  50,  400, 2.0};
    }

    void initUI() {
        auto* rootLayout = new QVBoxLayout(this);
        rootLayout->setSpacing(0);
        rootLayout->setContentsMargins(0, 0, 0, 0);

        // --- Menu Bar ---
        auto* menuBar = new QMenuBar(this);
        QIcon appIcon = createAppIcon();

        QMenu* appMenu = menuBar->addMenu(appIcon, "App");
        QAction* aboutAction = appMenu->addAction(appIcon, "About Guitar FFT Note Detector...");
        connect(aboutAction, &QAction::triggered, this, &GuitarNoteDetectorDialog::onShowAbout);
        appMenu->addSeparator();
        QAction* exitAction = appMenu->addAction("Exit");
        connect(exitAction, &QAction::triggered, this, &QDialog::accept);

        QMenu* helpMenu = menuBar->addMenu("Help");
        QAction* helpAboutAction = helpMenu->addAction(appIcon, "About...");
        connect(helpAboutAction, &QAction::triggered, this, &GuitarNoteDetectorDialog::onShowAbout);

        rootLayout->addWidget(menuBar);

        // --- Inner Content Container ---
        auto* mainLayout = new QVBoxLayout();
        mainLayout->setSpacing(10);
        mainLayout->setContentsMargins(16, 12, 16, 12);

        // --- Top Preset Bar ---
        auto* presetBar = new QHBoxLayout();
        auto* headerTitle = new QLabel("Local Presets:", this);
        headerTitle->setStyleSheet("color: #E2E8F0; font-weight: bold;");
        presetBar->addWidget(headerTitle);

        m_presetCombo = new QComboBox(this);
        m_presetCombo->setMinimumWidth(210);
        connect(m_presetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, &GuitarNoteDetectorDialog::onPresetSelected);
        presetBar->addWidget(m_presetCombo);

        auto* savePresetBtn = new QPushButton("Save Preset", this);
        connect(savePresetBtn, &QPushButton::clicked, this, &GuitarNoteDetectorDialog::onSavePresetClicked);
        presetBar->addWidget(savePresetBtn);

        auto* delPresetBtn = new QPushButton("Delete", this);
        connect(delPresetBtn, &QPushButton::clicked, this, &GuitarNoteDetectorDialog::onDeletePresetClicked);
        presetBar->addWidget(delPresetBtn);

        m_pauseToggleBtn = new QPushButton("Pause", this);
        m_pauseToggleBtn->setCheckable(true);
        m_pauseToggleBtn->setChecked(false);
        connect(m_pauseToggleBtn, &QPushButton::toggled, this, &GuitarNoteDetectorDialog::onPauseToggled);
        presetBar->addWidget(m_pauseToggleBtn);

        presetBar->addStretch();
        mainLayout->addLayout(presetBar);

        // --- Top Controls Grid ---
        auto* controlsFrame = new QFrame(this);
        controlsFrame->setStyleSheet(R"(
            QFrame {
                background-color: #162032;
                border: 1px solid #1E293B;
                border-radius: 10px;
            }
        )");
        auto* grid = new QGridLayout(controlsFrame);
        grid->setContentsMargins(12, 12, 12, 12);
        grid->setSpacing(8);

        // Row 0: Audio Input Device
        grid->addWidget(new QLabel("Audio Input:", this), 0, 0);
        m_deviceCombo = new QComboBox(this);
        connect(m_deviceCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this]() {
                    saveSettingsLocally();
                    restartAudioStream();
                });
        grid->addWidget(m_deviceCombo, 0, 1, 1, 3);

        // Row 1: Sample Rate & FFT Window Size
        grid->addWidget(new QLabel("Sample Rate (Hz):", this), 1, 0);
        m_sampleRateCombo = new QComboBox(this);
        m_sampleRateCombo->addItems({"22050", "44100", "48000", "96000"});
        m_sampleRateCombo->setCurrentText("44100");
        connect(m_sampleRateCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this]() {
                    saveSettingsLocally();
                    restartAudioStream();
                });
        grid->addWidget(m_sampleRateCombo, 1, 1);

        grid->addWidget(new QLabel("FFT Window Size:", this), 1, 2);
        m_fftSizeCombo = new QComboBox(this);
        m_fftSizeCombo->addItems({"1024", "2048", "4096", "8192", "16384"});
        m_fftSizeCombo->setCurrentText("4096");
        connect(m_fftSizeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this]() {
                    updateGranularityLabel();
                    saveSettingsLocally();
                });
        grid->addWidget(m_fftSizeCombo, 1, 3);

        // Row 2: Zero-Padding Factor & FFT Interval
        grid->addWidget(new QLabel("Zero-Pad (Granularity):", this), 2, 0);
        m_zeroPadCombo = new QComboBox(this);
        m_zeroPadCombo->addItems({"1x (None)", "2x", "4x"});
        m_zeroPadCombo->setCurrentText("2x");
        connect(m_zeroPadCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this]() {
                    updateGranularityLabel();
                    saveSettingsLocally();
                });
        grid->addWidget(m_zeroPadCombo, 2, 1);

        grid->addWidget(new QLabel("FFT Interval / Speed (ms):", this), 2, 2);
        m_intervalSpin = new QSpinBox(this);
        m_intervalSpin->setRange(15, 250);
        m_intervalSpin->setValue(40);
        m_intervalSpin->setSingleStep(5);
        connect(m_intervalSpin, QOverload<int>::of(&QSpinBox::valueChanged),
                this, [this](int ms) {
                    if (m_fftTimer) {
                        m_fftTimer->setInterval(ms);
                    }
                    saveSettingsLocally();
                });
        grid->addWidget(m_intervalSpin, 2, 3);

        // Row 3: Low Cutoff & High Cutoff Frequency
        grid->addWidget(new QLabel("Low Cutoff (Hz):", this), 3, 0);
        m_lowCutSpin = new QDoubleSpinBox(this);
        m_lowCutSpin->setRange(20.0, 500.0);
        m_lowCutSpin->setValue(70.0);
        connect(m_lowCutSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                this, [this]() {
                    updateCurtainToggleText();
                    saveSettingsLocally();
                });
        grid->addWidget(m_lowCutSpin, 3, 1);

        grid->addWidget(new QLabel("High Cutoff (Hz):", this), 3, 2);
        m_highCutSpin = new QDoubleSpinBox(this);
        m_highCutSpin->setRange(500.0, 10000.0);
        m_highCutSpin->setValue(1400.0);
        connect(m_highCutSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                this, [this]() {
                    updateCurtainToggleText();
                    saveSettingsLocally();
                });
        grid->addWidget(m_highCutSpin, 3, 3);

        // Row 4: Noise Gate (RMS) & Note Persistence
        grid->addWidget(new QLabel("Noise Gate (RMS):", this), 4, 0);
        m_gateSpin = new QDoubleSpinBox(this);
        m_gateSpin->setDecimals(4);
        m_gateSpin->setRange(0.0001, 0.2000);
        m_gateSpin->setSingleStep(0.0005);
        m_gateSpin->setValue(0.0040);
        connect(m_gateSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                this, [this]() { saveSettingsLocally(); });
        grid->addWidget(m_gateSpin, 4, 1);

        grid->addWidget(new QLabel("Note Persistence:", this), 4, 2);
        m_persistenceCombo = new QComboBox(this);
        for (int ms = 100; ms <= 2000; ms += 100) {
            QString label = (ms == 1000) ? "1000 ms (1.0 s)"
                          : (ms == 2000) ? "2000 ms (2.0 s)"
                          : QString("%1 ms").arg(ms);
            m_persistenceCombo->addItem(label, ms);
        }
        m_persistenceCombo->setCurrentIndex(13); // Default 1400 ms
        connect(m_persistenceCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this]() { saveSettingsLocally(); });
        grid->addWidget(m_persistenceCombo, 4, 3);

        // Row 5: Fret Persistence & Ignore notes under (ms)
        grid->addWidget(new QLabel("Fret Persistence:", this), 5, 0);
        m_fretPersistenceCombo = new QComboBox(this);
        for (int ms = 100; ms <= 3000; ms += 100) {
            QString label = (ms % 1000 == 0)
                                ? QString("%1 ms (%2.0 s)").arg(ms).arg(ms / 1000)
                                : QString("%1 ms").arg(ms);
            m_fretPersistenceCombo->addItem(label, ms);
        }
        m_fretPersistenceCombo->setCurrentIndex(14); // Default 1500 ms
        connect(m_fretPersistenceCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this]() {
                    if (m_fretboardWidget) {
                        m_fretboardWidget->setFretPersistenceMs(m_fretPersistenceCombo->currentData().toInt());
                    }
                    saveSettingsLocally();
                });
        grid->addWidget(m_fretPersistenceCombo, 5, 1);

        grid->addWidget(new QLabel("Ignore notes under (ms):", this), 5, 2);
        m_ignoreUnderCombo = new QComboBox(this);
        for (int ms = 50; ms <= 1000; ms += 50) {
            m_ignoreUnderCombo->addItem(QString("%1 ms").arg(ms), ms);
        }
        m_ignoreUnderCombo->setCurrentIndex(2); // Default 150 ms
        connect(m_ignoreUnderCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this]() { saveSettingsLocally(); });
        grid->addWidget(m_ignoreUnderCombo, 5, 3);

        // Row 6: Granularity Readout
        m_granularityLabel = new QLabel("Bin Granularity: 5.38 Hz/bin", this);
        m_granularityLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_granularityLabel->setStyleSheet("color: #38BDF8; font-weight: bold;");
        grid->addWidget(m_granularityLabel, 6, 0, 1, 4);

        mainLayout->addWidget(controlsFrame);

        // --- Center Note Display & Fretboard View ---
        auto* displayFrame = new QFrame(this);
        displayFrame->setStyleSheet(R"(
            QFrame {
                background-color: #0B1120;
                border: 1px solid #1E293B;
                border-radius: 14px;
            }
        )");
        auto* displayLayout = new QVBoxLayout(displayFrame);
        displayLayout->setContentsMargins(14, 10, 14, 12);
        displayLayout->setSpacing(8);

        // Status Line
        auto* statusRow = new QHBoxLayout();
        m_statusLabel = new QLabel("Listening...", this);
        m_statusLabel->setStyleSheet("color: #64748B; font-size: 11px;");
        statusRow->addWidget(m_statusLabel);
        statusRow->addStretch();
        displayLayout->addLayout(statusRow);

        // Upper Section: [ Fretboard + Hint below on Left ]  |  [ Right Margin: Hide 2nd/3rd Button + Big Detected Note ]
        auto* upperSplitLayout = new QHBoxLayout();
        upperSplitLayout->setSpacing(12);

        auto* leftFretCol = new QVBoxLayout();
        leftFretCol->setSpacing(4);
        leftFretCol->setContentsMargins(0, 0, 0, 0);

        m_fretboardWidget = new FretboardWidget(this);
        leftFretCol->addWidget(m_fretboardWidget, 1);

        auto* fretHintLabel = new QLabel("click and select for more precise hint", this);
        fretHintLabel->setAlignment(Qt::AlignCenter);
        fretHintLabel->setStyleSheet("color: #64748B; font-size: 11px; font-style: italic; border: none; padding: 0px;");
        leftFretCol->addWidget(fretHintLabel, 0);

        upperSplitLayout->addLayout(leftFretCol, 1);

        // Right Margin Panel
        auto* rightNotePanel = new QFrame(this);
        rightNotePanel->setFixedWidth(220);
        rightNotePanel->setStyleSheet("QFrame { background-color: #0E1629; border: 1px solid #17223B; border-radius: 12px; }");
        auto* rightMarginLayout = new QVBoxLayout(rightNotePanel);
        rightMarginLayout->setContentsMargins(10, 10, 10, 10);
        rightMarginLayout->setSpacing(4);

        m_toggleHarmonicsBtn = new QPushButton("Hide 2nd & 3rd Notes", this);
        m_toggleHarmonicsBtn->setCheckable(true);
        m_toggleHarmonicsBtn->setChecked(true);
        connect(m_toggleHarmonicsBtn, &QPushButton::toggled,
                this, &GuitarNoteDetectorDialog::toggleSecondaryNotes);
        rightMarginLayout->addWidget(m_toggleHarmonicsBtn);

        m_primaryNoteLabel = new PersistentNoteLabel(96, "#38BDF8", this);
        m_primaryNoteLabel->setFixedHeight(112);
        m_primaryNoteLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        rightMarginLayout->addWidget(m_primaryNoteLabel);

        m_primaryFreqLabel = new QLabel("-- Hz  |  0 cents", this);
        m_primaryFreqLabel->setAlignment(Qt::AlignCenter);
        m_primaryFreqLabel->setStyleSheet("color: #94A3B8; font-size: 12px; font-weight: bold; border: none;");
        rightMarginLayout->addWidget(m_primaryFreqLabel);

        upperSplitLayout->addWidget(rightNotePanel, 0);
        displayLayout->addLayout(upperSplitLayout, 1);

        // Bottom Row: [ 2ND PEAK ]  |  [ 120px FFT/COURTAIN + WAVEFORM ]  |  [ 3RD PEAK ]
        auto* bottomRowLayout = new QHBoxLayout();
        bottomRowLayout->setSpacing(12);
        bottomRowLayout->setContentsMargins(0, 2, 0, 0);

        m_secondBoxWidget = new QFrame(this);
        m_secondBoxWidget->setStyleSheet("QFrame { background-color: #0E1629; border: 1px solid #17223B; border-radius: 10px; }");
        auto* secondBox = new QVBoxLayout(m_secondBoxWidget);
        secondBox->setContentsMargins(10, 8, 10, 8);
        auto* secondHeader = new QLabel("2ND PEAK", this);
        secondHeader->setAlignment(Qt::AlignCenter);
        secondHeader->setStyleSheet("color: #64748B; font-size: 10px; font-weight: bold; border: none;");
        m_secondNoteLabel = new PersistentNoteLabel(42, "#A78BFA", this);
        m_secondFreqLabel = new QLabel("-- Hz", this);
        m_secondFreqLabel->setAlignment(Qt::AlignCenter);
        m_secondFreqLabel->setStyleSheet("border: none;");
        secondBox->addWidget(secondHeader);
        secondBox->addWidget(m_secondNoteLabel);
        secondBox->addWidget(m_secondFreqLabel);

        auto* glContainer = new QFrame(this);
        glContainer->setStyleSheet("QFrame { background-color: #060B15; border: 1px solid #1B2842; border-radius: 10px; }");
        auto* glLayout = new QVBoxLayout(glContainer);
        glLayout->setContentsMargins(8, 6, 8, 8);
        glLayout->setSpacing(5);

        m_curtainToggleCheck = new QCheckBox("FFT (70 Hz - 1400 Hz)", this);
        m_curtainToggleCheck->setStyleSheet(R"(
            QCheckBox {
                color: #94A3B8;
                font-size: 10px;
                font-weight: bold;
                spacing: 6px;
                background: transparent;
                border: none;
            }
            QCheckBox::indicator {
                width: 13px;
                height: 13px;
                border-radius: 3px;
                border: 1px solid #334155;
                background-color: #1E293B;
            }
            QCheckBox::indicator:checked {
                background-color: #0284C7;
                border-color: #38BDF8;
            }
        )");
        connect(m_curtainToggleCheck, &QCheckBox::toggled, this, [this](bool checked) {
            if (m_glFFTCurtain) {
                m_glFFTCurtain->setCurtainMode(checked);
            }
            updateCurtainToggleText();
            saveSettingsLocally();
        });
        glLayout->addWidget(m_curtainToggleCheck);

        m_glFFTCurtain = new OpenGLFFTCurtainWidget(this);
        glLayout->addWidget(m_glFFTCurtain);

        auto* glHeaderRow = new QHBoxLayout();
        auto* glTitle = new QLabel("OPENGL WAVEFORM", this);
        glTitle->setStyleSheet("color: #64748B; font-size: 9px; font-weight: bold; border: none;");
        glHeaderRow->addWidget(glTitle);
        glHeaderRow->addStretch();

        auto* gainLbl = new QLabel("Gain", this);
        gainLbl->setStyleSheet("color: #94A3B8; font-size: 10px; border: none;");
        glHeaderRow->addWidget(gainLbl);

        m_waveGainSlider = new QSlider(Qt::Horizontal, this);
        m_waveGainSlider->setRange(10, 150);
        m_waveGainSlider->setValue(35);
        m_waveGainSlider->setFixedWidth(80);
        connect(m_waveGainSlider, &QSlider::valueChanged, this, [this](int val) {
            if (m_glWaveform) {
                m_glWaveform->setGain(val / 10.0f);
            }
            saveSettingsLocally();
        });
        glHeaderRow->addWidget(m_waveGainSlider);
        glLayout->addLayout(glHeaderRow);

        m_glWaveform = new OpenGLWaveformWidget(this);
        glLayout->addWidget(m_glWaveform, 1);

        m_thirdBoxWidget = new QFrame(this);
        m_thirdBoxWidget->setStyleSheet("QFrame { background-color: #0E1629; border: 1px solid #17223B; border-radius: 10px; }");
        auto* thirdBox = new QVBoxLayout(m_thirdBoxWidget);
        thirdBox->setContentsMargins(10, 8, 10, 8);
        auto* thirdHeader = new QLabel("3RD PEAK", this);
        thirdHeader->setAlignment(Qt::AlignCenter);
        thirdHeader->setStyleSheet("color: #64748B; font-size: 10px; font-weight: bold; border: none;");
        m_thirdNoteLabel = new PersistentNoteLabel(42, "#34D399", this);
        m_thirdFreqLabel = new QLabel("-- Hz", this);
        m_thirdFreqLabel->setAlignment(Qt::AlignCenter);
        m_thirdFreqLabel->setStyleSheet("border: none;");
        thirdBox->addWidget(thirdHeader);
        thirdBox->addWidget(m_thirdNoteLabel);
        thirdBox->addWidget(m_thirdFreqLabel);

        bottomRowLayout->addWidget(m_secondBoxWidget, 1);
        bottomRowLayout->addWidget(glContainer, 3);
        bottomRowLayout->addWidget(m_thirdBoxWidget, 1);

        displayLayout->addLayout(bottomRowLayout, 0);
        mainLayout->addWidget(displayFrame, 1);

        rootLayout->addLayout(mainLayout, 1);

        // --- Status Bar ---
        m_statusBar = new QStatusBar(this);
        m_statusBar->setSizeGripEnabled(true);
        m_statusBar->showMessage("Ready — Guitar FFT Note Detector");

        m_coffeeBtn = new QPushButton("☕ Buy A coffee", this);
        m_coffeeBtn->setCursor(Qt::PointingHandCursor);
        m_coffeeBtn->setToolTip("Support Ghitara.com & AIurea-Music");
        updateCoffeeButtonStyle(true);

        connect(m_coffeeBtn, &QPushButton::clicked, this, &GuitarNoteDetectorDialog::onBuyCoffeeClicked);
        m_statusBar->addPermanentWidget(m_coffeeBtn);

        m_coffeeBlinkTimer = new QTimer(this);
        connect(m_coffeeBlinkTimer, &QTimer::timeout, this, [this]() {
            if (!m_coffeeClicked) {
                m_coffeeBlinkState = !m_coffeeBlinkState;
                updateCoffeeButtonStyle(m_coffeeBlinkState);
            }
        });
        m_coffeeBlinkTimer->start(550);

        rootLayout->addWidget(m_statusBar);
    }

    void updateCurtainToggleText() {
        if (!m_curtainToggleCheck) return;
        int lowHz = static_cast<int>(std::round(m_lowCutSpin->value()));
        int highHz = static_cast<int>(std::round(m_highCutSpin->value()));
        if (m_curtainToggleCheck->isChecked()) {
            m_curtainToggleCheck->setText(QString("COURTAIN (%1 Hz - %2 Hz)").arg(lowHz).arg(highHz));
        } else {
            m_curtainToggleCheck->setText(QString("FFT (%1 Hz - %2 Hz)").arg(lowHz).arg(highHz));
        }
    }

    void onPauseToggled(bool paused) {
        m_isPaused = paused;
        m_pauseToggleBtn->setText(paused ? "Unpause" : "Pause");
        if (paused) {
            if (m_fftTimer) m_fftTimer->stop();
            if (m_audioSource) m_audioSource->suspend();
            m_statusLabel->setText("Paused");
            if (m_statusBar) m_statusBar->showMessage("Capture Paused");
        } else {
            if (m_audioSource) {
                m_audioSource->resume();
            } else {
                restartAudioStream();
            }
            if (m_fftTimer) m_fftTimer->start(m_intervalSpin->value());
            QString activeTxt = QString("Active: %1 @ %2 Hz")
                                    .arg(m_deviceCombo->currentText())
                                    .arg(m_activeFormat.sampleRate());
            m_statusLabel->setText(activeTxt);
            if (m_statusBar) m_statusBar->showMessage(activeTxt);
        }
    }

    void updateCoffeeButtonStyle(bool highlight) {
        if (highlight) {
            m_coffeeBtn->setStyleSheet(R"(
                QPushButton {
                    background-color: #F59E0B;
                    color: #0F172A;
                    border: 1px solid #FDE68A;
                    border-radius: 5px;
                    padding: 2px 12px;
                    font-size: 11px;
                    font-weight: bold;
                }
                QPushButton:hover {
                    background-color: #FBBF24;
                }
            )");
        } else {
            m_coffeeBtn->setStyleSheet(R"(
                QPushButton {
                    background-color: #1E293B;
                    color: #FBBF24;
                    border: 1px solid #B45309;
                    border-radius: 5px;
                    padding: 2px 12px;
                    font-size: 11px;
                    font-weight: bold;
                }
                QPushButton:hover {
                    background-color: #334155;
                }
            )");
        }
    }

    void onBuyCoffeeClicked() {
        m_coffeeClicked = true;
        if (m_coffeeBlinkTimer) {
            m_coffeeBlinkTimer->stop();
        }
        updateCoffeeButtonStyle(false);
        QDesktopServices::openUrl(QUrl("https://www.paypal.com/ncp/payment/UY6RJK9AQ6HVC"));
    }

    void onShowAbout() {
        AboutNoteDetectorDialog dlg(this);
        dlg.exec();
    }

    // =========================================================================
    // Local QSettings Persistence & Presets
    // =========================================================================
    void saveSettingsLocally() {
        if (m_isLoadingSettings) return;
        QSettings settings("GuitarFFT", "GuitarNoteDetector");
        settings.setValue("deviceName", m_deviceCombo->currentText());
        settings.setValue("sampleRate", m_sampleRateCombo->currentText().toInt());
        settings.setValue("fftSize", m_fftSizeCombo->currentText().toInt());
        settings.setValue("zeroPadIdx", m_zeroPadCombo->currentIndex());
        settings.setValue("intervalMs", m_intervalSpin->value());
        settings.setValue("lowCut", m_lowCutSpin->value());
        settings.setValue("highCut", m_highCutSpin->value());
        settings.setValue("gate", m_gateSpin->value());
        settings.setValue("persistenceMs", m_persistenceCombo->currentData().toInt());
        settings.setValue("ignoreUnderMs", m_ignoreUnderCombo->currentData().toInt());
        settings.setValue("fretPersistenceMs", m_fretPersistenceCombo->currentData().toInt());
        settings.setValue("waveGain", m_waveGainSlider->value());
        settings.setValue("showSecondary", m_toggleHarmonicsBtn->isChecked());
        settings.setValue("curtainMode", m_curtainToggleCheck->isChecked());
    }

    void loadSettingsLocally() {
        m_isLoadingSettings = true;
        QSettings settings("GuitarFFT", "GuitarNoteDetector");

        QString savedDev = settings.value("deviceName").toString();
        if (!savedDev.isEmpty()) {
            int idx = m_deviceCombo->findText(savedDev);
            if (idx >= 0) m_deviceCombo->setCurrentIndex(idx);
        }

        int sr = settings.value("sampleRate", 44100).toInt();
        m_sampleRateCombo->setCurrentText(QString::number(sr));

        int fftSz = settings.value("fftSize", 4096).toInt();
        m_fftSizeCombo->setCurrentText(QString::number(fftSz));

        m_zeroPadCombo->setCurrentIndex(settings.value("zeroPadIdx", 1).toInt());
        m_intervalSpin->setValue(settings.value("intervalMs", 40).toInt());
        m_lowCutSpin->setValue(settings.value("lowCut", 70.0).toDouble());
        m_highCutSpin->setValue(settings.value("highCut", 1400.0).toDouble());
        m_gateSpin->setValue(settings.value("gate", 0.0040).toDouble());

        int persMs = settings.value("persistenceMs", 1400).toInt();
        int pIdx = m_persistenceCombo->findData(persMs);
        if (pIdx >= 0) m_persistenceCombo->setCurrentIndex(pIdx);

        int ignoreMs = settings.value("ignoreUnderMs", 150).toInt();
        int igIdx = m_ignoreUnderCombo->findData(ignoreMs);
        if (igIdx >= 0) m_ignoreUnderCombo->setCurrentIndex(igIdx);

        int fretPersMs = settings.value("fretPersistenceMs", 1500).toInt();
        int fpIdx = m_fretPersistenceCombo->findData(fretPersMs);
        if (fpIdx >= 0) m_fretPersistenceCombo->setCurrentIndex(fpIdx);
        if (m_fretboardWidget) {
            m_fretboardWidget->setFretPersistenceMs(m_fretPersistenceCombo->currentData().toInt());
        }

        int gainVal = settings.value("waveGain", 35).toInt();
        m_waveGainSlider->setValue(gainVal);
        if (m_glWaveform) {
            m_glWaveform->setGain(gainVal / 10.0f);
        }

        bool showSec = settings.value("showSecondary", true).toBool();
        m_toggleHarmonicsBtn->setChecked(showSec);
        toggleSecondaryNotes(showSec);

        bool curtainMode = settings.value("curtainMode", false).toBool();
        m_curtainToggleCheck->setChecked(curtainMode);
        if (m_glFFTCurtain) {
            m_glFFTCurtain->setCurtainMode(curtainMode);
        }

        m_isLoadingSettings = false;
    }

    QMap<QString, AppPreset> loadCustomPresets() const {
        QMap<QString, AppPreset> result;
        QSettings settings("GuitarFFT", "GuitarNoteDetector");
        QByteArray raw = settings.value("customPresetsJson").toByteArray();
        if (raw.isEmpty()) return result;

        QJsonObject root = QJsonDocument::fromJson(raw).object();
        for (auto it = root.begin(); it != root.end(); ++it) {
            QJsonObject o = it.value().toObject();
            AppPreset p;
            p.sampleRate        = o.value("sampleRate").toInt(44100);
            p.fftSize           = o.value("fftSize").toInt(4096);
            p.zeroPad           = o.value("zeroPad").toInt(2);
            p.interval          = o.value("interval").toInt(40);
            p.lowCut            = o.value("lowCut").toDouble(70.0);
            p.highCut           = o.value("highCut").toDouble(1400.0);
            p.gate              = o.value("gate").toDouble(0.0040);
            p.persistenceMs     = o.value("persistenceMs").toInt(1400);
            p.ignoreUnderMs     = o.value("ignoreUnderMs").toInt(150);
            p.fretPersistenceMs = o.value("fretPersistenceMs").toInt(1500);
            p.waveGain          = o.value("waveGain").toDouble(3.5);
            result[it.key()] = p;
        }
        return result;
    }

    void saveCustomPresets(const QMap<QString, AppPreset>& presets) {
        QJsonObject root;
        for (auto it = presets.begin(); it != presets.end(); ++it) {
            const AppPreset& p = it.value();
            QJsonObject o;
            o["sampleRate"]        = p.sampleRate;
            o["fftSize"]           = p.fftSize;
            o["zeroPad"]           = p.zeroPad;
            o["interval"]          = p.interval;
            o["lowCut"]            = p.lowCut;
            o["highCut"]           = p.highCut;
            o["gate"]              = p.gate;
            o["persistenceMs"]     = p.persistenceMs;
            o["ignoreUnderMs"]     = p.ignoreUnderMs;
            o["fretPersistenceMs"] = p.fretPersistenceMs;
            o["waveGain"]          = p.waveGain;
            root[it.key()] = o;
        }
        QSettings settings("GuitarFFT", "GuitarNoteDetector");
        settings.setValue("customPresetsJson", QJsonDocument(root).toJson(QJsonDocument::Compact));
    }

    void refreshPresetCombo(const QString& selectName = QString()) {
        m_presetCombo->blockSignals(true);
        m_presetCombo->clear();
        m_presetCombo->addItem("-- Select Local Preset --");

        for (auto it = m_builtInPresets.begin(); it != m_builtInPresets.end(); ++it) {
            m_presetCombo->addItem(it.key());
        }
        auto custom = loadCustomPresets();
        for (auto it = custom.begin(); it != custom.end(); ++it) {
            if (!m_builtInPresets.contains(it.key())) {
                m_presetCombo->addItem(it.key());
            }
        }
        if (!selectName.isEmpty()) {
            int idx = m_presetCombo->findText(selectName);
            if (idx >= 0) m_presetCombo->setCurrentIndex(idx);
        }
        m_presetCombo->blockSignals(false);
    }

    void onPresetSelected(int index) {
        if (index <= 0) return;
        QString name = m_presetCombo->currentText();
        AppPreset p;
        if (m_builtInPresets.contains(name)) {
            p = m_builtInPresets[name];
        } else {
            auto custom = loadCustomPresets();
            if (!custom.contains(name)) return;
            p = custom[name];
        }

        m_isLoadingSettings = true;
        m_sampleRateCombo->setCurrentText(QString::number(p.sampleRate));
        m_fftSizeCombo->setCurrentText(QString::number(p.fftSize));
        m_zeroPadCombo->setCurrentIndex(p.zeroPad == 4 ? 2 : (p.zeroPad == 2 ? 1 : 0));
        m_intervalSpin->setValue(p.interval);
        if (m_fftTimer && !m_isPaused) {
            m_fftTimer->setInterval(p.interval);
        }
        m_lowCutSpin->setValue(p.lowCut);
        m_highCutSpin->setValue(p.highCut);
        m_gateSpin->setValue(p.gate);

        int pIdx = m_persistenceCombo->findData(p.persistenceMs);
        if (pIdx >= 0) m_persistenceCombo->setCurrentIndex(pIdx);

        int igIdx = m_ignoreUnderCombo->findData(p.ignoreUnderMs);
        if (igIdx >= 0) m_ignoreUnderCombo->setCurrentIndex(igIdx);

        int fpIdx = m_fretPersistenceCombo->findData(p.fretPersistenceMs);
        if (fpIdx >= 0) m_fretPersistenceCombo->setCurrentIndex(fpIdx);
        if (m_fretboardWidget) {
            m_fretboardWidget->setFretPersistenceMs(m_fretPersistenceCombo->currentData().toInt());
        }

        int sliderVal = static_cast<int>(std::round(p.waveGain * 10.0));
        m_waveGainSlider->setValue(sliderVal);
        if (m_glWaveform) {
            m_glWaveform->setGain(static_cast<float>(p.waveGain));
        }
        m_isLoadingSettings = false;

        updateGranularityLabel();
        updateCurtainToggleText();
        saveSettingsLocally();
        restartAudioStream();
    }

    void onSavePresetClicked() {
        bool ok = false;
        QString name = QInputDialog::getText(this, "Save Local Preset",
                                             "Preset name:", QLineEdit::Normal, "", &ok).trimmed();
        if (!ok || name.isEmpty()) return;

        AppPreset p;
        p.sampleRate        = m_sampleRateCombo->currentText().toInt();
        p.fftSize           = m_fftSizeCombo->currentText().toInt();
        p.zeroPad           = getZeroPadFactor();
        p.interval          = m_intervalSpin->value();
        p.lowCut            = m_lowCutSpin->value();
        p.highCut           = m_highCutSpin->value();
        p.gate              = m_gateSpin->value();
        p.persistenceMs     = m_persistenceCombo->currentData().toInt();
        p.ignoreUnderMs     = m_ignoreUnderCombo->currentData().toInt();
        p.fretPersistenceMs = m_fretPersistenceCombo->currentData().toInt();
        p.waveGain          = m_waveGainSlider->value() / 10.0;

        auto custom = loadCustomPresets();
        custom[name] = p;
        saveCustomPresets(custom);
        refreshPresetCombo(name);
    }

    void onDeletePresetClicked() {
        QString name = m_presetCombo->currentText();
        if (m_presetCombo->currentIndex() <= 0) return;
        if (m_builtInPresets.contains(name)) {
            QMessageBox::information(this, "Preset", "Built-in presets cannot be deleted.");
            return;
        }
        auto custom = loadCustomPresets();
        custom.remove(name);
        saveCustomPresets(custom);
        refreshPresetCombo();
    }

    void populateAudioDevices() {
        m_deviceCombo->blockSignals(true);
        m_deviceCombo->clear();
        m_inputDevices = QMediaDevices::audioInputs();
        QAudioDevice defaultDev = QMediaDevices::defaultAudioInput();

        int defaultIdx = 0;
        for (int i = 0; i < m_inputDevices.size(); ++i) {
            m_deviceCombo->addItem(m_inputDevices[i].description(), i);
            if (m_inputDevices[i].id() == defaultDev.id()) {
                defaultIdx = i;
            }
        }
        if (!m_inputDevices.isEmpty()) {
            m_deviceCombo->setCurrentIndex(defaultIdx);
        }
        m_deviceCombo->blockSignals(false);
    }

    void updateGranularityLabel() {
        int sampleRate = m_sampleRateCombo->currentText().toInt();
        int fftSize = m_fftSizeCombo->currentText().toInt();
        int padFactor = getZeroPadFactor();
        int totalBins = fftSize * padFactor;
        double hzPerBin = static_cast<double>(sampleRate) / static_cast<double>(totalBins);
        double latencyMs = (static_cast<double>(fftSize) / static_cast<double>(sampleRate)) * 1000.0;

        m_granularityLabel->setText(
            QString("Bin Granularity: %1 Hz/bin  (Window: %2 ms)")
                .arg(hzPerBin, 0, 'f', 2)
                .arg(latencyMs, 0, 'f', 1));
    }

    int getZeroPadFactor() const {
        QString txt = m_zeroPadCombo->currentText();
        if (txt.startsWith("4x")) return 4;
        if (txt.startsWith("2x")) return 2;
        return 1;
    }

    void toggleSecondaryNotes(bool checked) {
        m_secondBoxWidget->setVisible(checked);
        m_thirdBoxWidget->setVisible(checked);
        m_toggleHarmonicsBtn->setText(checked ? "Hide 2nd & 3rd Notes" : "Show 2nd & 3rd Notes");
        saveSettingsLocally();
    }

    void stopAudioStream() {
        if (m_audioSource) {
            m_audioSource->stop();
            delete m_audioSource;
            m_audioSource = nullptr;
            m_audioDeviceIO = nullptr;
        }
        if (m_glWaveform) {
            m_glWaveform->updateSnapshot(m_ringBuffer, false);
        }
        if (m_glFFTCurtain) {
            m_glFFTCurtain->clearSpectrum();
        }
    }

    void restartAudioStream() {
        stopAudioStream();
        updateGranularityLabel();

        if (m_inputDevices.isEmpty()) {
            m_statusLabel->setText("No audio input devices found.");
            if (m_statusBar) m_statusBar->showMessage("No audio input devices found.");
            return;
        }

        int devIdx = m_deviceCombo->currentIndex();
        if (devIdx < 0 || devIdx >= m_inputDevices.size()) return;

        QAudioDevice device = m_inputDevices[devIdx];
        int sampleRate = m_sampleRateCombo->currentText().toInt();

        QAudioFormat format;
        format.setSampleRate(sampleRate);
        format.setChannelCount(1);
        format.setSampleFormat(QAudioFormat::Int16);

        if (!device.isFormatSupported(format)) {
            format = device.preferredFormat();
            m_sampleRateCombo->blockSignals(true);
            m_sampleRateCombo->setCurrentText(QString::number(format.sampleRate()));
            m_sampleRateCombo->blockSignals(false);
            updateGranularityLabel();
        }

        m_activeFormat = format;
        m_audioSource = new QAudioSource(device, format, this);
        m_audioDeviceIO = m_audioSource->start();

        if (m_audioDeviceIO) {
            connect(m_audioDeviceIO, &QIODevice::readyRead,
                    this, &GuitarNoteDetectorDialog::onAudioReadyRead);
            if (m_isPaused) {
                m_audioSource->suspend();
                m_statusLabel->setText("Paused");
                if (m_statusBar) m_statusBar->showMessage("Capture Paused");
            } else {
                QString statusTxt = QString("Active: %1 @ %2 Hz")
                                        .arg(device.description())
                                        .arg(format.sampleRate());
                m_statusLabel->setText(statusTxt);
                if (m_statusBar) m_statusBar->showMessage(statusTxt);
            }
        } else {
            m_statusLabel->setText("Failed to open audio stream.");
            if (m_statusBar) m_statusBar->showMessage("Failed to open audio stream.");
        }
    }

    void onAudioReadyRead() {
        if (!m_audioDeviceIO || m_isPaused) return;
        QByteArray data = m_audioDeviceIO->readAll();
        if (data.isEmpty()) return;

        std::vector<float> incoming;
        if (m_activeFormat.sampleFormat() == QAudioFormat::Int16) {
            const auto* samples = reinterpret_cast<const int16_t*>(data.constData());
            size_t count = data.size() / sizeof(int16_t);
            incoming.resize(count);
            for (size_t i = 0; i < count; ++i) {
                incoming[i] = static_cast<float>(samples[i]) / 32768.0f;
            }
        } else if (m_activeFormat.sampleFormat() == QAudioFormat::Float) {
            const auto* samples = reinterpret_cast<const float*>(data.constData());
            size_t count = data.size() / sizeof(float);
            incoming.assign(samples, samples + count);
        } else if (m_activeFormat.sampleFormat() == QAudioFormat::UInt8) {
            const auto* samples = reinterpret_cast<const uint8_t*>(data.constData());
            size_t count = data.size();
            incoming.resize(count);
            for (size_t i = 0; i < count; ++i) {
                incoming[i] = (static_cast<float>(samples[i]) - 128.0f) / 128.0f;
            }
        }

        if (incoming.empty()) return;

        size_t bufSize = m_ringBuffer.size();
        if (incoming.size() >= bufSize) {
            std::copy(incoming.end() - bufSize, incoming.end(), m_ringBuffer.begin());
        } else {
            std::move(m_ringBuffer.begin() + incoming.size(), m_ringBuffer.end(), m_ringBuffer.begin());
            std::copy(incoming.begin(), incoming.end(), m_ringBuffer.end() - incoming.size());
        }

        if (m_glWaveform) {
            m_glWaveform->updateSnapshot(m_ringBuffer, true);
        }
    }

    // Tracks continuous note duration; returns true only once lifetime >= ignoreUnderMs
    bool updateCandidateLifetime(CandidateTracker& tracker, const DetectedNote& note, qint64 nowMs, int ignoreUnderMs) {
        if (note.midi < 0) {
            tracker.midi = -1;
            tracker.firstSeenMs = 0;
            return false;
        }
        if (tracker.midi != note.midi) {
            tracker.midi = note.midi;
            tracker.firstSeenMs = nowMs;
        }
        return (nowMs - tracker.firstSeenMs) >= ignoreUnderMs;
    }

    void processFFT() {
        if (m_isPaused) return;
        int windowSize = m_fftSizeCombo->currentText().toInt();
        int padFactor = getZeroPadFactor();
        int fftLen = windowSize * padFactor;
        double sampleRate = static_cast<double>(m_activeFormat.sampleRate());
        int persistenceMs = m_persistenceCombo->currentData().toInt();
        int ignoreUnderMs = m_ignoreUnderCombo->currentData().toInt();
        if (sampleRate <= 0) return;

        std::vector<double> windowed(windowSize);
        size_t startIdx = m_ringBuffer.size() - windowSize;
        double sumSq = 0.0;

        for (int i = 0; i < windowSize; ++i) {
            double s = static_cast<double>(m_ringBuffer[startIdx + i]);
            sumSq += s * s;
            double hann = 0.5 * (1.0 - std::cos(2.0 * PI * i / (windowSize - 1)));
            windowed[i] = s * hann;
        }

        double rms = std::sqrt(sumSq / windowSize);
        if (rms < m_gateSpin->value()) {
            m_cand1.midi = -1;
            m_cand2.midi = -1;
            m_cand3.midi = -1;

            m_primaryNoteLabel->fadeOut(persistenceMs);
            m_secondNoteLabel->fadeOut(persistenceMs);
            m_thirdNoteLabel->fadeOut(persistenceMs);

            if (m_fretboardWidget) {
                m_fretboardWidget->releaseSustainedNotes(-1, -1, -1);
            }
            if (m_glFFTCurtain) {
                m_glFFTCurtain->clearSpectrum();
            }
            return;
        }

        std::vector<std::complex<double>> fftBuf(fftLen, {0.0, 0.0});
        for (int i = 0; i < windowSize; ++i) {
            fftBuf[i] = {windowed[i], 0.0};
        }

        computeFFT(fftBuf);

        int halfLen = fftLen / 2;
        std::vector<double> mag(halfLen);
        for (int i = 0; i < halfLen; ++i) {
            mag[i] = std::abs(fftBuf[i]);
        }

        double binWidth = sampleRate / static_cast<double>(fftLen);
        int minBin = std::max(1, static_cast<int>(std::floor(m_lowCutSpin->value() / binWidth)));
        int maxBin = std::min(halfLen - 2, static_cast<int>(std::ceil(m_highCutSpin->value() / binWidth)));

        if (minBin >= maxBin) return;

        if (m_glFFTCurtain) {
            m_glFFTCurtain->updateSpectrum(mag, minBin, maxBin, m_lowCutSpin->value(), m_highCutSpin->value());
        }

        struct Peak {
            int bin;
            double mag;
        };
        std::vector<Peak> peaks;
        for (int i = minBin; i <= maxBin; ++i) {
            if (mag[i] > mag[i - 1] && mag[i] >= mag[i + 1]) {
                peaks.push_back({i, mag[i]});
            }
        }

        if (peaks.empty()) {
            m_cand1.midi = -1;
            m_cand2.midi = -1;
            m_cand3.midi = -1;

            m_primaryNoteLabel->fadeOut(persistenceMs);
            m_secondNoteLabel->fadeOut(persistenceMs);
            m_thirdNoteLabel->fadeOut(persistenceMs);
            if (m_fretboardWidget) {
                m_fretboardWidget->releaseSustainedNotes(-1, -1, -1);
            }
            return;
        }

        std::sort(peaks.begin(), peaks.end(), [](const Peak& a, const Peak& b) {
            return a.mag > b.mag;
        });

        std::vector<DetectedNote> topNotes;
        int minBinSeparation = std::max(2, static_cast<int>(15.0 / binWidth));

        for (const auto& p : peaks) {
            bool tooClose = false;
            for (const auto& accepted : topNotes) {
                double acceptedBin = accepted.freq / binWidth;
                if (std::abs(p.bin - acceptedBin) < minBinSeparation) {
                    tooClose = true;
                    break;
                }
            }
            if (tooClose) continue;

            double alpha = mag[p.bin - 1];
            double beta  = mag[p.bin];
            double gamma = mag[p.bin + 1];
            double denom = (alpha - 2.0 * beta + gamma);
            double delta = (std::abs(denom) > 1e-12) ? 0.5 * (alpha - gamma) / denom : 0.0;

            double exactFreq = (p.bin + delta) * binWidth;
            DetectedNote candNote = freqToNote(exactFreq, p.mag);

            // Filter peaks to selected fretboard range if a rectangular selection is active
            if (m_fretboardWidget && m_fretboardWidget->hasSelection()) {
                if (!m_fretboardWidget->isMidiInSelectedRange(candNote.midi)) {
                    continue;
                }
            }

            topNotes.push_back(candNote);
            if (topNotes.size() == 3) break;
        }

        if (topNotes.empty()) {
            m_cand1.midi = -1;
            m_cand2.midi = -1;
            m_cand3.midi = -1;

            m_primaryNoteLabel->fadeOut(persistenceMs);
            m_secondNoteLabel->fadeOut(persistenceMs);
            m_thirdNoteLabel->fadeOut(persistenceMs);
            if (m_fretboardWidget) {
                m_fretboardWidget->releaseSustainedNotes(-1, -1, -1);
            }
            return;
        }

        qint64 nowMs = m_noteLifetimeClock.elapsed();
        int activeFretMidi1 = -1;
        int activeFretMidi2 = -1;
        int activeFretMidi3 = -1;

        // Primary Note
        const auto& p1 = topNotes[0];
        if (p1.name != m_primaryNoteLabel->activeNote()) {
            m_primaryNoteLabel->flashAndHold(p1.name);
        } else {
            m_primaryNoteLabel->holdNote(p1.name);
        }

        QString sign = (p1.cents >= 0.0) ? "+" : "";
        m_primaryFreqLabel->setText(
            QString("%1 Hz  |  %2%3 cents")
                .arg(p1.freq, 0, 'f', 1)
                .arg(sign)
                .arg(p1.cents, 0, 'f', 0));

        if (updateCandidateLifetime(m_cand1, p1, nowMs, ignoreUnderMs)) {
            activeFretMidi1 = p1.midi;
            if (m_fretboardWidget) {
                m_fretboardWidget->triggerNote(p1.midi, p1.name, 0);
            }
        }

        // Secondary & Tertiary Notes
        if (m_toggleHarmonicsBtn->isChecked()) {
            if (topNotes.size() >= 2) {
                const auto& p2 = topNotes[1];
                if (p2.name != m_secondNoteLabel->activeNote()) {
                    m_secondNoteLabel->flashAndHold(p2.name);
                } else {
                    m_secondNoteLabel->holdNote(p2.name);
                }
                m_secondFreqLabel->setText(QString("%1 Hz").arg(p2.freq, 0, 'f', 1));

                if (updateCandidateLifetime(m_cand2, p2, nowMs, ignoreUnderMs)) {
                    activeFretMidi2 = p2.midi;
                    if (m_fretboardWidget) {
                        m_fretboardWidget->triggerNote(p2.midi, p2.name, 1);
                    }
                }
            } else {
                m_cand2.midi = -1;
                m_secondNoteLabel->fadeOut(persistenceMs);
            }

            if (topNotes.size() >= 3) {
                const auto& p3 = topNotes[2];
                if (p3.name != m_thirdNoteLabel->activeNote()) {
                    m_thirdNoteLabel->flashAndHold(p3.name);
                } else {
                    m_thirdNoteLabel->holdNote(p3.name);
                }
                m_thirdFreqLabel->setText(QString("%1 Hz").arg(p3.freq, 0, 'f', 1));

                if (updateCandidateLifetime(m_cand3, p3, nowMs, ignoreUnderMs)) {
                    activeFretMidi3 = p3.midi;
                    if (m_fretboardWidget) {
                        m_fretboardWidget->triggerNote(p3.midi, p3.name, 2);
                    }
                }
            } else {
                m_cand3.midi = -1;
                m_thirdNoteLabel->fadeOut(persistenceMs);
            }
        } else {
            m_cand2.midi = -1;
            m_cand3.midi = -1;
        }

        if (m_fretboardWidget) {
            m_fretboardWidget->releaseSustainedNotes(activeFretMidi1, activeFretMidi2, activeFretMidi3);
        }
    }

private:
    QComboBox* m_presetCombo = nullptr;
    QComboBox* m_deviceCombo = nullptr;
    QComboBox* m_sampleRateCombo = nullptr;
    QComboBox* m_fftSizeCombo = nullptr;
    QComboBox* m_zeroPadCombo = nullptr;
    QSpinBox* m_intervalSpin = nullptr;
    QDoubleSpinBox* m_lowCutSpin = nullptr;
    QDoubleSpinBox* m_highCutSpin = nullptr;
    QDoubleSpinBox* m_gateSpin = nullptr;
    QComboBox* m_persistenceCombo = nullptr;
    QComboBox* m_fretPersistenceCombo = nullptr;
    QComboBox* m_ignoreUnderCombo = nullptr;
    QLabel* m_granularityLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QPushButton* m_pauseToggleBtn = nullptr;
    QCheckBox* m_curtainToggleCheck = nullptr;

    FretboardWidget* m_fretboardWidget = nullptr;
    QPushButton* m_toggleHarmonicsBtn = nullptr;
    PersistentNoteLabel* m_primaryNoteLabel = nullptr;
    QLabel* m_primaryFreqLabel = nullptr;

    QFrame* m_secondBoxWidget = nullptr;
    PersistentNoteLabel* m_secondNoteLabel = nullptr;
    QLabel* m_secondFreqLabel = nullptr;

    OpenGLFFTCurtainWidget* m_glFFTCurtain = nullptr;
    OpenGLWaveformWidget* m_glWaveform = nullptr;
    QSlider* m_waveGainSlider = nullptr;

    QFrame* m_thirdBoxWidget = nullptr;
    PersistentNoteLabel* m_thirdNoteLabel = nullptr;
    QLabel* m_thirdFreqLabel = nullptr;

    QStatusBar* m_statusBar = nullptr;
    QPushButton* m_coffeeBtn = nullptr;
    QTimer* m_coffeeBlinkTimer = nullptr;
    bool m_coffeeBlinkState = true;
    bool m_coffeeClicked = false;
    bool m_isPaused = false;

    QList<QAudioDevice> m_inputDevices;
    QAudioFormat m_activeFormat;
    QAudioSource* m_audioSource = nullptr;
    QIODevice* m_audioDeviceIO = nullptr;
    QTimer* m_fftTimer = nullptr;

    QElapsedTimer m_noteLifetimeClock;
    CandidateTracker m_cand1;
    CandidateTracker m_cand2;
    CandidateTracker m_cand3;

    std::vector<float> m_ringBuffer;
    QMap<QString, AppPreset> m_builtInPresets;
    bool m_isLoadingSettings = false;
};

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setWindowIcon(createAppIcon());

    GuitarNoteDetectorDialog dialog;
    dialog.show();
    return app.exec();
}
