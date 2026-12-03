#include "CustomWidgets.h"

#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QLinearGradient>
#include <cmath>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

DualRangeSlider::DualRangeSlider(int minVal, int maxVal, QWidget* parent)
    : QWidget(parent), min_(minVal), max_(maxVal), low_(80), high_(140), currentBpm_(80) {
    setMinimumHeight(34);
    setCursor(Qt::PointingHandCursor);
}

void DualRangeSlider::setValues(int low, int high) {
    low_ = std::clamp(low, min_, max_ - 5);
    high_ = std::clamp(high, low_ + 5, max_);
    update();
}

void DualRangeSlider::setCurrentBpmMarker(int bpm) {
    currentBpm_ = std::clamp(bpm, min_, max_);
    update();
}

void DualRangeSlider::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const double pad = 12.0;
    const double trackY = height() / 2.0;
    const double trackW = width() - 2.0 * pad;

    auto valToX = [&](int v) {
        return pad + (static_cast<double>(v - min_) / (max_ - min_)) * trackW;
    };

    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#334155"));
    p.drawRoundedRect(QRectF(pad, trackY - 2.0, trackW, 4.0), 2.0, 2.0);

    double xLow = valToX(low_);
    double xHigh = valToX(high_);
    QLinearGradient grad(xLow, 0, xHigh, 0);
    grad.setColorAt(0.0, isEnabled() ? QColor("#10b981") : QColor("#64748b"));
    grad.setColorAt(1.0, isEnabled() ? QColor("#f59e0b") : QColor("#64748b"));
    p.setBrush(grad);
    p.drawRoundedRect(QRectF(xLow, trackY - 2.0, std::max(1.0, xHigh - xLow), 4.0), 2.0, 2.0);

    double xCur = valToX(currentBpm_);
    p.setPen(QPen(QColor("#38bdf8"), 2.0));
    p.drawLine(QPointF(xCur, trackY - 8.0), QPointF(xCur, trackY + 8.0));

    p.setPen(QPen(Qt::white, 2.0));
    p.setBrush(isEnabled() ? QColor("#10b981") : QColor("#64748b"));
    p.drawEllipse(QPointF(xLow, trackY), 7.0, 7.0);

    p.setBrush(isEnabled() ? QColor("#f59e0b") : QColor("#64748b"));
    p.drawEllipse(QPointF(xHigh, trackY), 7.0, 7.0);
}

void DualRangeSlider::mousePressEvent(QMouseEvent* e) {
    if (!isEnabled() || e->button() != Qt::LeftButton) return;
    const double pad = 12.0;
    const double trackW = width() - 2.0 * pad;
    auto valToX = [&](int v) {
        return pad + (static_cast<double>(v - min_) / (max_ - min_)) * trackW;
    };
    double xLow = valToX(low_);
    double xHigh = valToX(high_);
    double mx = e->position().x();

    activeHandle_ = (std::abs(mx - xLow) <= std::abs(mx - xHigh)) ? 1 : 2;
    updateFromMouseX(mx);
}

void DualRangeSlider::mouseMoveEvent(QMouseEvent* e) {
    if (!isEnabled() || activeHandle_ == 0) return;
    updateFromMouseX(e->position().x());
}

void DualRangeSlider::mouseReleaseEvent(QMouseEvent*) {
    activeHandle_ = 0;
}

void DualRangeSlider::updateFromMouseX(double mx) {
    const double pad = 12.0;
    const double trackW = std::max(1.0, width() - 2.0 * pad);
    double ratio = std::clamp((mx - pad) / trackW, 0.0, 1.0);
    int val = static_cast<int>(std::round(min_ + ratio * (max_ - min_)));

    if (activeHandle_ == 1) {
        low_ = std::clamp(val, min_, high_ - 5);
    } else if (activeHandle_ == 2) {
        high_ = std::clamp(val, low_ + 5, max_);
    }
    update();
    emit rangeChanged(low_, high_);
}

