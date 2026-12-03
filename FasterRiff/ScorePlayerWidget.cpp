#include "ScorePlayerWidget.h"
#include "MusicTheory.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QPainter>
#include <QMouseEvent>
#include <QFileDialog>
#include <QMessageBox>
#include <QScrollBar>
#include <cmath>
#include <algorithm>

// ============================================================================
// ScoreCanvasWidget
// ============================================================================

ScoreCanvasWidget::ScoreCanvasWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(1100, 290);
    setCursor(Qt::IBeamCursor);
}

void ScoreCanvasWidget::setDocument(const ScoreDocument& doc) {
    doc_ = doc;
    playheadSec_ = 0.0;
    hasSelection_ = false;
    isDragging_ = false;

    int reqWidth = std::max(1100, static_cast<int>(LEFT_MARGIN + RIGHT_MARGIN + doc_.totalDurationSec * PIXELS_PER_SECOND));
    setMinimumWidth(reqWidth);
    resize(reqWidth, height());
    update();
}

void ScoreCanvasWidget::setPlayheadTime(double timeSec) {
    playheadSec_ = timeSec;
    update();
}

void ScoreCanvasWidget::clearSelection() {
    hasSelection_ = false;
    isDragging_ = false;
    update();
    emit selectionChanged(false, 0.0, 0.0);
}

double ScoreCanvasWidget::timeToX(double timeSec) const {
    return LEFT_MARGIN + std::max(0.0, timeSec) * PIXELS_PER_SECOND;
}

double ScoreCanvasWidget::xToTime(double x) const {
    double maxT = std::max(0.0, doc_.totalDurationSec);
    return std::clamp((x - LEFT_MARGIN) / PIXELS_PER_SECOND, 0.0, maxT);
}

void ScoreCanvasWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor("#020617"));

    if (!doc_.isValid()) {
        p.setPen(QColor("#64748b"));
        p.setFont(QFont("Inter", 11, QFont::DemiBold));
        p.drawText(rect(), Qt::AlignCenter,
                   "Click \"📂 Load MIDI / Guitar Pro\" above to open a .mid, .midi, .gp, .gp3, .gp4, or .gp5 file.\n"
                   "Click anywhere on the staff to set the start position, or drag to select a loop portion.");
        return;
    }

    if (doc_.mode == ScoreDocument::Mode::MidiStaff) {
        paintMidiStaff(p);
    } else if (doc_.mode == ScoreDocument::Mode::GuitarProTab) {
        paintGuitarProTab(p);
    }
}

