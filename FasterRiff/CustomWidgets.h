#ifndef CUSTOMWIDGETS_H
#define CUSTOMWIDGETS_H

#include "MusicTheory.h"
#include <QWidget>
#include <QTimer>
#include <QElapsedTimer>
#include <QPointF>
#include <vector>
#include <utility>

class DualRangeSlider : public QWidget {
    Q_OBJECT
public:
    explicit DualRangeSlider(int minVal = 30, int maxVal = 400, QWidget* parent = nullptr);

    int lowerValue() const { return low_; }
    int higherValue() const { return high_; }

    void setValues(int low, int high);
    void setCurrentBpmMarker(int bpm);

signals:
    void rangeChanged(int low, int high);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    int min_;
    int max_;
    int low_;
    int high_;
    int currentBpm_;
    int activeHandle_ = 0;

    void updateFromMouseX(double mx);
};

class FretboardWidget : public QWidget {
    Q_OBJECT
public:
    explicit FretboardWidget(QWidget* parent = nullptr);

    void setScaleState(int rootKey, const std::vector<int>& intervals);
    void setHideNotes(bool hide);
    void setAddNotesMode(bool addMode);
    void setViewRiffNotes(bool view);
    void setRiffNotes(const std::vector<RiffNote>& notes);

    void setActiveNote(int stringIdx, int fret);
    void clearActiveNote();
    void blinkNotes(const std::vector<RiffNote>& notes);

    void clearSelection();
    void setSelection(const FretSelection& sel);
    bool hasSelection() const { return hasSelection_; }
    FretSelection selection() const { return selection_; }
    bool isNoteInScale(int midi) const;

signals:
    void singleFretClicked(int stringIdx, int fret);
    void addNoteRequested(int stringIdx, int fret);
    void removeNoteRequested(int stringIdx, int fret);
    void regionSelected(const FretSelection& sel);
    void selectionChanged(bool active, const FretSelection& sel);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    int rootKey_ = 7;
    std::vector<int> scaleIntervals_ = {0, 3, 5, 7, 10};
    bool hideNotes_ = false;
    bool addNotesMode_ = false;
    bool viewRiffNotes_ = false;
    std::vector<std::pair<int, int>> riffNoteCoords_;

    bool hasSelection_ = false;
    FretSelection selection_;

    bool isDragging_ = false;
    QPointF dragStartPx_;
    int dragStartS_ = 0, dragStartF_ = 0;
    int dragCurS_ = 0, dragCurF_ = 0;

    bool hasActiveNote_ = false;
    int activeString_ = 0;
    int activeFret_ = 0;
    qint64 pluckTimeMs_ = 0;

    std::vector<std::pair<int, int>> blinkingNotes_;
    QTimer animTimer_;
    QElapsedTimer clock_;

    std::pair<int, int> gridCoordsFromPos(const QPointF& pos) const;
};

class TablatureWidget : public QWidget {
    Q_OBJECT
public:
    explicit TablatureWidget(QWidget* parent = nullptr);

    void setRiff(const std::vector<RiffNote>& riff, int rootKey, const std::vector<int>& intervals);
    void setActiveStep(int stepIdx);
    void setAddNotesMode(bool enabled);
    void setStatusMessage(const QString& msg);
    double stepX(int index) const;

signals:
    void tabAddNoteClicked(int stringIdx);
    void tabRemoveNoteClicked(int noteIndex);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    std::vector<RiffNote> riff_;
    std::vector<double> stepPositionsX_;
    int rootKey_ = 7;
    std::vector<int> scaleIntervals_ = {0, 3, 5, 7, 10};
    int activeStep_ = -1;
    bool addNotesMode_ = false;
    QString statusMsg_ = "Click \"Generate Riff\", pick a pattern/solo, or drag a region on the fretboard.";

    bool isNoteInScale(int midi) const;
    void recomputeLayout();
};


class NoteHintOverlay : public QWidget {
    Q_OBJECT
public:
    explicit NoteHintOverlay(QWidget* parent = nullptr);

    void setHintEnabled(bool enabled);
    void flashNote(const QString& noteName);
    void clear();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    bool hintEnabled_ = false;
    QString currentNote_;
    qint64 flashStartMs_ = 0;
    QTimer fadeTimer_;
    QElapsedTimer clock_;
};

#endif // CUSTOMWIDGETS_H