FretboardWidget::FretboardWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(940, 182);
    setMaximumHeight(182);
    setCursor(Qt::CrossCursor);

    animTimer_.setInterval(16);
    connect(&animTimer_, &QTimer::timeout, this, [this]() {
        if (!hasActiveNote_ && blinkingNotes_.empty()) {
            animTimer_.stop();
        }
        update();
    });
    clock_.start();
}

void FretboardWidget::setScaleState(int rootKey, const std::vector<int>& intervals) {
    rootKey_ = rootKey;
    scaleIntervals_ = intervals;
    update();
}

void FretboardWidget::setHideNotes(bool hide) {
    hideNotes_ = hide;
    update();
}

void FretboardWidget::setAddNotesMode(bool addMode) {
    addNotesMode_ = addMode;
    setCursor(addMode ? Qt::PointingHandCursor : Qt::CrossCursor);
    update();
}

void FretboardWidget::setViewRiffNotes(bool view) {
    viewRiffNotes_ = view;
    update();
}

void FretboardWidget::setRiffNotes(const std::vector<RiffNote>& notes) {
    riffNoteCoords_.clear();
    for (const auto& n : notes) {
        riffNoteCoords_.push_back({n.stringIdx, n.fret});
    }
    update();
}

void FretboardWidget::setActiveNote(int stringIdx, int fret) {
    hasActiveNote_ = true;
    activeString_ = stringIdx;
    activeFret_ = fret;
    pluckTimeMs_ = clock_.elapsed();
    if (!animTimer_.isActive()) animTimer_.start();
    update();
}

void FretboardWidget::clearActiveNote() {
    hasActiveNote_ = false;
    update();
}

void FretboardWidget::blinkNotes(const std::vector<RiffNote>& notes) {
    blinkingNotes_.clear();
    for (const auto& n : notes) {
        bool exists = false;
        for (const auto& b : blinkingNotes_) {
            if (b.first == n.stringIdx && b.second == n.fret) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            blinkingNotes_.push_back({n.stringIdx, n.fret});
        }
    }
    if (!blinkingNotes_.empty()) {
        if (!animTimer_.isActive()) animTimer_.start();
        QTimer::singleShot(1000, this, [this]() {
            blinkingNotes_.clear();
            update();
        });
    }
    update();
}

void FretboardWidget::clearSelection() {
    hasSelection_ = false;
    isDragging_ = false;
    update();
    emit selectionChanged(false, selection_);
}

void FretboardWidget::setSelection(const FretSelection& sel) {
    selection_.minString = std::clamp(std::min(sel.minString, sel.maxString), 0, NUM_STRINGS - 1);
    selection_.maxString = std::clamp(std::max(sel.minString, sel.maxString), 0, NUM_STRINGS - 1);
    selection_.minFret = std::clamp(std::min(sel.minFret, sel.maxFret), 0, NUM_FRETS);
    selection_.maxFret = std::clamp(std::max(sel.minFret, sel.maxFret), 0, NUM_FRETS);
    hasSelection_ = true;
    isDragging_ = false;
    update();
    emit selectionChanged(true, selection_);
}

bool FretboardWidget::isNoteInScale(int midi) const {
    int pitchClass = midi % 12;
    int rel = (pitchClass - rootKey_ + 12) % 12;
    return std::find(scaleIntervals_.begin(), scaleIntervals_.end(), rel) != scaleIntervals_.end();
}

void FretboardWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const double padLeft = 44.0;
    const double padRight = 22.0;
    const double padTop = 30.0;
    const double padBottom = 34.0;
    const double boardLeft = padLeft;
    const double boardRight = width() - padRight;
    const double boardTop = padTop;
    const double boardBottom = height() - padBottom;
    const double fretWidth = (boardRight - boardLeft) / NUM_FRETS;
    const double stringSpacing = (boardBottom - boardTop) / (NUM_STRINGS - 1);

    auto getFretCenterX = [&](int fret) -> double {
        if (fret == 0) return padLeft - 17.0;
        return padLeft + (fret - 0.5) * fretWidth;
    };
    auto getStringY = [&](int s) -> double {
        return padTop + s * stringSpacing;
    };

    p.fillRect(rect(), QColor("#1c140d"));

    QLinearGradient woodGrad(0, boardTop, 0, boardBottom);
    woodGrad.setColorAt(0.0, QColor("#2a1d13"));
    woodGrad.setColorAt(0.5, QColor("#362518"));
    woodGrad.setColorAt(1.0, QColor("#23170f"));
    p.fillRect(QRectF(boardLeft, boardTop - 6.0, boardRight - boardLeft, (boardBottom - boardTop) + 12.0), woodGrad);

    p.setBrush(QColor("#7f1d1d"));
    p.setPen(QPen(QColor("#991b1b"), 1.5));
    double midY = (boardTop + boardBottom) / 2.0;
    for (int fret : INLAY_FRETS) {
        double x = getFretCenterX(fret);
        if (fret == 12) {
            p.drawEllipse(QPointF(x, midY - stringSpacing * 1.2), 4.5, 4.5);
            p.drawEllipse(QPointF(x, midY + stringSpacing * 1.2), 4.5, 4.5);
        } else {
            p.drawEllipse(QPointF(x, midY), 4.5, 4.5);
        }
    }

    for (int f = 0; f <= NUM_FRETS; ++f) {
        double x = boardLeft + f * fretWidth;
        if (f == 0) {
            p.setPen(QPen(QColor("#e2e8f0"), 4.0));
        } else {
            p.setPen(QPen(QColor("#475569"), 1.5));
        }
        p.drawLine(QPointF(x, boardTop - 6.0), QPointF(x, boardBottom + 6.0));

        bool highlighted = std::find(HIGHLIGHT_FRET_NUMBERS.begin(), HIGHLIGHT_FRET_NUMBERS.end(), f) != HIGHLIGHT_FRET_NUMBERS.end();
        p.setPen(f == 0 ? QColor("#94a3b8") : (highlighted ? QColor("#fca5a5") : QColor("#64748b")));
        QFont font("Inter", highlighted || f == 0 ? 9 : 8);
        font.setBold(highlighted || f == 0);
        p.setFont(font);
        double fx = getFretCenterX(f);
        p.drawText(QRectF(fx - 14.0, boardBottom + 8.0, 28.0, 16.0), Qt::AlignCenter, QString::number(f));
    }

    FretSelection box;
    bool drawBox = false;
    if (isDragging_) {
        box.minString = std::min(dragStartS_, dragCurS_);
        box.maxString = std::max(dragStartS_, dragCurS_);
        box.minFret = std::min(dragStartF_, dragCurF_);
        box.maxFret = std::max(dragStartF_, dragCurF_);
        drawBox = true;
    } else if (hasSelection_) {
        box = selection_;
        drawBox = true;
    }

    if (drawBox) {
        double x1 = (box.minFret == 0) ? (boardLeft - 30.0) : (boardLeft + (box.minFret - 1) * fretWidth);
        double x2 = (box.maxFret == 0) ? (boardLeft - 4.0) : (boardLeft + box.maxFret * fretWidth);
        double y1 = getStringY(box.minString) - stringSpacing * 0.45;
        double y2 = getStringY(box.maxString) + stringSpacing * 0.45;

        p.fillRect(QRectF(x1, y1, x2 - x1, y2 - y1), QColor(245, 158, 11, 42));
        QPen dashPen(QColor("#f59e0b"), 1.5, Qt::DashLine);
        p.setPen(dashPen);
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(x1, y1, x2 - x1, y2 - y1));
    }

    qint64 nowMs = clock_.elapsed();
    double elapsedPluck = hasActiveNote_ ? static_cast<double>(nowMs - pluckTimeMs_) : 0.0;

    for (int s = 0; s < NUM_STRINGS; ++s) {
        double y = getStringY(s);
        bool isStrActive = hasActiveNote_ && (activeString_ == s);
        double baseThickness = 1.0 + (s * 0.3);

        if (isStrActive) {
            double decay = std::exp(-elapsedPluck / 220.0);
            double amplitude = (2.4 + s * 0.25) * decay;
            double phase = elapsedPluck * 0.085;
            double anchorX = (activeFret_ == 0) ? boardLeft : (boardLeft + activeFret_ * fretWidth);

            p.setPen(QPen(QColor("#34d399"), baseThickness + 1.0));
            p.drawLine(QPointF(boardLeft - 30.0, y), QPointF(anchorX, y));

            QPainterPath wave;
            wave.moveTo(anchorX, y);
            double span = std::max(1.0, boardRight - anchorX);
            int steps = std::max(24, static_cast<int>(span / 6.0));
            for (int i = 1; i <= steps; ++i) {
                double t = static_cast<double>(i) / steps;
                double xPos = anchorX + t * span;
                double env = std::sin(M_PI * t * 0.85);
                double yOff = std::sin(phase + t * M_PI * 3.0) * amplitude * env;
                wave.lineTo(xPos, y + yOff);
            }
            p.drawPath(wave);
        } else {
            p.setPen(QPen(s < 3 ? QColor("#94a3b8") : QColor("#b45309"), baseThickness));
            p.drawLine(QPointF(boardLeft - 30.0, y), QPointF(boardRight, y));
        }

        p.setPen(isStrActive ? QColor("#34d399") : QColor("#94a3b8"));
        QFont sFont("Monospace", 9, QFont::Bold);
        p.setFont(sFont);
        p.drawText(QRectF(2.0, y - 8.0, boardLeft - 36.0, 16.0), Qt::AlignRight | Qt::AlignVCenter, STRING_TUNING[s].name);
    }

    double blinkPulse = 0.5 + 0.5 * std::sin(nowMs / 70.0);

    for (int s = 0; s < NUM_STRINGS; ++s) {
        for (int f = 0; f <= NUM_FRETS; ++f) {
            int midi = STRING_TUNING[s].midi + f;
            bool isPlaying = hasActiveNote_ && (activeString_ == s) && (activeFret_ == f);
            bool isBlinking = false;
            for (const auto& b : blinkingNotes_) {
                if (b.first == s && b.second == f) {
                    isBlinking = true;
                    break;
                }
            }

            bool isInRiff = false;
            if (viewRiffNotes_) {
                for (const auto& rn : riffNoteCoords_) {
                    if (rn.first == s && rn.second == f) {
                        isInRiff = true;
                        break;
                    }
                }
            }

            bool inScale = isNoteInScale(midi);
            bool isGuide = !isPlaying && !isBlinking && !isInRiff;

            if (isGuide && hideNotes_) continue;
            if (!inScale && !isPlaying && !isBlinking && !isInRiff) continue;

            bool isRoot = (midi % 12) == rootKey_;
            bool inSel = !drawBox || (s >= box.minString && s <= box.maxString && f >= box.minFret && f <= box.maxFret);

            double x = getFretCenterX(f);
            double y = getStringY(s);
            double radius = isPlaying ? 10.0
                          : (isBlinking ? (8.5 + blinkPulse * 1.5)
                          : (isInRiff ? 8.5 : (isRoot ? 7.8 : 7.0)));

            QColor fillCol, strokeCol, textCol;

            if (isPlaying) {
                fillCol = QColor("#fde047"); strokeCol = Qt::white; textCol = QColor("#0f172a");
            } else if (isBlinking) {
                fillCol = (blinkPulse > 0.45) ? QColor("#fbbf24") : QColor("#f59e0b");
                strokeCol = Qt::white; textCol = QColor("#022c22");
            } else if (isInRiff) {
                fillCol = QColor("#22c55e");
                strokeCol = QColor("#bbf7d0");
                textCol = QColor("#022c22");
            } else if (!inSel) {
                fillCol = QColor(15, 23, 42, 185); strokeCol = QColor("#323c4a"); textCol = QColor("#465161");
            } else if (isRoot) {
                fillCol = QColor("#ab6e08"); strokeCol = QColor("#b2aa87"); textCol = QColor("#0a101d");
            } else {
                fillCol = QColor("#151d29"); strokeCol = QColor("#ab6e08"); textCol = QColor("#aeb0b2");
            }

            p.setBrush(fillCol);
            p.setPen(QPen(strokeCol, (isPlaying || isBlinking || isInRiff) ? 2.0 : 1.3));
            p.drawEllipse(QPointF(x, y), radius, radius);

            p.setPen(textCol);
            QFont nFont("Inter", (isPlaying || isBlinking || isInRiff) ? 8 : 7, QFont::Bold);
            p.setFont(nFont);
            p.drawText(QRectF(x - 12.0, y - 9.0, 24.0, 18.0), Qt::AlignCenter, NOTE_NAMES[midi % 12]);
        }
    }
}