void ScoreCanvasWidget::paintMidiStaff(QPainter& p) {
    const double trebleTop = 48.0;
    const double lineGap = 11.0;
    const double trebleBottom = trebleTop + 4.0 * lineGap;
    const double bassTop = trebleBottom + 42.0;
    const double bassBottom = bassTop + 4.0 * lineGap;
    const double rightX = static_cast<double>(width()) - RIGHT_MARGIN;

    for (size_t m = 0; m < doc_.measureStartTimes.size(); ++m) {
        double x1 = timeToX(doc_.measureStartTimes[m]);
        double x2 = (m + 1 < doc_.measureStartTimes.size())
                    ? timeToX(doc_.measureStartTimes[m + 1])
                    : rightX;
        if (m % 2 == 1) {
            p.fillRect(QRectF(x1, trebleTop - 16.0, x2 - x1, (bassBottom - trebleTop) + 32.0),
                       QColor(30, 41, 59, 65));
        }
        p.setPen(QPen(QColor("#334155"), 1.2));
        p.drawLine(QPointF(x1, trebleTop), QPointF(x1, bassBottom));

        p.setPen(QColor("#64748b"));
        p.setFont(QFont("Inter", 8, QFont::Bold));
        p.drawText(QPointF(x1 + 4.0, trebleTop - 20.0), QString::number(m + 1));
    }

    p.setPen(QPen(QColor("#475569"), 1.1));
    for (int i = 0; i < 5; ++i) {
        double yt = trebleTop + i * lineGap;
        double yb = bassTop + i * lineGap;
        p.drawLine(QPointF(LEFT_MARGIN - 36.0, yt), QPointF(rightX, yt));
        p.drawLine(QPointF(LEFT_MARGIN - 36.0, yb), QPointF(rightX, yb));
    }

    p.setPen(QPen(QColor("#94a3b8"), 2.2));
    p.drawLine(QPointF(LEFT_MARGIN - 36.0, trebleTop), QPointF(LEFT_MARGIN - 36.0, bassBottom));

    p.setPen(QColor("#fbbf24"));
    p.setFont(QFont("Serif", 26, QFont::Bold));
    p.drawText(QRectF(LEFT_MARGIN - 34.0, trebleTop - 6.0, 28.0, 52.0), Qt::AlignCenter, "𝄞");
    p.drawText(QRectF(LEFT_MARGIN - 34.0, bassTop - 4.0, 28.0, 48.0), Qt::AlignCenter, "𝄢");

    static const int DIATONIC_INDEX[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
    static const bool IS_SHARP[12]      = {false, true, false, true, false, false, true, false, true, false, true, false};

    auto midiToStaffY = [&](int midi, bool& isTreble) -> double {
        int octave = (midi / 12) - 1;
        int pc = midi % 12;
        int diatonic = octave * 7 + DIATONIC_INDEX[pc];
        if (midi >= 60) {
            isTreble = true;
            int stepsFromE4 = diatonic - 30;
            return trebleBottom - stepsFromE4 * (lineGap * 0.5);
        } else {
            isTreble = false;
            int stepsFromA3 = diatonic - 26;
            return bassTop - stepsFromA3 * (lineGap * 0.5);
        }
    };

    for (const auto& n : doc_.notes) {
        double x = timeToX(n.startSec);
        double w = std::max(8.0, n.durationSec * PIXELS_PER_SECOND - 3.0);
        bool isTreble = true;
        double y = midiToStaffY(n.midi, isTreble);
        bool isActive = (playheadSec_ >= n.startSec && playheadSec_ <= n.startSec + n.durationSec);

        if (n.midi == 60 || n.midi == 61) {
            p.setPen(QPen(QColor("#64748b"), 1.2));
            p.drawLine(QPointF(x - 8.0, y), QPointF(x + 8.0, y));
        }

        p.setPen(Qt::NoPen);
        p.setBrush(isActive ? QColor(52, 211, 153, 95) : QColor(56, 189, 248, 45));
        p.drawRoundedRect(QRectF(x, y - 3.0, w, 6.0), 3.0, 3.0);

        if (IS_SHARP[n.midi % 12]) {
            p.setPen(isActive ? QColor("#34d399") : QColor("#fbbf24"));
            p.setFont(QFont("Inter", 9, QFont::Bold));
            p.drawText(QPointF(x - 13.0, y + 4.0), "♯");
        }

        p.setBrush(isActive ? QColor("#34d399") : QColor("#38bdf8"));
        p.setPen(QPen(isActive ? Qt::white : QColor("#0284c7"), 1.2));
        p.drawEllipse(QPointF(x, y), 5.2, 4.0);

        p.setPen(QPen(isActive ? QColor("#34d399") : QColor("#94a3b8"), 1.3));
        if ((isTreble && n.midi >= 71) || (!isTreble && n.midi >= 50)) {
            p.drawLine(QPointF(x - 4.5, y), QPointF(x - 4.5, y + 24.0));
        } else {
            p.drawLine(QPointF(x + 4.5, y), QPointF(x + 4.5, y - 24.0));
        }
    }

    paintSelectionAndCursor(p, trebleTop - 24.0, bassBottom + 20.0);
}

void ScoreCanvasWidget::paintGuitarProTab(QPainter& p) {
    const double tabTop = 42.0;
    const double stringGap = 26.0;
    const double tabBottom = tabTop + 5.0 * stringGap;
    const double rightX = static_cast<double>(width()) - RIGHT_MARGIN;

    for (size_t m = 0; m < doc_.measureStartTimes.size(); ++m) {
        double x1 = timeToX(doc_.measureStartTimes[m]);
        double x2 = (m + 1 < doc_.measureStartTimes.size())
                    ? timeToX(doc_.measureStartTimes[m + 1])
                    : rightX;
        if (m % 2 == 1) {
            p.fillRect(QRectF(x1, tabTop - 12.0, x2 - x1, (tabBottom - tabTop) + 24.0),
                       QColor(30, 41, 59, 65));
        }
        p.setPen(QPen(QColor("#475569"), 1.3));
        p.drawLine(QPointF(x1, tabTop), QPointF(x1, tabBottom));

        p.setPen(QColor("#94a3b8"));
        p.setFont(QFont("Inter", 8, QFont::Bold));
        p.drawText(QPointF(x1 + 4.0, tabTop - 16.0), QString("Bar %1").arg(m + 1));
    }

    for (int s = 0; s < 6; ++s) {
        double y = tabTop + s * stringGap;
        p.setPen(QPen(QColor("#334155"), 1.2 + s * 0.15));
        p.drawLine(QPointF(LEFT_MARGIN - 24.0, y), QPointF(rightX, y));

        p.setPen(QColor("#94a3b8"));
        p.setFont(QFont("Monospace", 10, QFont::Bold));
        p.drawText(QRectF(8.0, y - 9.0, LEFT_MARGIN - 38.0, 18.0),
                   Qt::AlignRight | Qt::AlignVCenter, STRING_TUNING[s].name);
    }

    for (const auto& n : doc_.notes) {
        int s = std::clamp(n.stringIdx, 0, 5);
        double x = timeToX(n.startSec);
        double y = tabTop + s * stringGap;
        bool isActive = (playheadSec_ >= n.startSec && playheadSec_ <= n.startSec + n.durationSec);

        QString fretStr = QString::number(std::max(0, n.fret));
        double pillW = fretStr.length() > 1 ? 24.0 : 20.0;
        double pillH = 18.0;

        p.setBrush(isActive ? QColor("#34d399") : QColor("#0f172a"));
        p.setPen(QPen(isActive ? Qt::white : QColor("#f59e0b"), isActive ? 1.8 : 1.2));
        p.drawRoundedRect(QRectF(x - pillW / 2.0, y - pillH / 2.0, pillW, pillH), 4.0, 4.0);

        p.setPen(isActive ? QColor("#022c22") : QColor("#fbbf24"));
        p.setFont(QFont("Monospace", 9, QFont::Bold));
        p.drawText(QRectF(x - pillW / 2.0, y - pillH / 2.0, pillW, pillH), Qt::AlignCenter, fretStr);
    }

    paintSelectionAndCursor(p, tabTop - 22.0, tabBottom + 18.0);
}

void ScoreCanvasWidget::paintSelectionAndCursor(QPainter& p, double topY, double bottomY) {
    double s0 = 0.0;
    double s1 = 0.0;
    bool drawSel = false;
    if (isDragging_) {
        s0 = std::min(dragAnchorSec_, dragCurrentSec_);
        s1 = std::max(dragAnchorSec_, dragCurrentSec_);
        drawSel = true;
    } else if (hasSelection_) {
        s0 = selStartSec_;
        s1 = selEndSec_;
        drawSel = true;
    }

    if (drawSel && (s1 - s0) > 0.01) {
        double x1 = timeToX(s0);
        double x2 = timeToX(s1);
        p.fillRect(QRectF(x1, topY, x2 - x1, bottomY - topY), QColor(245, 158, 11, 45));
        p.setPen(QPen(QColor("#f59e0b"), 1.6, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(x1, topY, x2 - x1, bottomY - topY));
    }

    double cx = timeToX(playheadSec_);
    QLinearGradient glow(cx - 14.0, 0, cx + 14.0, 0);
    glow.setColorAt(0.0, QColor(52, 211, 153, 0));
    glow.setColorAt(0.5, QColor(52, 211, 153, 75));
    glow.setColorAt(1.0, QColor(52, 211, 153, 0));
    p.fillRect(QRectF(cx - 14.0, topY, 28.0, bottomY - topY), glow);

    p.setPen(QPen(QColor("#34d399"), 2.2));
    p.drawLine(QPointF(cx, topY), QPointF(cx, bottomY));
}

void ScoreCanvasWidget::mousePressEvent(QMouseEvent* e) {
    if (!doc_.isValid() || e->button() != Qt::LeftButton) return;
    isDragging_ = true;
    dragAnchorSec_ = xToTime(e->position().x());
    dragCurrentSec_ = dragAnchorSec_;
    update();
}

void ScoreCanvasWidget::mouseMoveEvent(QMouseEvent* e) {
    if (!isDragging_) return;
    dragCurrentSec_ = xToTime(e->position().x());
    update();
}

void ScoreCanvasWidget::mouseReleaseEvent(QMouseEvent* e) {
    if (!isDragging_ || e->button() != Qt::LeftButton) return;
    dragCurrentSec_ = xToTime(e->position().x());
    isDragging_ = false;

    double a = std::min(dragAnchorSec_, dragCurrentSec_);
    double b = std::max(dragAnchorSec_, dragCurrentSec_);

    if ((b - a) < 0.08) {
        hasSelection_ = false;
        playheadSec_ = a;
        update();
        emit selectionChanged(false, 0.0, 0.0);
        emit seekRequested(a);
    } else {
        hasSelection_ = true;
        selStartSec_ = a;
        selEndSec_ = b;
        playheadSec_ = selStartSec_;
        update();
        emit selectionChanged(true, selStartSec_, selEndSec_);
    }
}

// ============================================================================
// ScorePlayerTab
// ============================================================================

ScorePlayerTab::ScorePlayerTab(AudioSynthEngine* synth, QWidget* parent)
    : QWidget(parent), synth_(synth) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(12, 10, 12, 10);
    rootLayout->setSpacing(10);

    // 1. Top Transport & Controls Card
    auto* topCard = new QFrame();
    topCard->setObjectName("Card");
    auto* topLayout = new QHBoxLayout(topCard);
    topLayout->setContentsMargins(12, 10, 12, 10);
    topLayout->setSpacing(10);

    loadFileBtn_ = new QPushButton("📂 Load MIDI / Guitar Pro");
    loadFileBtn_->setObjectName("AmberPrimary");
    loadFileBtn_->setFixedHeight(32);
    topLayout->addWidget(loadFileBtn_);

    fileTitleLabel_ = new QLabel("No file loaded");
    fileTitleLabel_->setStyleSheet("color:#94a3b8; font-weight:700; font-size:12px;");
    topLayout->addWidget(fileTitleLabel_);

    topLayout->addStretch();

    playBtn_ = new QPushButton("▶ Play");
    playBtn_->setObjectName("EmeraldPrimary");
    playBtn_->setFixedHeight(32);
    playBtn_->setEnabled(false);
    topLayout->addWidget(playBtn_);

    pauseBtn_ = new QPushButton("⏸ Pause");
    pauseBtn_->setFixedHeight(32);
    pauseBtn_->setEnabled(false);
    topLayout->addWidget(pauseBtn_);

    stopBtn_ = new QPushButton("■ Stop");
    stopBtn_->setFixedHeight(32);
    stopBtn_->setEnabled(false);
    topLayout->addWidget(stopBtn_);

    repeatBtn_ = new QPushButton("🔁 Repeat");
    repeatBtn_->setObjectName("EmeraldToggle");
    repeatBtn_->setCheckable(true);
    repeatBtn_->setFixedHeight(32);
    topLayout->addWidget(repeatBtn_);

    auto* speedLbl = new QLabel("SPEED:");
    speedLbl->setObjectName("FieldLabel");
    topLayout->addWidget(speedLbl);

    speedSlider_ = new QSlider(Qt::Horizontal);
    speedSlider_->setRange(10, 100);
    speedSlider_->setValue(100);
    speedSlider_->setFixedWidth(120);
    topLayout->addWidget(speedSlider_);

    speedSpin_ = new QDoubleSpinBox();
    speedSpin_->setRange(0.10, 1.00);
    speedSpin_->setSingleStep(0.05);
    speedSpin_->setDecimals(2);
    speedSpin_->setSuffix("x");
    speedSpin_->setValue(1.00);
    topLayout->addWidget(speedSpin_);

    clearSelBtn_ = new QPushButton("✕ Clear Selection");
    clearSelBtn_->setObjectName("DangerBtn");
    clearSelBtn_->setFixedHeight(32);
    clearSelBtn_->setVisible(false);
    topLayout->addWidget(clearSelBtn_);

    timeStatusLabel_ = new QLabel("00:00.0 / 00:00.0");
    timeStatusLabel_->setStyleSheet("background:#020617; color:#38bdf8; border:1px solid #1e293b; border-radius:6px; padding:4px 8px; font-weight:700;");
    topLayout->addWidget(timeStatusLabel_);

    rootLayout->addWidget(topCard);

    // 2. Staff / Tabs Viewport Card
    auto* viewCard = new QFrame();
    viewCard->setObjectName("Card");
    auto* viewLayout = new QVBoxLayout(viewCard);
    viewLayout->setContentsMargins(10, 8, 10, 10);
    viewLayout->setSpacing(6);

    // Instrument / Track selector bar directly above the staff
    auto* staffHeaderBar = new QHBoxLayout();
    trackHeaderLabel_ = new QLabel("INSTRUMENT / TRACK:");
    trackHeaderLabel_->setObjectName("FieldLabel");
    staffHeaderBar->addWidget(trackHeaderLabel_);

    trackCombo_ = new QComboBox();
    trackCombo_->setMinimumWidth(240);
    trackCombo_->setEnabled(false);
    trackCombo_->addItem("Default Track");
    staffHeaderBar->addWidget(trackCombo_);
    staffHeaderBar->addStretch();

    trackHeaderLabel_->setVisible(false);
    trackCombo_->setVisible(false);
    viewLayout->addLayout(staffHeaderBar);

    scrollArea_ = new QScrollArea();
    scrollArea_->setWidgetResizable(true);
    scrollArea_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea_->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea_->setStyleSheet("background:#020617; border:1px solid #1e293b; border-radius:6px;");

    canvas_ = new ScoreCanvasWidget();
    scrollArea_->setWidget(canvas_);
    viewLayout->addWidget(scrollArea_);

    rootLayout->addWidget(viewCard, 1);

    // 3. Fretboard Card below the staff
    auto* fretCard = new QFrame();
    fretCard->setObjectName("Card");
    auto* fretLayout = new QVBoxLayout(fretCard);
    fretLayout->setContentsMargins(12, 8, 12, 8);
    fretLayout->setSpacing(6);

    auto* fretHeader = new QHBoxLayout();
    auto* fretTitle = new QLabel("Live Fretboard Position (0–22)");
    fretTitle->setObjectName("SectionTitle");
    fretHeader->addWidget(fretTitle);

    activeNotesLabel_ = new QLabel("Click on the staff to set start position, then press Play.");
    activeNotesLabel_->setStyleSheet("color:#94a3b8; font-size:11px; font-weight:600;");
    fretHeader->addWidget(activeNotesLabel_);
    fretHeader->addStretch();

    auto* tuningLbl = new QLabel("Standard Tuning: E - A - D - G - B - e");
    tuningLbl->setStyleSheet("color:#94a3b8; font-size:11px;");
    fretHeader->addWidget(tuningLbl);
    fretLayout->addLayout(fretHeader);

    fretboard_ = new FretboardWidget();
    fretboard_->setHideNotes(true);
    fretLayout->addWidget(fretboard_);

    rootLayout->addWidget(fretCard);

    animTimer_ = new QTimer(this);
    animTimer_->setInterval(16);

    connect(loadFileBtn_, &QPushButton::clicked, this, &ScorePlayerTab::onLoadClicked);
    connect(trackCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ScorePlayerTab::onTrackChanged);
    connect(playBtn_, &QPushButton::clicked, this, &ScorePlayerTab::onPlayClicked);
    connect(pauseBtn_, &QPushButton::clicked, this, &ScorePlayerTab::onPauseClicked);
    connect(stopBtn_, &QPushButton::clicked, this, &ScorePlayerTab::onStopClicked);
    connect(animTimer_, &QTimer::timeout, this, &ScorePlayerTab::onTick);

    connect(speedSlider_, &QSlider::valueChanged, this, [this](int val) {
        speed_ = val / 100.0;
        speedSpin_->blockSignals(true);
        speedSpin_->setValue(speed_);
        speedSpin_->blockSignals(false);
    });

    connect(speedSpin_, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double val) {
        speed_ = val;
        speedSlider_->blockSignals(true);
        speedSlider_->setValue(static_cast<int>(std::round(val * 100.0)));
        speedSlider_->blockSignals(false);
    });

    connect(clearSelBtn_, &QPushButton::clicked, this, [this]() {
        canvas_->clearSelection();
    });

    connect(canvas_, &ScoreCanvasWidget::selectionChanged, this, [this](bool active, double startSec, double) {
        clearSelBtn_->setVisible(active);
        if (active) {
            currentPosSec_ = startSec;
            syncNextNoteIndex(currentPosSec_);
            updateFretboardAtTime(currentPosSec_);
            updateTimeLabel();
            if (isPlaying_) {
                startFrom(startSec);
            }
        }
    });

    connect(canvas_, &ScoreCanvasWidget::seekRequested, this, &ScorePlayerTab::seekTo);
}

