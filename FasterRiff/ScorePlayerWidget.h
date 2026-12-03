#ifndef SCOREPLAYERWIDGET_H
#define SCOREPLAYERWIDGET_H

#include "ScoreDocument.h"
#include "AudioSynthEngine.h"
#include "CustomWidgets.h"

#include <QWidget>
#include <QTimer>
#include <QElapsedTimer>
#include <QPushButton>
#include <QComboBox>
#include <QSlider>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QScrollArea>

class ScoreCanvasWidget : public QWidget {
    Q_OBJECT
public:
    explicit ScoreCanvasWidget(QWidget* parent = nullptr);

    void setDocument(const ScoreDocument& doc);
    void setPlayheadTime(double timeSec);

    bool hasSelection() const { return hasSelection_; }
    double selectionStartSec() const { return selStartSec_; }
    double selectionEndSec() const { return selEndSec_; }
    void clearSelection();

    double timeToX(double timeSec) const;
    double xToTime(double x) const;

signals:
    void selectionChanged(bool active, double startSec, double endSec);
    void seekRequested(double timeSec);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    static constexpr double LEFT_MARGIN = 64.0;
    static constexpr double RIGHT_MARGIN = 36.0;
    static constexpr double PIXELS_PER_SECOND = 140.0;

    ScoreDocument doc_;
    double playheadSec_ = 0.0;

    bool hasSelection_ = false;
    double selStartSec_ = 0.0;
    double selEndSec_ = 0.0;

    bool isDragging_ = false;
    double dragAnchorSec_ = 0.0;
    double dragCurrentSec_ = 0.0;

    void paintMidiStaff(QPainter& p);
    void paintGuitarProTab(QPainter& p);
    void paintSelectionAndCursor(QPainter& p, double topY, double bottomY);
};

class ScorePlayerTab : public QWidget {
    Q_OBJECT
public:
    explicit ScorePlayerTab(AudioSynthEngine* synth, QWidget* parent = nullptr);

    void setInstrument(const QString& instrument) { instrument_ = instrument; }
    void stopPlayback();

private slots:
    void onLoadClicked();
    void onTrackChanged(int index);
    void onPlayClicked();
    void onPauseClicked();
    void onStopClicked();
    void onTick();

private:
    AudioSynthEngine* synth_ = nullptr;
    QString instrument_ = "classic_guitar";
    ScoreDocument doc_;

    bool isPlaying_ = false;
    bool isPaused_ = false;
    double speed_ = 1.0;          // 0.1 to 1.0
    double currentPosSec_ = 0.0;  // Stored start/playhead position in seconds
    size_t nextNoteIdx_ = 0;

    QTimer* animTimer_ = nullptr;
    QElapsedTimer frameClock_;
    qint64 lastFrameMs_ = 0;

    // Top controls
    QPushButton* loadFileBtn_ = nullptr;
    QLabel* fileTitleLabel_ = nullptr;
    QPushButton* playBtn_ = nullptr;
    QPushButton* pauseBtn_ = nullptr;
    QPushButton* stopBtn_ = nullptr;
    QPushButton* repeatBtn_ = nullptr;
    QSlider* speedSlider_ = nullptr;
    QDoubleSpinBox* speedSpin_ = nullptr;
    QPushButton* clearSelBtn_ = nullptr;
    QLabel* timeStatusLabel_ = nullptr;

    // Instrument / Track selector above staff
    QLabel* trackHeaderLabel_ = nullptr;
    QComboBox* trackCombo_ = nullptr;

    // Staff / Tabs Viewport
    QScrollArea* scrollArea_ = nullptr;
    ScoreCanvasWidget* canvas_ = nullptr;

    // Fretboard below the staff
    FretboardWidget* fretboard_ = nullptr;
    QLabel* activeNotesLabel_ = nullptr;

    void startFrom(double startSec);
    void seekTo(double timeSec);
    void syncNextNoteIndex(double timeSec);
    void updateFretboardAtTime(double timeSec);
    void ensurePlayheadVisible();
    void updateTimeLabel();
};

#endif // SCOREPLAYERWIDGET_H