void FretboardWidget::mousePressEvent(QMouseEvent* e) {
    auto [s, f] = gridCoordsFromPos(e->position());
    if (addNotesMode_) {
        if (e->button() == Qt::LeftButton) emit addNoteRequested(s, f);
        else if (e->button() == Qt::RightButton) emit removeNoteRequested(s, f);
        return;
    }

    if (e->button() == Qt::LeftButton) {
        isDragging_ = true;
        dragStartPx_ = e->position();
        dragStartS_ = dragCurS_ = s;
        dragStartF_ = dragCurF_ = f;
        update();
    }
}

void FretboardWidget::mouseMoveEvent(QMouseEvent* e) {
    if (!isDragging_) return;
    auto [s, f] = gridCoordsFromPos(e->position());
    dragCurS_ = s;
    dragCurF_ = f;
    update();
}

void FretboardWidget::mouseReleaseEvent(QMouseEvent* e) {
    if (!isDragging_ || e->button() != Qt::LeftButton) return;
    auto [s, f] = gridCoordsFromPos(e->position());
    dragCurS_ = s;
    dragCurF_ = f;

    double distPx = std::hypot(e->position().x() - dragStartPx_.x(), e->position().y() - dragStartPx_.y());
    isDragging_ = false;

    int minS = std::min(dragStartS_, dragCurS_);
    int maxS = std::max(dragStartS_, dragCurS_);
    int minF = std::min(dragStartF_, dragCurF_);
    int maxF = std::max(dragStartF_, dragCurF_);

    if (distPx < 6.0 && minS == maxS && minF == maxF) {
        hasSelection_ = false;
        update();
        emit selectionChanged(false, selection_);
        emit singleFretClicked(dragStartS_, dragStartF_);
    } else {
        hasSelection_ = true;
        selection_ = {minS, maxS, minF, maxF};
        update();
        emit selectionChanged(true, selection_);
        emit regionSelected(selection_);
    }
}