void ScorePlayerTab::onLoadClicked() {
    QString path = QFileDialog::getOpenFileName(
        this,
        "Open MIDI or Guitar Pro File",
        QString(),
        "Music Scores (*.mid *.midi *.gp *.gp3 *.gp4 *.gp5 *.gpx);;MIDI Files (*.mid *.midi);;Guitar Pro Files (*.gp *.gp3 *.gp4 *.gp5 *.gpx);;All Files (*)"
    );
    if (path.isEmpty()) return;

    stopPlayback();

    ScoreDocument loaded;
    QString err;
    if (!ScoreFileLoader::loadFile(path, loaded, err)) {
        QMessageBox::warning(this, "Load Error", err);
        return;
    }

    doc_ = loaded;
    currentPosSec_ = 0.0;
    nextNoteIdx_ = 0;

    QString modeTag = (doc_.mode == ScoreDocument::Mode::MidiStaff) ? "MIDI Staff" : "Guitar Pro TAB";
    fileTitleLabel_->setText(QString("%1  [%2 • %3 BPM]").arg(doc_.title, modeTag).arg(std::round(doc_.bpm)));

    trackCombo_->blockSignals(true);
    trackCombo_->clear();
    for (size_t i = 0; i < doc_.tracks.size(); ++i) {
        QString label = doc_.tracks[i].name.isEmpty()
                        ? QString("Instrument %1").arg(i + 1)
                        : doc_.tracks[i].name;
        trackCombo_->addItem(QString("%1 (%2 notes)").arg(label).arg(doc_.tracks[i].notes.size()));
    }
    trackCombo_->setCurrentIndex(doc_.activeTrackIndex);
    bool hasMultiple = doc_.tracks.size() > 1;
    trackHeaderLabel_->setVisible(hasMultiple);
    trackCombo_->setVisible(hasMultiple);
    trackCombo_->setEnabled(hasMultiple);
    trackCombo_->blockSignals(false);

    canvas_->setDocument(doc_);
    scrollArea_->horizontalScrollBar()->setValue(0);

    fretboard_->clearActiveNote();
    updateFretboardAtTime(0.0);

    playBtn_->setEnabled(true);
    pauseBtn_->setEnabled(false);
    stopBtn_->setEnabled(false);
    clearSelBtn_->setVisible(false);
    updateTimeLabel();
}

void ScorePlayerTab::onTrackChanged(int index) {
    if (index < 0 || index >= static_cast<int>(doc_.tracks.size())) return;

    doc_.selectTrack(index);
    syncNextNoteIndex(currentPosSec_);

    double savedPos = currentPosSec_;
    canvas_->setDocument(doc_);
    canvas_->setPlayheadTime(savedPos);

    updateFretboardAtTime(savedPos);
    updateTimeLabel();
}

void ScorePlayerTab::onPlayClicked() {
    if (!doc_.isValid()) return;

    double startSec = currentPosSec_;
    if (canvas_->hasSelection()) {
        double s0 = canvas_->selectionStartSec();
        double s1 = canvas_->selectionEndSec();
        if (startSec < s0 || startSec >= s1) {
            startSec = s0;
        }
    } else if (startSec >= doc_.totalDurationSec) {
        startSec = 0.0;
    }

    startFrom(startSec);
}

void ScorePlayerTab::startFrom(double startSec) {
    currentPosSec_ = startSec;
    syncNextNoteIndex(startSec);
    isPlaying_ = true;
    isPaused_ = false;

    canvas_->setPlayheadTime(currentPosSec_);
    updateFretboardAtTime(currentPosSec_);
    ensurePlayheadVisible();
    updateTimeLabel();

    frameClock_.start();
    lastFrameMs_ = 0;
    animTimer_->start();

    playBtn_->setEnabled(false);
    pauseBtn_->setEnabled(true);
    stopBtn_->setEnabled(true);
}