std::pair<int, int> FretboardWidget::gridCoordsFromPos(const QPointF& pos) const {
    const double padLeft = 44.0;
    const double padRight = 22.0;
    const double padTop = 30.0;
    const double padBottom = 34.0;
    const double fretWidth = (width() - padLeft - padRight) / NUM_FRETS;
    const double stringSpacing = (height() - padTop - padBottom) / (NUM_STRINGS - 1);

    int s = static_cast<int>(std::round((pos.y() - padTop) / stringSpacing));
    s = std::clamp(s, 0, NUM_STRINGS - 1);

    int f = (pos.x() < padLeft) ? 0 : (static_cast<int>(std::floor((pos.x() - padLeft) / fretWidth)) + 1);
    f = std::clamp(f, 0, NUM_FRETS);
    return {s, f};
}

TablatureWidget::TablatureWidget(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(140);
    setMaximumHeight(140);
    setMinimumWidth(900);
}

void TablatureWidget::setRiff(const std::vector<RiffNote>& riff, int rootKey, const std::vector<int>& intervals) {
    riff_ = riff;
    rootKey_ = rootKey;
    scaleIntervals_ = intervals;
    recomputeLayout();
    update();
}

void TablatureWidget::setActiveStep(int stepIdx) {
    activeStep_ = stepIdx;
    update();
}