void ScorePlayerTab::seekTo(double timeSec) {
    if (!doc_.isValid()) return;
    double clamped = std::clamp(timeSec, 0.0, doc_.totalDurationSec);

    if (isPlaying_) {
        startFrom(clamped);
    } else {
        isPaused_ = false;
        currentPosSec_ = clamped;
        syncNextNoteIndex(clamped);
        canvas_->setPlayheadTime(clamped);
        updateFretboardAtTime(clamped);
        updateTimeLabel();
    }
}

void ScorePlayerTab::onPauseClicked() {
    if (!isPlaying_) return;
    animTimer_->stop();
    isPlaying_ = false;
    isPaused_ = true;
    playBtn_->setEnabled(true);
    pauseBtn_->setEnabled(false);
}

void ScorePlayerTab::stopPlayback() {
    animTimer_->stop();
    isPlaying_ = false;
    isPaused_ = false;

    double resetSec = canvas_->hasSelection() ? canvas_->selectionStartSec() : 0.0;
    currentPosSec_ = resetSec;
    syncNextNoteIndex(resetSec);

    canvas_->setPlayheadTime(resetSec);
    fretboard_->clearActiveNote();
    updateFretboardAtTime(resetSec);
    scrollArea_->horizontalScrollBar()->setValue(std::max(0, static_cast<int>(canvas_->timeToX(resetSec) - 100.0)));
    updateTimeLabel();

    playBtn_->setEnabled(doc_.isValid());
    pauseBtn_->setEnabled(false);
    stopBtn_->setEnabled(false);
}