void TablatureWidget::setAddNotesMode(bool enabled) {
    addNotesMode_ = enabled;
    setCursor(enabled ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void TablatureWidget::setStatusMessage(const QString& msg) {
    statusMsg_ = msg;
    update();
}

double TablatureWidget::stepX(int index) const {
    if (index >= 0 && index < static_cast<int>(stepPositionsX_.size())) {
        return stepPositionsX_[index];
    }
    return 0.0;
}

bool TablatureWidget::isNoteInScale(int midi) const {
    int rel = ((midi % 12) - rootKey_ + 12) % 12;
    return std::find(scaleIntervals_.begin(), scaleIntervals_.end(), rel) != scaleIntervals_.end();
}

void TablatureWidget::recomputeLayout() {
    stepPositionsX_.clear();
    double curX = 66.0;
    for (size_t i = 0; i < riff_.size(); ++i) {
        stepPositionsX_.push_back(curX);
        curX += (riff_[i].duration > 0.5) ? 50.0 : 36.0;
        if ((i + 1) % 8 == 0 && i + 1 < riff_.size()) {
            curX += 16.0;
        }
    }
    int reqWidth = std::max(900, static_cast<int>(curX + 40.0));
    setMinimumWidth(reqWidth);
    resize(reqWidth, height());
}

void TablatureWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor("#020617"));

    const double staffLeft = 42.0;
    const double staffRight = width() - 16.0;
    const double staffTop = 22.0;
    const double staffBottom = height() - 16.0;
    const double stringSpacing = (staffBottom - staffTop) / (NUM_STRINGS - 1);

    if (!riff_.empty()) {
        int numBars = static_cast<int>(std::ceil(riff_.size() / 8.0));
        for (int m = 0; m < numBars; ++m) {
            int startIdx = m * 8;
            int endIdx = std::min(static_cast<int>(riff_.size()) - 1, startIdx + 7);
            double xStart = (m == 0) ? staffLeft : (stepPositionsX_[startIdx] - 20.0);
            double xEnd = (endIdx == static_cast<int>(riff_.size()) - 1) ? staffRight : (stepPositionsX_[endIdx] + 22.0);

            if (m % 2 == 1) {
                p.fillRect(QRectF(xStart, staffTop - 8.0, xEnd - xStart, (staffBottom - staffTop) + 16.0),
                           QColor(30, 41, 59, 72));
            }
            p.setPen(QColor("#475569"));
            p.setFont(QFont("Inter", 8, QFont::DemiBold));
            p.drawText(QPointF(xStart + 4.0, staffTop - 9.0), QString("Bar %1").arg(m + 1));
        }
    }

    for (int s = 0; s < NUM_STRINGS; ++s) {
        double y = staffTop + s * stringSpacing;
        p.setPen(QPen(QColor("#334155"), 1.15));
        p.drawLine(QPointF(staffLeft, y), QPointF(staffRight, y));

        p.setPen(QColor("#94a3b8"));
        p.setFont(QFont("Monospace", 9, QFont::Bold));
        p.drawText(QRectF(4.0, y - 8.0, staffLeft - 14.0, 16.0), Qt::AlignRight | Qt::AlignVCenter, STRING_TUNING[s].name);
    }

    p.setPen(QPen(QColor("#64748b"), 2.0));
    p.drawLine(QPointF(staffLeft, staffTop), QPointF(staffLeft, staffBottom));
    p.setPen(QPen(QColor("#64748b"), 1.5));
    p.drawLine(QPointF(staffRight - 4.0, staffTop), QPointF(staffRight - 4.0, staffBottom));
    p.setPen(QPen(QColor("#64748b"), 3.0));
    p.drawLine(QPointF(staffRight, staffTop), QPointF(staffRight, staffBottom));

    if (riff_.empty()) {
        p.setPen(QColor("#64748b"));
        p.setFont(QFont("Inter", 10));
        p.drawText(QRectF(staffLeft, staffTop, staffRight - staffLeft, staffBottom - staffTop),
                   Qt::AlignCenter, statusMsg_);
        return;
    }

    p.setPen(QPen(QColor("#475569"), 1.5));
    for (size_t idx = 7; idx + 1 < riff_.size(); idx += 8) {
        double barX = (stepPositionsX_[idx] + stepPositionsX_[idx + 1]) / 2.0;
        p.drawLine(QPointF(barX, staffTop), QPointF(barX, staffBottom));
    }

    if (activeStep_ >= 0 && activeStep_ < static_cast<int>(stepPositionsX_.size())) {
        double cx = stepPositionsX_[activeStep_];
        QLinearGradient beam(cx - 12.0, 0, cx + 12.0, 0);
        beam.setColorAt(0.0, QColor(251, 191, 36, 0));
        beam.setColorAt(0.5, QColor(251, 191, 36, 55));
        beam.setColorAt(1.0, QColor(251, 191, 36, 0));
        p.fillRect(QRectF(cx - 12.0, staffTop - 10.0, 24.0, (staffBottom - staffTop) + 20.0), beam);

        p.setPen(QPen(QColor("#fbbf24"), 2.0));
        p.drawLine(QPointF(cx, staffTop - 10.0), QPointF(cx, staffBottom + 10.0));
    }

    for (size_t i = 0; i < riff_.size(); ++i) {
        const auto& note = riff_[i];
        double x = stepPositionsX_[i];
        double y = staffTop + note.stringIdx * stringSpacing;
        bool isPlaying = (static_cast<int>(i) == activeStep_);
        bool inScale = isNoteInScale(note.midi);
        bool isRoot = (note.midi % 12) == rootKey_;

        QString fretStr = QString::number(note.fret);
        double pillW = fretStr.length() > 1 ? 22.0 : 18.0;
        double pillH = 15.0;

        QColor bg, border, fg;
        if (isPlaying && !inScale) {
            bg = QColor("#ef4444"); border = Qt::white; fg = Qt::white;
        } else if (isPlaying) {
            bg = QColor("#34d399"); border = Qt::white; fg = QColor("#022c22");
        } else if (!inScale) {
            bg = QColor("#450a0a"); border = QColor("#ef4444"); fg = QColor("#fca5a5");
        } else if (isRoot) {
            bg = QColor("#1e293b"); border = QColor("#d97706"); fg = QColor("#fbbf24");
        } else {
            bg = QColor("#090d16"); border = QColor("#334155"); fg = QColor("#e2e8f0");
        }

        p.setBrush(bg);
        p.setPen(QPen(border, isPlaying ? 1.5 : 1.1));
        p.drawRoundedRect(QRectF(x - pillW / 2.0, y - pillH / 2.0, pillW, pillH), 4.0, 4.0);

        p.setPen(fg);
        p.setFont(QFont("Monospace", 9, QFont::Bold));
        p.drawText(QRectF(x - pillW / 2.0, y - pillH / 2.0, pillW, pillH), Qt::AlignCenter, fretStr);
    }
}

void TablatureWidget::mousePressEvent(QMouseEvent* e) {
    if (!addNotesMode_) return;
    const double staffTop = 22.0;
    const double staffBottom = height() - 16.0;
    const double stringSpacing = (staffBottom - staffTop) / (NUM_STRINGS - 1);

    if (e->button() == Qt::LeftButton) {
        int s = static_cast<int>(std::round((e->position().y() - staffTop) / stringSpacing));
        s = std::clamp(s, 0, NUM_STRINGS - 1);
        emit tabAddNoteClicked(s);
    } else if (e->button() == Qt::RightButton) {
        for (size_t i = 0; i < riff_.size(); ++i) {
            double nx = stepPositionsX_[i];
            double ny = staffTop + riff_[i].stringIdx * stringSpacing;
            if (std::abs(e->position().x() - nx) <= 14.0 && std::abs(e->position().y() - ny) <= 12.0) {
                emit tabRemoveNoteClicked(static_cast<int>(i));
                break;
            }
        }
    }
}

NoteHintOverlay::NoteHintOverlay(QWidget* parent) : QWidget(parent) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setFixedSize(136, 76);
    hide();

    clock_.start();
    fadeTimer_.setInterval(16);
    connect(&fadeTimer_, &QTimer::timeout, this, [this]() {
        if (clock_.elapsed() - flashStartMs_ > 650) {
            fadeTimer_.stop();
            currentNote_.clear();
            hide();
        } else {
            update();
        }
    });
}