void ScorePlayerTab::onStopClicked() {
    stopPlayback();
}

void ScorePlayerTab::syncNextNoteIndex(double timeSec) {
    nextNoteIdx_ = 0;
    while (nextNoteIdx_ < doc_.notes.size() && doc_.notes[nextNoteIdx_].startSec < timeSec - 1e-4) {
        ++nextNoteIdx_;
    }
}

void ScorePlayerTab::updateFretboardAtTime(double timeSec) {
    if (!doc_.isValid() || !fretboard_) return;

    std::vector<RiffNote> activeRiffNotes;
    QStringList noteBadges;

    for (const auto& n : doc_.notes) {
        if (timeSec >= n.startSec - 1e-4 && timeSec <= n.startSec + n.durationSec) {
            int sIdx = n.stringIdx;
            int fret = n.fret;

            if (sIdx < 0 || fret < 0) {
                int bestS = 2;
                int bestF = 0;
                int bestDist = 999;
                for (int s = 0; s < NUM_STRINGS; ++s) {
                    int candF = n.midi - STRING_TUNING[s].midi;
                    if (candF >= 0 && candF <= NUM_FRETS) {
                        int dist = std::abs(candF - 5);
                        if (dist < bestDist) {
                            bestDist = dist;
                            bestS = s;
                            bestF = candF;
                        }
                    }
                }
                sIdx = bestS;
                fret = bestF;
            }

            sIdx = std::clamp(sIdx, 0, NUM_STRINGS - 1);
            fret = std::clamp(fret, 0, NUM_FRETS);

            RiffNote rn;
            rn.stringIdx = sIdx;
            rn.fret = fret;
            rn.midi = n.midi;
            rn.noteName = NOTE_NAMES[n.midi % 12];
            activeRiffNotes.push_back(rn);

            noteBadges << QString("%1 (Str %2, Fret %3)")
                              .arg(NOTE_NAMES[n.midi % 12])
                              .arg(STRING_TUNING[sIdx].name)
                              .arg(fret);
        }
    }

    if (activeRiffNotes.empty()) {
        fretboard_->clearActiveNote();
        activeNotesLabel_->setText("Active Fretboard Notes: None at current cursor");
    } else {
        int mainS = activeRiffNotes.back().stringIdx;
        int mainF = activeRiffNotes.back().fret;
        fretboard_->setActiveNote(mainS, mainF);
        if (activeRiffNotes.size() > 1) {
            fretboard_->blinkNotes(activeRiffNotes);
        }
        activeNotesLabel_->setText("Active Notes: " + noteBadges.join("  •  "));
    }
}

void ScorePlayerTab::onTick() {
    if (!isPlaying_ || !doc_.isValid()) return;

    qint64 nowMs = frameClock_.elapsed();
    double dtRealSec = (nowMs - lastFrameMs_) / 1000.0;
    lastFrameMs_ = nowMs;

    double prevSec = currentPosSec_;
    currentPosSec_ += dtRealSec * speed_;

    double rangeStart = canvas_->hasSelection() ? canvas_->selectionStartSec() : 0.0;
    double rangeEnd = canvas_->hasSelection() ? canvas_->selectionEndSec() : doc_.totalDurationSec;

    while (nextNoteIdx_ < doc_.notes.size()) {
        const auto& n = doc_.notes[nextNoteIdx_];
        if (n.startSec > currentPosSec_) break;
        if (n.startSec >= prevSec - 0.005 && n.startSec <= rangeEnd) {
            int strIdx = (n.stringIdx >= 0) ? n.stringIdx : 2;
            double scaledDur = std::max(0.08, n.durationSec / speed_);
            synth_->playNote(n.midi, scaledDur, strIdx, instrument_);
        }
        ++nextNoteIdx_;
    }

    if (currentPosSec_ >= rangeEnd) {
        if (repeatBtn_->isChecked()) {
            startFrom(rangeStart);
            return;
        } else {
            stopPlayback();
            return;
        }
    }

    canvas_->setPlayheadTime(currentPosSec_);
    updateFretboardAtTime(currentPosSec_);
    ensurePlayheadVisible();
    updateTimeLabel();
}

void ScorePlayerTab::ensurePlayheadVisible() {
    double cx = canvas_->timeToX(currentPosSec_);
    int viewW = scrollArea_->viewport()->width();
    int curScroll = scrollArea_->horizontalScrollBar()->value();

    if (cx > curScroll + viewW * 0.80) {
        scrollArea_->horizontalScrollBar()->setValue(std::max(0, static_cast<int>(cx - viewW * 0.20)));
    } else if (cx < curScroll + 40.0 && curScroll > 0) {
        scrollArea_->horizontalScrollBar()->setValue(std::max(0, static_cast<int>(cx - 80.0)));
    }
}

void ScorePlayerTab::updateTimeLabel() {
    auto fmt = [](double sec) {
        int mins = static_cast<int>(sec) / 60;
        double rem = sec - mins * 60;
        return QString("%1:%2").arg(mins, 2, 10, QChar('0')).arg(rem, 4, 'f', 1, QChar('0'));
    };
    double endT = canvas_->hasSelection() ? canvas_->selectionEndSec() : doc_.totalDurationSec;
    timeStatusLabel_->setText(QString("%1 / %2").arg(fmt(currentPosSec_), fmt(endT)));
}