void NoteHintOverlay::setHintEnabled(bool enabled) {
    hintEnabled_ = enabled;
    if (!hintEnabled_) {
        clear();
    }
}

void NoteHintOverlay::flashNote(const QString& noteName) {
    if (!hintEnabled_ || noteName.isEmpty()) return;
    currentNote_ = noteName;
    flashStartMs_ = clock_.elapsed();
    show();
    raise();
    if (!fadeTimer_.isActive()) fadeTimer_.start();
    update();
}

void NoteHintOverlay::clear() {
    fadeTimer_.stop();
    currentNote_.clear();
    hide();
}

void NoteHintOverlay::paintEvent(QPaintEvent*) {
    if (!hintEnabled_ || currentNote_.isEmpty()) return;

    qint64 elapsed = clock_.elapsed() - flashStartMs_;
    const double totalMs = 650.0;
    if (elapsed >= totalMs) return;

    double alpha = 1.0;
    double scale = 1.0;
    if (elapsed < 110.0) {
        double t = elapsed / 110.0;
        scale = 1.16 - 0.16 * t;
    } else {
        double t = (elapsed - 110.0) / (totalMs - 110.0);
        alpha = std::clamp(1.0 - t * t, 0.0, 1.0);
    }

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setOpacity(alpha);

    QPointF center(width() / 2.0, height() / 2.0);
    p.translate(center);
    p.scale(scale, scale);
    p.translate(-center);

    QRectF box(4.0, 4.0, width() - 8.0, height() - 8.0);
    p.setBrush(QColor(2, 6, 23, 225));
    p.setPen(QPen(QColor("#34d399"), 2.0));
    p.drawRoundedRect(box, 12.0, 12.0);

    QString baseLetter = currentNote_.left(1);
    QString accidental;
    if (currentNote_.size() > 1) {
        QChar acc = currentNote_[1];
        if (acc == '#') accidental = QString::fromUtf8("♯");
        else if (acc == 'b') accidental = QString::fromUtf8("♭");
        else accidental = QString(acc);
    }

    int basePt = std::max(10, parentWidget() ? parentWidget()->font().pointSize() : 11);
    QFont mainFont("Inter", basePt * 3, QFont::Black);
    QFontMetrics fmMain(mainFont);
    int mainW = fmMain.horizontalAdvance(baseLetter);

    QFont accFont("Inter", static_cast<int>(basePt * 1.55), QFont::Bold);
    QFontMetrics fmAcc(accFont);
    int accW = accidental.isEmpty() ? 0 : fmAcc.horizontalAdvance(accidental);

    double totalW = mainW + accW;
    double startX = (width() - totalW) / 2.0 - (accidental.isEmpty() ? 0.0 : 2.0);

    p.setFont(mainFont);
    p.setPen(QColor("#34d399"));
    QRectF mainRect(startX, 2.0, mainW + 4.0, height() - 4.0);
    p.drawText(mainRect, Qt::AlignLeft | Qt::AlignVCenter, baseLetter);

    if (!accidental.isEmpty()) {
        p.setFont(accFont);
        p.setPen(QColor("#fbbf24"));
        QRectF accRect(startX + mainW - 1.0, 8.0, accW + 8.0, height() * 0.45);
        p.drawText(accRect, Qt::AlignLeft | Qt::AlignTop, accidental);
    }
}
