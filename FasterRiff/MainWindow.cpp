#include "MainWindow.h"

#include <QMenuBar>
#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QIcon>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QScrollBar>
#include <QClipboard>
#include <QGuiApplication>
#include <QStyle>
#include <cmath>
#include <algorithm>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), rng_(std::random_device{}()) {
    setWindowIcon(QIcon(":/icons/app_icon.svg"));
    resize(1240, 765);
    applyDarkStylesheet();

    synth_ = new AudioSynthEngine(this);
    setupMenus();
    buildUi();
    connectSignals();
    updateSpeederMetricsUi();
    updateWindowTitle();
}

void MainWindow::applyDarkStylesheet() {
    setStyleSheet(R"(
        QMainWindow, QWidget#CentralWidget {
            background-color: #020617;
            color: #f8fafc;
            font-family: 'Inter', 'Segoe UI', sans-serif;
        }
        QMenuBar {
            background-color: #0f172a;
            color: #e2e8f0;
            border-bottom: 1px solid #1e293b;
            padding: 2px 6px;
            font-weight: 600;
        }
        QMenuBar::item {
            background: transparent;
            padding: 4px 10px;
            border-radius: 4px;
        }
        QMenuBar::item:selected {
            background-color: #1e293b;
            color: #fbbf24;
        }
        QMenu {
            background-color: #0f172a;
            color: #e2e8f0;
            border: 1px solid #334155;
            padding: 4px;
        }
        QMenu::item {
            padding: 6px 24px 6px 14px;
            border-radius: 4px;
        }
        QMenu::item:selected {
            background-color: #1e293b;
            color: #fbbf24;
        }
        QMenu::item:disabled {
            color: #475569;
        }
        QMenu::separator {
            height: 1px;
            background: #1e293b;
            margin: 4px 8px;
        }
        QFrame#Card {
            background-color: #0f172a;
            border: 1px solid #1e293b;
            border-radius: 10px;
        }
        QFrame#SpeederTrainerBox {
            background-color: #1e293b;
            border: 1.5px solid #334155;
            border-radius: 8px;
        }
        QFrame#SpeederTrainerBox[speederActive="true"] {
            background-color: #020617;
            border: 1.5px solid #2b3f5c;
            border-radius: 8px;
        }
        QTabWidget#MainTabs::pane {
            border: 1px solid #1e293b;
            border-radius: 8px;
            background-color: #020617;
            top: -1px;
        }
        QTabWidget#MainTabs > QTabBar::tab {
            background-color: #0f172a;
            color: #94a3b8;
            border: 1px solid #1e293b;
            border-bottom: none;
            border-top-left-radius: 7px;
            border-top-right-radius: 7px;
            padding: 7px 18px;
            margin-right: 4px;
            font-weight: 700;
            font-size: 12px;
        }
        QTabWidget#MainTabs > QTabBar::tab:hover {
            background-color: #1e293b;
            color: #e2e8f0;
        }
        QTabWidget#MainTabs > QTabBar::tab:selected {
            background-color: #020617;
            color: #fbbf24;
            border-color: #334155;
            border-top: 2px solid #f59e0b;
        }
        QLabel {
            color: #cbd5e1;
        }
        QLabel#SectionTitle {
            color: #ffffff;
            font-weight: 700;
            font-size: 12px;
        }
        QLabel#FieldLabel {
            color: #94a3b8;
            font-weight: 700;
            font-size: 10px;
            text-transform: uppercase;
        }
        QComboBox, QSpinBox, QDoubleSpinBox {
            background-color: #020617;
            color: #f8fafc;
            border: 1px solid #334155;
            border-radius: 6px;
            padding: 4px 8px;
            min-height: 26px;
            font-weight: 600;
        }
        QComboBox:hover, QSpinBox:hover, QDoubleSpinBox:hover {
            border-color: #f59e0b;
        }
        QComboBox QAbstractItemView {
            background-color: #0f172a;
            color: #f8fafc;
            border: 1px solid #334155;
            selection-background-color: #1e293b;
            selection-color: #fbbf24;
            outline: 0;
        }
        QComboBox QAbstractItemView::item {
            background-color: #0f172a;
            color: #f8fafc;
            padding: 5px 8px;
            min-height: 22px;
        }
        QComboBox QAbstractItemView::item:selected,
        QComboBox QAbstractItemView::item:hover {
            background-color: #1e293b;
            color: #fbbf24;
        }
        QPushButton {
            background-color: #1e293b;
            color: #e2e8f0;
            border: 1px solid #334155;
            border-radius: 6px;
            padding: 5px 11px;
            font-weight: 700;
            font-size: 11px;
        }
        QPushButton:hover:enabled {
            background-color: #334155;
            color: #ffffff;
        }
        QPushButton:disabled {
            opacity: 0.45;
            color: #64748b;
        }
        QPushButton#AmberPrimary {
            background-color: #f59e0b;
            color: #020617;
            border: none;
        }
        QPushButton#AmberPrimary:hover:enabled {
            background-color: #fbbf24;
        }
        QPushButton#EmeraldPrimary {
            background-color: #10b981;
            color: #020617;
            border: none;
        }
        QPushButton#EmeraldPrimary:hover:enabled {
            background-color: #34d399;
        }
        QPushButton#DangerBtn {
            background-color: #450a0a;
            color: #fca5a5;
            border: 1px solid #991b1b;
        }
        QPushButton[checkable="true"] {
            background-color: #090d16;
            border-bottom: 2px solid #475569;
        }
        QPushButton[checkable="true"]:checked {
            background-color: rgba(245, 158, 11, 0.24);
            color: #fcd34d;
            border: 1px solid #f59e0b;
            border-bottom: 2px solid #fbbf24;
        }
        QPushButton#EmeraldToggle[checkable="true"]:checked {
            background-color: rgba(16, 185, 129, 0.24);
            color: #6ee7b7;
            border: 1px solid #10b981;
            border-bottom: 2px solid #34d399;
        }
        QSlider::groove:horizontal {
            height: 4px;
            background: #334155;
            border-radius: 2px;
        }
        QSlider::handle:horizontal {
            background: #f59e0b;
            width: 14px;
            height: 14px;
            margin: -5px 0;
            border-radius: 7px;
        }
    )");
}

void MainWindow::setupMenus() {
    QMenu* fileMenu = menuBar()->addMenu("&File");

    openAction_ = new QAction("&Open (.ghtb)...", this);
    openAction_->setShortcut(QKeySequence::Open);
    connect(openAction_, &QAction::triggered, this, &MainWindow::openFileDialog);
    fileMenu->addAction(openAction_);

    recentFilesMenu_ = fileMenu->addMenu("Open &Recent");
    updateRecentFilesMenu();

    fileMenu->addSeparator();

    saveAction_ = new QAction("&Save", this);
    saveAction_->setShortcut(QKeySequence::Save);
    connect(saveAction_, &QAction::triggered, this, &MainWindow::saveFile);
    fileMenu->addAction(saveAction_);

    saveAsAction_ = new QAction("Save &As (.ghtb)...", this);
    saveAsAction_->setShortcut(QKeySequence::SaveAs);
    connect(saveAsAction_, &QAction::triggered, this, &MainWindow::saveFileAs);
    fileMenu->addAction(saveAsAction_);

    fileMenu->addSeparator();

    QAction* exitAction = new QAction("E&xit", this);
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &QWidget::close);
    fileMenu->addAction(exitAction);

    QMenu* helpMenu = menuBar()->addMenu("&Help");
    QAction* aboutAction = new QAction("&About RiffTrain...", this);
    connect(aboutAction, &QAction::triggered, this, &MainWindow::showAboutDialog);
    helpMenu->addAction(aboutAction);
}

void MainWindow::updateWindowTitle() {
    QString base = "Your ultimate guitar tutor — RiffTrain";
    if (!currentFilePath_.isEmpty()) {
        QFileInfo fi(currentFilePath_);
        setWindowTitle(QString("%1 — [%2]").arg(base, fi.fileName()));
    } else {
        setWindowTitle(base);
    }
}

void MainWindow::updateRecentFilesMenu() {
    if (!recentFilesMenu_) return;
    recentFilesMenu_->clear();

    QSettings settings("ghitara.com", "RiffTrain");
    QStringList files = settings.value("recentFiles").toStringList();

    for (const QString& path : files) {
        QFileInfo fi(path);
        QAction* act = recentFilesMenu_->addAction(QString("%1  (%2)").arg(fi.fileName(), path));
        connect(act, &QAction::triggered, this, [this, path]() {
            loadGhtbFile(path);
        });
    }

    if (files.isEmpty()) {
        QAction* emptyAct = recentFilesMenu_->addAction("(No recent .ghtb files)");
        emptyAct->setEnabled(false);
    } else {
        recentFilesMenu_->addSeparator();
        QAction* clearAct = recentFilesMenu_->addAction("Clear Recent List");
        connect(clearAct, &QAction::triggered, this, [this]() {
            QSettings s("ghitara.com", "RiffTrain");
            s.remove("recentFiles");
            updateRecentFilesMenu();
        });
    }
}

void MainWindow::addRecentFile(const QString& filePath) {
    QString absPath = QFileInfo(filePath).absoluteFilePath();
    QSettings settings("ghitara.com", "RiffTrain");
    QStringList files = settings.value("recentFiles").toStringList();
    files.removeAll(absPath);
    files.prepend(absPath);
    while (files.size() > MAX_RECENT_FILES) {
        files.removeLast();
    }
    settings.setValue("recentFiles", files);
    updateRecentFilesMenu();
}

void MainWindow::openFileDialog() {
    QString path = QFileDialog::getOpenFileName(
        this,
        "Open Guitar Tab / Fretboard File",
        currentFilePath_.isEmpty() ? QString() : QFileInfo(currentFilePath_).absolutePath(),
        "Ghitara Tab Files (*.ghtb);;All Files (*)"
    );
    if (!path.isEmpty()) {
        loadGhtbFile(path);
    }
}

void MainWindow::saveFile() {
    if (currentFilePath_.isEmpty()) {
        saveFileAs();
        return;
    }
    writeGhtbFile(currentFilePath_);
}

void MainWindow::saveFileAs() {
    QString path = QFileDialog::getSaveFileName(
        this,
        "Save Guitar Tab / Fretboard File",
        currentFilePath_.isEmpty() ? "riff.ghtb" : currentFilePath_,
        "Ghitara Tab Files (*.ghtb);;All Files (*)"
    );
    if (path.isEmpty()) return;
    if (!path.endsWith(".ghtb", Qt::CaseInsensitive)) {
        path += ".ghtb";
    }
    writeGhtbFile(path);
}

bool MainWindow::writeGhtbFile(const QString& filePath) {
    QJsonObject root;
    root["format"] = "ghtb";
    root["version"] = 1;
    root["rootKey"] = rootKey_;
    root["instrument"] = instrument_;
    root["scaleIndex"] = scaleCombo_->currentIndex();
    root["bpm"] = bpm_;
    root["notesCount"] = notesSpin_->value();

    QJsonArray intervalsArr;
    for (int iv : currentIntervals_) {
        intervalsArr.append(iv);
    }
    root["intervals"] = intervalsArr;

    QJsonObject selObj;
    selObj["active"] = fretboard_->hasSelection();
    if (fretboard_->hasSelection()) {
        FretSelection sel = fretboard_->selection();
        selObj["minString"] = sel.minString;
        selObj["maxString"] = sel.maxString;
        selObj["minFret"] = sel.minFret;
        selObj["maxFret"] = sel.maxFret;
    }
    root["selection"] = selObj;

    QJsonArray fretsArr;
    for (const auto& n : generatedRiff_) {
        QJsonObject noteObj;
        noteObj["stringIdx"] = n.stringIdx;
        noteObj["fret"] = n.fret;
        noteObj["midi"] = n.midi;
        noteObj["noteName"] = n.noteName;
        noteObj["isRoot"] = n.isRoot;
        noteObj["duration"] = n.duration;
        noteObj["isCustom"] = n.isCustom;
        fretsArr.append(noteObj);
    }
    root["frets"] = fretsArr;

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, "Save Error", "Could not write file:" + file.errorString());
        return false;
    }

    QJsonDocument doc(root);
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();

    currentFilePath_ = QFileInfo(filePath).absoluteFilePath();
    addRecentFile(currentFilePath_);
    updateWindowTitle();
    return true;
}

bool MainWindow::loadGhtbFile(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "Open Error", "Could not open file:" + file.errorString());
        return false;
    }

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    file.close();

    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        QMessageBox::warning(this, "Invalid .ghtb File", "The selected .ghtb file could not be parsed:" + err.errorString());
        return false;
    }

    if (isTraining_) stopTraining();
    else stopPlayback();

    QJsonObject root = doc.object();

    int loadedKey = std::clamp(root.value("rootKey").toInt(7), 0, 11);
    QString loadedInst = root.value("instrument").toString("classic_guitar");
    int loadedScaleIdx = root.value("scaleIndex").toInt(0);
    int loadedBpm = std::clamp(root.value("bpm").toInt(120), 30, 400);

    std::vector<int> loadedIntervals;
    if (root.contains("intervals") && root["intervals"].isArray()) {
        for (const auto& v : root["intervals"].toArray()) {
            loadedIntervals.push_back(v.toInt());
        }
    }
    if (loadedIntervals.empty()) {
        loadedIntervals = {0, 3, 5, 7, 10};
    }

    std::vector<RiffNote> loadedRiff;
    if (root.contains("frets") && root["frets"].isArray()) {
        for (const auto& v : root["frets"].toArray()) {
            if (!v.isObject()) continue;
            QJsonObject o = v.toObject();
            int s = o.value("stringIdx").toInt(0);
            int f = o.value("fret").toInt(0);
            double dur = o.value("duration").toDouble(0.5);
            bool custom = o.value("isCustom").toBool(false);
            RiffNote note = makeNote(s, f, dur, custom);
            note.isRoot = ((note.midi % 12) == loadedKey);
            loadedRiff.push_back(note);
        }
    }

    rootKey_ = loadedKey;
    currentIntervals_ = loadedIntervals;
    instrument_ = loadedInst;
    bpm_ = loadedBpm;

    keyCombo_->blockSignals(true);
    keyCombo_->setCurrentIndex(rootKey_);
    keyCombo_->blockSignals(false);

    int instIdx = instrumentCombo_->findData(instrument_);
    if (instIdx >= 0) {
        instrumentCombo_->blockSignals(true);
        instrumentCombo_->setCurrentIndex(instIdx);
        instrumentCombo_->blockSignals(false);
    }

    if (loadedScaleIdx >= 0 && loadedScaleIdx < scaleCombo_->count()) {
        scaleCombo_->blockSignals(true);
        scaleCombo_->setCurrentIndex(loadedScaleIdx);
        scaleCombo_->blockSignals(false);
    }

    bpmSlider_->blockSignals(true);
    bpmSlider_->setValue(bpm_);
    bpmSlider_->blockSignals(false);
    bpmValueLabel_->setText(QString("%1 BPM").arg(bpm_));

    patternCombo_->blockSignals(true);
    patternCombo_->setCurrentIndex(0);
    patternCombo_->blockSignals(false);

    fretboard_->setScaleState(rootKey_, currentIntervals_);

    if (root.contains("selection") && root["selection"].isObject()) {
        QJsonObject selObj = root["selection"].toObject();
        if (selObj.value("active").toBool(false)) {
            FretSelection sel;
            sel.minString = selObj.value("minString").toInt(0);
            sel.maxString = selObj.value("maxString").toInt(5);
            sel.minFret = selObj.value("minFret").toInt(0);
            sel.maxFret = selObj.value("maxFret").toInt(22);
            fretboard_->setSelection(sel);
        } else {
            fretboard_->clearSelection();
        }
    } else {
        fretboard_->clearSelection();
    }

    generatedRiff_ = loadedRiff;
    if (generatedRiff_.size() >= 4 && generatedRiff_.size() <= 64) {
        notesSpin_->setValue(static_cast<int>(generatedRiff_.size()));
    }
    tabWidget_->setActiveStep(-1);
    fretboard_->setRiffNotes(generatedRiff_);
    tabWidget_->setRiff(generatedRiff_, rootKey_, currentIntervals_);
    tabScroll_->horizontalScrollBar()->setValue(0);
    playBtn_->setEnabled(!generatedRiff_.empty());
    copyTabBtn_->setEnabled(!generatedRiff_.empty());

    currentFilePath_ = QFileInfo(filePath).absoluteFilePath();
    addRecentFile(currentFilePath_);
    updateWindowTitle();
    return true;
}

void MainWindow::showAboutDialog() {
    QMessageBox aboutBox(this);
    aboutBox.setWindowTitle("About RiffTrain");
    aboutBox.setIconPixmap(QIcon(":/icons/app_icon.svg").pixmap(72, 72));
    aboutBox.setTextFormat(Qt::RichText);
    aboutBox.setText(
        "<h3 style='margin-bottom:4px;'>RiffTrain — Ultimate Guitar Tutor</h3>"
        "<p style='margin-top:0; color:#94a3b8;'>Interactive Fretboard, Riff Generator &amp; Speeder Trainer (.ghtb)</p>"
        "<p><b>Copyright:</b> ghitara.com &amp; AIurea-Music<br>"
        "<b>Author:</b> Marius C &amp; Gemini Google</p>"
    );
    aboutBox.setStandardButtons(QMessageBox::Ok);
    aboutBox.exec();
}

void MainWindow::buildUi() {
    auto* central = new QWidget(this);
    central->setObjectName("CentralWidget");
    setCentralWidget(central);

    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(12, 8, 12, 10);
    rootLayout->setSpacing(6);

    mainTabs_ = new QTabWidget(central);
    mainTabs_->setObjectName("MainTabs");
    rootLayout->addWidget(mainTabs_);

    riffTabPage_ = new QWidget();
    riffTabPage_->setObjectName("CentralWidget");
    auto* mainLayout = new QVBoxLayout(riffTabPage_);
    mainLayout->setContentsMargins(12, 10, 12, 10);
    mainLayout->setSpacing(10);

    auto* headerBar = new QHBoxLayout();
    auto* titleLbl = new QLabel("🎸 Your ultimate guitar tutor — RiffTrain");
    titleLbl->setStyleSheet("font-size: 14px; font-weight: 800; color: #f8fafc;");
    headerBar->addWidget(titleLbl);
    headerBar->addStretch();

    selectionBadgeLabel_ = new QLabel("● Full Fretboard Active");
    selectionBadgeLabel_->setStyleSheet("background:#1e293b; color:#6ee7b7; border:1px solid #334155; border-radius:10px; padding:3px 10px; font-size:11px; font-weight:600;");
    headerBar->addWidget(selectionBadgeLabel_);

    clearSelectionTopBtn_ = new QPushButton("✕ Clear Selection");
    clearSelectionTopBtn_->setObjectName("DangerBtn");
    clearSelectionTopBtn_->setVisible(false);
    headerBar->addWidget(clearSelectionTopBtn_);
    mainLayout->addLayout(headerBar);

    auto* controlCard = new QFrame();
    controlCard->setObjectName("Card");
    auto* controlVBox = new QVBoxLayout(controlCard);
    controlVBox->setContentsMargins(12, 10, 12, 10);
    controlVBox->setSpacing(10);

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(8);

    auto* keyBox = new QVBoxLayout();
    keyBox->addWidget(makeFieldLabel("Key"));
    keyCombo_ = new QComboBox();
    const QStringList keyDisplay = {"C", "C# / Db", "D", "D# / Eb", "E", "F", "F# / Gb", "G", "G# / Ab", "A", "A# / Bb", "B"};
    for (int i = 0; i < 12; ++i) keyCombo_->addItem(keyDisplay[i], i);
    keyCombo_->setCurrentIndex(7);
    keyBox->addWidget(keyCombo_);
    topRow->addLayout(keyBox);

    auto* instBox = new QVBoxLayout();
    instBox->addWidget(makeFieldLabel("Sound"));
    instrumentCombo_ = new QComboBox();
    instrumentCombo_->addItem("Classic Guitar", "classic_guitar");
    instrumentCombo_->addItem("Distorted Guitar", "distorted_guitar");
    instrumentCombo_->addItem("Organ", "organ");
    instrumentCombo_->addItem("Piano", "piano");
    instrumentCombo_->addItem("Violin", "violin");
    instBox->addWidget(instrumentCombo_);
    topRow->addLayout(instBox);

    auto* scaleBox = new QVBoxLayout();
    scaleBox->addWidget(makeFieldLabel("Scale"));
    scaleCombo_ = new QComboBox();
    for (const auto& sc : MAIN_SCALES) scaleCombo_->addItem(sc.label, sc.id);
    scaleBox->addWidget(scaleCombo_);
    topRow->addLayout(scaleBox);

    auto* notesBox = new QVBoxLayout();
    notesBox->addWidget(makeFieldLabel("Notes"));
    notesSpin_ = new QSpinBox();
    notesSpin_->setRange(4, 64);
    notesSpin_->setValue(16);
    notesBox->addWidget(notesSpin_);
    topRow->addLayout(notesBox);

    auto* tempoBox = new QVBoxLayout();
    auto* tempoHeader = new QHBoxLayout();
    tempoHeader->addWidget(makeFieldLabel("Tempo"));
    bpmValueLabel_ = new QLabel("120 BPM");
    bpmValueLabel_->setStyleSheet("color:#fbbf24; font-weight:800; font-size:11px;");
    tempoHeader->addWidget(bpmValueLabel_, 0, Qt::AlignRight);
    tempoBox->addLayout(tempoHeader);

    bpmSlider_ = new QSlider(Qt::Horizontal);
    bpmSlider_->setRange(30, 400);
    bpmSlider_->setValue(120);
    bpmSlider_->setFixedWidth(135);
    tempoBox->addWidget(bpmSlider_);
    topRow->addLayout(tempoBox);

    auto* patBox = new QVBoxLayout();
    patBox->addWidget(makeFieldLabel("Patterns & Solos"));
    patternCombo_ = new QComboBox();
    populatePatternCombo();
    patBox->addWidget(patternCombo_, 1);
    topRow->addLayout(patBox, 1);

    auto* actBox = new QHBoxLayout();
    actBox->setSpacing(6);
    actBox->setAlignment(Qt::AlignBottom);

    generateRiffBtn_ = new QPushButton("✨ Generate Riff");
    generateRiffBtn_->setObjectName("AmberPrimary");
    generateRiffBtn_->setFixedHeight(34);
    actBox->addWidget(generateRiffBtn_);

    generateScaleBtn_ = new QPushButton("📶 Generate Scale");
    generateScaleBtn_->setObjectName("AmberPrimary");
    generateScaleBtn_->setFixedHeight(34);
    actBox->addWidget(generateScaleBtn_);

    auto* scaleOptsCol = new QVBoxLayout();
    scaleOptsCol->setSpacing(2);
    scaleDescBtn_ = new QPushButton("Desc");
    scaleDescBtn_->setCheckable(true);
    scaleDescBtn_->setFixedHeight(16);
    scaleDescBtn_->setStyleSheet("font-size:9px; padding:1px 5px;");
    scaleLoopBtn_ = new QPushButton("Loop");
    scaleLoopBtn_->setCheckable(true);
    scaleLoopBtn_->setFixedHeight(16);
    scaleLoopBtn_->setStyleSheet("font-size:9px; padding:1px 5px;");
    scaleOptsCol->addWidget(scaleDescBtn_);
    scaleOptsCol->addWidget(scaleLoopBtn_);
    actBox->addLayout(scaleOptsCol);

    clearAllBtn_ = new QPushButton("Clear");
    clearAllBtn_->setFixedHeight(34);
    actBox->addWidget(clearAllBtn_);

    previewBtn_ = new QPushButton("⚡ Preview");
    previewBtn_->setObjectName("EmeraldToggle");
    previewBtn_->setCheckable(true);
    previewBtn_->setFixedHeight(34);
    actBox->addWidget(previewBtn_);

    viewNotesBtn_ = new QPushButton("👁 View Generated");
    viewNotesBtn_->setObjectName("EmeraldToggle");
    viewNotesBtn_->setCheckable(true);
    viewNotesBtn_->setFixedHeight(34);
    actBox->addWidget(viewNotesBtn_);

    topRow->addLayout(actBox);
    controlVBox->addLayout(topRow);

    speederGroupBox_ = new QFrame();
    speederGroupBox_->setObjectName("SpeederTrainerBox");
    speederGroupBox_->setProperty("speederActive", false);
    auto* speederGroupVBox = new QVBoxLayout(speederGroupBox_);
    speederGroupVBox->setContentsMargins(10, 8, 10, 8);
    speederGroupVBox->setSpacing(8);

    auto* speederTop = new QHBoxLayout();
    speederEnableBtn_ = new QPushButton("⏱ Enable Speed Trainer Pane");
    speederEnableBtn_->setCheckable(true);
    speederTop->addWidget(speederEnableBtn_);

    auto* hintLbl = new QLabel("(Progressive BPM Loop Practice)");
    hintLbl->setStyleSheet("color:#64748b; font-size:11px;");
    speederTop->addWidget(hintLbl);

    speederCurrentBpmLabel_ = new QLabel("Current BPM: 80 BPM");
    speederCurrentBpmLabel_->setStyleSheet("background:#020617; color:#34d399; border:1px solid #1e293b; border-radius:6px; padding:3px 8px; font-weight:700; font-size:11px;");
    speederTop->addWidget(speederCurrentBpmLabel_);

    speederRemainingLabel_ = new QLabel("Remaining: 05:00");
    speederRemainingLabel_->setStyleSheet("background:#020617; color:#fbbf24; border:1px solid #1e293b; border-radius:6px; padding:3px 8px; font-weight:700; font-size:11px;");
    speederTop->addWidget(speederRemainingLabel_);

    speederStepLabel_ = new QLabel("Step: +1 BPM / 5.0s");
    speederStepLabel_->setStyleSheet("background:#020617; color:#e2e8f0; border:1px solid #1e293b; border-radius:6px; padding:3px 8px; font-weight:700; font-size:11px;");
    speederTop->addWidget(speederStepLabel_);
    speederTop->addStretch();
    speederGroupVBox->addLayout(speederTop);

    auto* speederRow = new QHBoxLayout();
    speederRow->setSpacing(10);

    auto* rangeCol = new QVBoxLayout();
    auto* rangeHeader = new QHBoxLayout();
    rangeHeader->addWidget(makeFieldLabel("BPM Range (30 - 400)"));
    speederRangeLabel_ = new QLabel("80 – 140 BPM");
    speederRangeLabel_->setStyleSheet("color:#e2e8f0; font-weight:700; font-size:11px;");
    rangeHeader->addWidget(speederRangeLabel_, 0, Qt::AlignRight);
    rangeCol->addLayout(rangeHeader);

    speederSlider_ = new DualRangeSlider(30, 400);
    speederSlider_->setEnabled(false);
    rangeCol->addWidget(speederSlider_);
    speederRow->addLayout(rangeCol, 3);

    auto* timeCol = new QVBoxLayout();
    timeCol->addWidget(makeFieldLabel("Train Time (1–30m)"));
    trainTimeSpin_ = new QSpinBox();
    trainTimeSpin_->setRange(1, 30);
    trainTimeSpin_->setValue(5);
    trainTimeSpin_->setEnabled(false);
    timeCol->addWidget(trainTimeSpin_);
    speederRow->addLayout(timeCol, 1);

    auto* pauseCol = new QVBoxLayout();
    pauseCol->addWidget(makeFieldLabel("Loop Pause (Beats)"));
    loopPauseSpin_ = new QDoubleSpinBox();
    loopPauseSpin_->setRange(0.0, 16.0);
    loopPauseSpin_->setSingleStep(0.5);
    loopPauseSpin_->setValue(1.0);
    loopPauseSpin_->setSuffix(" beats");
    loopPauseSpin_->setEnabled(false);
    pauseCol->addWidget(loopPauseSpin_);
    speederRow->addLayout(pauseCol, 1);

    auto* metroCol = new QVBoxLayout();
    metronomeBtn_ = new QPushButton("🔔 Metronome");
    metronomeBtn_->setCheckable(true);
    metronomeBtn_->setEnabled(false);
    metroVolSlider_ = new QSlider(Qt::Horizontal);
    metroVolSlider_->setRange(0, 150);
    metroVolSlider_->setValue(100);
    metroVolSlider_->setEnabled(false);
    metroCol->addWidget(metronomeBtn_);
    metroCol->addWidget(metroVolSlider_);
    speederRow->addLayout(metroCol, 1);

    auto* trainCol = new QVBoxLayout();
    trainCol->setSpacing(4);
    hintBtn_ = new QPushButton("💡 Pop-UP Note");
    hintBtn_->setObjectName("EmeraldToggle");
    hintBtn_->setCheckable(true);
    trainCol->addWidget(hintBtn_);

    beginTrainBtn_ = new QPushButton("▶ Begin Train");
    beginTrainBtn_->setObjectName("EmeraldPrimary");
    beginTrainBtn_->setFixedHeight(36);
    beginTrainBtn_->setEnabled(false);
    trainCol->addWidget(beginTrainBtn_);
    speederRow->addLayout(trainCol, 1);

    speederGroupVBox->addLayout(speederRow);
    controlVBox->addWidget(speederGroupBox_);
    mainLayout->addWidget(controlCard);

    fretCard_ = new QFrame();
    fretCard_->setObjectName("Card");
    auto* fretVBox = new QVBoxLayout(fretCard_);
    fretVBox->setContentsMargins(12, 8, 12, 8);
    fretVBox->setSpacing(6);

    auto* fretHeader = new QHBoxLayout();
    auto* fretTitle = new QLabel("Interactive Fretboard (0–22)");
    fretTitle->setObjectName("SectionTitle");
    fretHeader->addWidget(fretTitle);

    fretboardHintLabel_ = new QLabel("Click any fret to clear selection & play the note, or drag to select a region.");
    fretboardHintLabel_->setStyleSheet("color:#94a3b8; font-size:11px;");
    fretHeader->addWidget(fretboardHintLabel_);
    fretHeader->addStretch();

    auto* legendLbl = new QLabel("🟨 Selected   🟠 Scale   🟥 Out of Scale   🟢 Playing");
    legendLbl->setStyleSheet("color:#94a3b8; font-size:11px;");
    fretHeader->addWidget(legendLbl);

    hideNotesBtn_ = new QPushButton("Hide Notes");
    hideNotesBtn_->setCheckable(true);
    fretHeader->addWidget(hideNotesBtn_);
    fretVBox->addLayout(fretHeader);

    fretboard_ = new FretboardWidget();
    fretVBox->addWidget(fretboard_);

    auto* fretFooter = new QHBoxLayout();
    selectionInfoLabel_ = new QLabel("Selection: None (Using Full Fretboard)");
    selectionInfoLabel_->setStyleSheet("color:#cbd5e1; font-size:11px;");
    fretFooter->addWidget(selectionInfoLabel_);
    fretFooter->addStretch();
    auto* tuningLbl = new QLabel("Standard Tuning: E - A - D - G - B - e");
    tuningLbl->setStyleSheet("color:#94a3b8; font-size:11px;");
    fretFooter->addWidget(tuningLbl);
    fretVBox->addLayout(fretFooter);

    mainLayout->addWidget(fretCard_);

    tabCard_ = new QFrame();
    tabCard_->setObjectName("Card");
    auto* tabVBox = new QVBoxLayout(tabCard_);
    tabVBox->setContentsMargins(12, 8, 12, 8);
    tabVBox->setSpacing(6);

    auto* tabHeader = new QHBoxLayout();
    auto* tabTitle = new QLabel("Generated Riff Tablature & Audio Player");
    tabTitle->setObjectName("SectionTitle");
    tabHeader->addWidget(tabTitle);

    addNotesBtn_ = new QPushButton("+ Add Notes Manually");
    addNotesBtn_->setCheckable(true);
    tabHeader->addWidget(addNotesBtn_);

    clearRiffNotesBtn_ = new QPushButton("Clear Notes");
    clearRiffNotesBtn_->setObjectName("DangerBtn");
    clearRiffNotesBtn_->setVisible(false);
    tabHeader->addWidget(clearRiffNotesBtn_);

    tabHeader->addStretch();

    playBtn_ = new QPushButton("▶ Play Riff");
    playBtn_->setObjectName("EmeraldPrimary");
    playBtn_->setEnabled(false);
    tabHeader->addWidget(playBtn_);

    loopBtn_ = new QPushButton("🔁 Loop");
    loopBtn_->setObjectName("EmeraldToggle");
    loopBtn_->setCheckable(true);
    tabHeader->addWidget(loopBtn_);

    stopBtn_ = new QPushButton("■ Stop");
    stopBtn_->setEnabled(false);
    tabHeader->addWidget(stopBtn_);

    copyTabBtn_ = new QPushButton("📋 Copy Tab");
    copyTabBtn_->setEnabled(false);
    tabHeader->addWidget(copyTabBtn_);

    tabVBox->addLayout(tabHeader);

    tabScroll_ = new QScrollArea();
    tabScroll_->setWidgetResizable(true);
    tabScroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    tabScroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tabScroll_->setFixedHeight(144);
    tabScroll_->setStyleSheet("background:#020617; border:1px solid #1e293b; border-radius:6px;");

    tabWidget_ = new TablatureWidget();
    tabScroll_->setWidget(tabWidget_);
    tabVBox->addWidget(tabScroll_);

    auto* tabFooter = new QHBoxLayout();
    footerHelpLabel_ = new QLabel("Click a fret to clear selection & play a single note, drag a box to generate a region riff, or choose a pattern/solo.");
    footerHelpLabel_->setStyleSheet("color:#64748b; font-size:11px;");
    tabFooter->addWidget(footerHelpLabel_);
    tabFooter->addStretch();
    auto* verLbl = new QLabel("FretRiff Karplus-Strong Guitar Synth v2.5 (.ghtb)");
    verLbl->setStyleSheet("color:#64748b; font-size:11px;");
    tabFooter->addWidget(verLbl);
    tabVBox->addLayout(tabFooter);

    mainLayout->addWidget(tabCard_);

    noteHintOverlay_ = new NoteHintOverlay(riffTabPage_);
    repositionHintOverlay();

    scorePlayerTab_ = new ScorePlayerTab(synth_, mainTabs_);

    mainTabs_->addTab(riffTabPage_, "🎸 Riff Generator & Speeder");
    mainTabs_->addTab(scorePlayerTab_, "🎼 MIDI / Guitar Pro Player");
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    repositionHintOverlay();
}

void MainWindow::repositionHintOverlay() {
    if (!noteHintOverlay_ || !fretCard_ || !tabCard_ || !riffTabPage_) return;
    int centerX = riffTabPage_->width() / 2;
    int gapCenterY = (fretCard_->geometry().bottom() + tabCard_->geometry().top()) / 2;
    noteHintOverlay_->move(centerX - noteHintOverlay_->width() / 2,
                           gapCenterY - noteHintOverlay_->height() / 2);
    noteHintOverlay_->raise();
}

QLabel* MainWindow::makeFieldLabel(const QString& text) {
    auto* lbl = new QLabel(text);
    lbl->setObjectName("FieldLabel");
    return lbl;
}

void MainWindow::populatePatternCombo() {
    patternCombo_->addItem("-- Patterns / Solos --", "");
    patternCombo_->addItem("Pattern: 3-Notes-Per-String Run", "pat_3nps");
    patternCombo_->addItem("Pattern: 4-Note Scale Sequence (1-2-3-4)", "pat_seq4");
    patternCombo_->addItem("Pattern: Triplet Cascade (1-2-3)", "pat_triplet");
    patternCombo_->addItem("Pattern: Diatonic Thirds Intervals", "pat_thirds");
    patternCombo_->addItem("Pattern: Pedal Tone Root Lick", "pat_pedal");
    patternCombo_->addItem("Pattern: Octave Jump Pattern", "pat_octaves");
    patternCombo_->addItem("Pattern: Chromatic Spider Warmup", "pat_spider");

    for (const auto& ws : WORLD_SCALES) {
        patternCombo_->addItem("Scale: " + ws.label, ws.id);
    }

    patternCombo_->addItem("Rhythm: 12-Bar Blues Shuffle", "rhy_blues_shuffle");
    patternCombo_->addItem("Rhythm: Classic Rock 8th-Note Chug", "rhy_rock_chug");
    patternCombo_->addItem("Rhythm: Heavy Metal Triplet Gallop", "rhy_gallop");
    patternCombo_->addItem("Rhythm: Funk 16th-Note Syncopation", "rhy_funk_16th");
    patternCombo_->addItem("Rhythm: Thrash Metal Palm-Mute Riff", "rhy_thrash_palm_mute");

    patternCombo_->addItem("Solo: Pentatonic Box 1 Climber", "solo_pent_box1");
    patternCombo_->addItem("Solo: BB King Box Melodic Phrase", "solo_bb_box");
    patternCombo_->addItem("Solo: Neoclassical Pedal Shred Solo", "solo_neoclassical");
    patternCombo_->addItem("Solo: Two-Hand Triplet Arpeggio Run", "solo_evh_tapping");
    patternCombo_->addItem("Solo: Latin Dorian Singing Solo", "solo_santana");
}

void MainWindow::connectSignals() {
    connect(keyCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        rootKey_ = keyCombo_->currentData().toInt();
        fretboard_->setScaleState(rootKey_, currentIntervals_);
        if (!patternCombo_->currentData().toString().isEmpty()) {
            generatePresetPattern(patternCombo_->currentData().toString());
        } else if (!addNotesMode_) {
            generateRiff();
        } else {
            tabWidget_->setRiff(generatedRiff_, rootKey_, currentIntervals_);
        }
    });

    connect(instrumentCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        instrument_ = instrumentCombo_->currentData().toString();
        if (scorePlayerTab_) scorePlayerTab_->setInstrument(instrument_);
    });

    connect(mainTabs_, &QTabWidget::currentChanged, this, [this](int idx) {
        if (idx == 0) {
            if (scorePlayerTab_) scorePlayerTab_->stopPlayback();
            repositionHintOverlay();
        } else {
            if (isTraining_) stopTraining();
            else if (isPlaying_) stopPlayback();
        }
    });

    connect(scaleCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (idx >= 0 && idx < static_cast<int>(MAIN_SCALES.size())) {
            currentIntervals_ = MAIN_SCALES[idx].intervals;
            fretboard_->setScaleState(rootKey_, currentIntervals_);
            if (!patternCombo_->currentData().toString().isEmpty()) {
                generatePresetPattern(patternCombo_->currentData().toString());
            } else if (!addNotesMode_) {
                generateRiff();
            } else {
                tabWidget_->setRiff(generatedRiff_, rootKey_, currentIntervals_);
            }
        }
    });

    connect(bpmSlider_, &QSlider::valueChanged, this, [this](int val) {
        bpm_ = val;
        bpmValueLabel_->setText(QString("%1 BPM").arg(val));
    });

    connect(patternCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        QString id = patternCombo_->currentData().toString();
        if (!id.isEmpty()) generatePresetPattern(id);
    });

    connect(generateRiffBtn_, &QPushButton::clicked, this, [this]() {
        patternCombo_->setCurrentIndex(0);
        generateRiff();
    });

    connect(generateScaleBtn_, &QPushButton::clicked, this, [this]() {
        patternCombo_->setCurrentIndex(0);
        generateScaleInSelection();
    });

    connect(clearAllBtn_, &QPushButton::clicked, this, &MainWindow::clearAllNotesAndSelection);
    connect(clearSelectionTopBtn_, &QPushButton::clicked, this, &MainWindow::clearAllNotesAndSelection);

    connect(previewBtn_, &QPushButton::toggled, this, [this](bool checked) {
        previewMode_ = checked;
        if (previewMode_ && !generatedRiff_.empty()) {
            playPreviewAt400Bpm();
        } else if (!previewMode_ && isPlaying_) {
            stopPlayback();
        }
    });

    connect(viewNotesBtn_, &QPushButton::toggled, this, [this](bool checked) {
        viewNotesMode_ = checked;
        fretboard_->setViewRiffNotes(checked);
    });

    connect(hintBtn_, &QPushButton::toggled, this, [this](bool checked) {
        hintMode_ = checked;
        if (noteHintOverlay_) {
            noteHintOverlay_->setHintEnabled(checked);
            repositionHintOverlay();
        }
    });

    connect(hideNotesBtn_, &QPushButton::toggled, fretboard_, &FretboardWidget::setHideNotes);

    connect(addNotesBtn_, &QPushButton::toggled, this, [this](bool checked) {
        addNotesMode_ = checked;
        fretboard_->setAddNotesMode(checked);
        tabWidget_->setAddNotesMode(checked);
        clearRiffNotesBtn_->setVisible(checked);

        if (checked) {
            fretboardHintLabel_->setText("Add Notes Manually Mode ON: Left-click to add notes, right-click to remove notes (out-of-scale notes appear red).");
            footerHelpLabel_->setText("Add Notes Manually Mode ON: Left-click to add notes or right-click on the fretboard/tab to remove notes.");
            tabWidget_->setStatusMessage("Add Notes Manually Mode active — left-click any fret to add notes, right-click to remove!");
        } else {
            fretboardHintLabel_->setText("Click any fret to clear selection & play the note, or drag to select a region.");
            footerHelpLabel_->setText("Click a fret to clear selection & play a single note, drag a box to generate a region riff, or choose a pattern/solo.");
            tabWidget_->setStatusMessage("Click \"Generate Riff\", pick a pattern/solo, or drag a region on the fretboard.");
        }
    });

    connect(clearRiffNotesBtn_, &QPushButton::clicked, this, [this]() {
        if (isTraining_) stopTraining();
        else stopPlayback();
        generatedRiff_.clear();
        fretboard_->setRiffNotes(generatedRiff_);
        playBtn_->setEnabled(false);
        copyTabBtn_->setEnabled(false);
        tabWidget_->setActiveStep(-1);
        tabWidget_->setRiff(generatedRiff_, rootKey_, currentIntervals_);
    });

    connect(playBtn_, &QPushButton::clicked, this, &MainWindow::playRiff);
    connect(stopBtn_, &QPushButton::clicked, this, [this]() {
        if (isTraining_) stopTraining();
        else stopPlayback();
    });
    connect(loopBtn_, &QPushButton::toggled, this, [this](bool checked) {
        loopEnabled_ = checked;
    });

    connect(copyTabBtn_, &QPushButton::clicked, this, [this]() {
        if (generatedRiff_.empty()) return;
        QGuiApplication::clipboard()->setText(getPlainTextTab());
        copyTabBtn_->setText("✓ Copied!");
        QTimer::singleShot(1500, this, [this]() { copyTabBtn_->setText("📋 Copy Tab"); });
    });

    connect(fretboard_, &FretboardWidget::singleFretClicked, this, [this](int s, int f) {
        auditionSingleNote(s, f);
    });
    connect(fretboard_, &FretboardWidget::addNoteRequested, this, [this](int s, int f) {
        appendNoteToRiff(s, f);
    });
    connect(fretboard_, &FretboardWidget::removeNoteRequested, this, [this](int s, int f) {
        removeNoteFromRiff(-1, s, f);
    });
    connect(fretboard_, &FretboardWidget::regionSelected, this, [this](const FretSelection&) {
        generateRiff();
    });
    connect(fretboard_, &FretboardWidget::selectionChanged, this, [this](bool active, const FretSelection& sel) {
        clearSelectionTopBtn_->setVisible(active);
        if (active) {
            QString sTop = STRING_TUNING[sel.minString].name;
            QString sBot = STRING_TUNING[sel.maxString].name;
            selectionBadgeLabel_->setText(QString("● Frets %1–%2 (%3–%4)").arg(sel.minFret).arg(sel.maxFret).arg(sTop, sBot));
            selectionInfoLabel_->setText(QString("Selection: Strings %1 to %2, Frets %3–%4 (Locked)").arg(sTop, sBot).arg(sel.minFret).arg(sel.maxFret));
        } else {
            selectionBadgeLabel_->setText("● Full Fretboard Active");
            selectionInfoLabel_->setText("Selection: None (Using Full Fretboard)");
        }
    });

    connect(tabWidget_, &TablatureWidget::tabAddNoteClicked, this, [this](int s) {
        int f = fretboard_->hasSelection() ? fretboard_->selection().minFret : 0;
        appendNoteToRiff(s, f);
    });
    connect(tabWidget_, &TablatureWidget::tabRemoveNoteClicked, this, [this](int idx) {
        removeNoteFromRiff(idx, -1, -1);
    });

    connect(speederEnableBtn_, &QPushButton::toggled, this, &MainWindow::toggleSpeederGroup);
    connect(speederSlider_, &DualRangeSlider::rangeChanged, this, [this](int low, int high) {
        lowerBpm_ = low;
        higherBpm_ = high;
        updateSpeederMetricsUi();
    });
    connect(trainTimeSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) {
        updateSpeederMetricsUi();
    });
    connect(metronomeBtn_, &QPushButton::toggled, this, [this](bool checked) {
        metronomeEnabled_ = checked;
        if (!checked && metronomeTimer_) {
            metronomeTimer_->stop();
        }
    });
    connect(metroVolSlider_, &QSlider::valueChanged, this, [this](int val) {
        metronomeVol_ = val / 100.0;
    });
    connect(beginTrainBtn_, &QPushButton::clicked, this, [this]() {
        if (isTraining_) stopTraining();
        else startTraining();
    });
}

RiffNote MainWindow::makeNote(int stringIdx, int fret, double duration, bool isCustom) const {
    int s = std::clamp(stringIdx, 0, NUM_STRINGS - 1);
    int f = std::clamp(fret, 0, NUM_FRETS);
    int midi = STRING_TUNING[s].midi + f;
    return {s, f, midi, NOTE_NAMES[midi % 12], (midi % 12) == rootKey_, duration, isCustom};
}

std::vector<RiffNote> MainWindow::getCandidateNotes() const {
    std::vector<RiffNote> out;
    int minS = fretboard_->hasSelection() ? fretboard_->selection().minString : 0;
    int maxS = fretboard_->hasSelection() ? fretboard_->selection().maxString : NUM_STRINGS - 1;
    int minF = fretboard_->hasSelection() ? fretboard_->selection().minFret : 0;
    int maxF = fretboard_->hasSelection() ? fretboard_->selection().maxFret : NUM_FRETS;

    for (int s = minS; s <= maxS; ++s) {
        for (int f = minF; f <= maxF; ++f) {
            int midi = STRING_TUNING[s].midi + f;
            if (fretboard_->isNoteInScale(midi)) {
                out.push_back(makeNote(s, f, 0.5));
            }
        }
    }
    return out;
}

void MainWindow::applyGeneratedRiff(const std::vector<RiffNote>& riff) {
    generatedRiff_ = riff;
    if (riff.size() >= 4 && riff.size() <= 64) {
        notesSpin_->setValue(static_cast<int>(riff.size()));
    }
    tabWidget_->setActiveStep(-1);
    fretboard_->setRiffNotes(generatedRiff_);
    tabWidget_->setRiff(generatedRiff_, rootKey_, currentIntervals_);
    tabScroll_->horizontalScrollBar()->setValue(0);
    fretboard_->blinkNotes(generatedRiff_);

    playBtn_->setEnabled(!generatedRiff_.empty());
    copyTabBtn_->setEnabled(!generatedRiff_.empty());

    if (previewMode_ && !generatedRiff_.empty()) {
        playPreviewAt400Bpm();
    }
}

void MainWindow::generateRiff() {
    if (isTraining_) stopTraining();
    else stopPlayback();

    auto candidates = getCandidateNotes();
    if (candidates.empty()) {
        generatedRiff_.clear();
        fretboard_->setRiffNotes(generatedRiff_);
        tabWidget_->setStatusMessage("No scale notes found inside your selected region! Drag a wider selection or click Clear.");
        tabWidget_->setRiff(generatedRiff_, rootKey_, currentIntervals_);
        playBtn_->setEnabled(false);
        copyTabBtn_->setEnabled(false);
        return;
    }

    int length = notesSpin_->value();
    std::vector<RiffNote> riff;
    riff.reserve(length);

    std::vector<RiffNote> roots;
    for (const auto& c : candidates) {
        if (c.isRoot) roots.push_back(c);
    }

    RiffNote current = !roots.empty()
        ? roots[rng_() % roots.size()]
        : candidates[rng_() % candidates.size()];
    current.duration = 0.5;
    riff.push_back(current);

    for (int i = 1; i < length; ++i) {
        std::vector<double> weights;
        double totalWeight = 0.0;
        for (const auto& cand : candidates) {
            int pitchDiff = std::abs(cand.midi - current.midi);
            int fretDiff = std::abs(cand.fret - current.fret);
            double w = 1.0;
            if (candidates.size() == 1) w = 1.0;
            else if (pitchDiff == 0 && cand.stringIdx == current.stringIdx) w = 0.25;
            else if (pitchDiff <= 4 && fretDiff <= 4) w = 5.0;
            else if (pitchDiff <= 7 && fretDiff <= 5) w = 2.5;
            else w = 0.6;

            if (cand.isRoot && (i == length - 1 || i % 4 == 0)) w *= 2.5;
            weights.push_back(w);
            totalWeight += w;
        }

        std::uniform_real_distribution<double> dist(0.0, totalWeight);
        double r = dist(rng_);
        RiffNote chosen = candidates[0];
        for (size_t k = 0; k < candidates.size(); ++k) {
            r -= weights[k];
            if (r <= 0.0) {
                chosen = candidates[k];
                break;
            }
        }

        bool isPhraseEnd = (i == length - 1) || ((i + 1) % 8 == 0 && (rng_() % 10) > 3);
        chosen.duration = isPhraseEnd ? 1.0 : 0.5;
        riff.push_back(chosen);
        current = chosen;
    }

    applyGeneratedRiff(riff);
}

void MainWindow::generateScaleInSelection() {
    if (isTraining_) stopTraining();
    else stopPlayback();

    auto candidates = getCandidateNotes();
    if (candidates.empty()) return;

    std::sort(candidates.begin(), candidates.end(), [](const RiffNote& a, const RiffNote& b) {
        if (b.stringIdx != a.stringIdx) return b.stringIdx < a.stringIdx;
        return a.fret < b.fret;
    });

    if (scaleDescBtn_->isChecked()) {
        std::reverse(candidates.begin(), candidates.end());
    }

    std::vector<RiffNote> seq = candidates;
    if (scaleLoopBtn_->isChecked() && candidates.size() > 1) {
        for (int i = static_cast<int>(candidates.size()) - 2; i >= 0; --i) {
            seq.push_back(candidates[i]);
        }
    }
    if (seq.size() > 64) seq.resize(64);
    for (size_t i = 0; i < seq.size(); ++i) {
        seq[i].duration = (i + 1 == seq.size()) ? 1.0 : 0.5;
    }

    applyGeneratedRiff(seq);
}

void MainWindow::generatePresetPattern(const QString& id) {
    if (isTraining_) stopTraining();
    else stopPlayback();

    int minFretPref = fretboard_->hasSelection() ? fretboard_->selection().minFret : 1;
    int eOpenPitch = STRING_TUNING[5].midi % 12;
    int baseFret = minFretPref + ((rootKey_ - eOpenPitch - minFretPref) % 12 + 12) % 12;
    if (baseFret == 0 && minFretPref > 0) baseFret += 12;
    if (baseFret > 15) baseFret = std::max(1, baseFret - 12);

    int aOpenPitch = STRING_TUNING[4].midi % 12;
    int aRootFret = minFretPref + ((rootKey_ - aOpenPitch - minFretPref) % 12 + 12) % 12;
    if (aRootFret > 15) aRootFret = std::max(1, aRootFret - 12);

    int f = std::min(NUM_FRETS - 6, baseFret);
    int fA = std::min(NUM_FRETS - 6, aRootFret);
    std::vector<RiffNote> riff;

    for (const auto& ws : WORLD_SCALES) {
        if (ws.id == id) {
            int sMin = std::max(0, baseFret - 1);
            int sMax = std::min(NUM_FRETS, baseFret + 4);
            for (int s = 5; s >= 0; --s) {
                for (int fr = sMin; fr <= sMax; ++fr) {
                    int midi = STRING_TUNING[s].midi + fr;
                    int rel = ((midi % 12) - rootKey_ + 12) % 12;
                    if (std::find(ws.intervals.begin(), ws.intervals.end(), rel) != ws.intervals.end()) {
                        riff.push_back(makeNote(s, fr, 0.5));
                    }
                }
            }
            if (scaleDescBtn_->isChecked()) std::reverse(riff.begin(), riff.end());
            if (scaleLoopBtn_->isChecked() && riff.size() > 1) {
                auto copy = riff;
                for (int i = static_cast<int>(copy.size()) - 2; i >= 0; --i) riff.push_back(copy[i]);
            }
            if (!riff.empty()) {
                riff.back().duration = 1.0;
                applyGeneratedRiff(riff);
            }
            return;
        }
    }

    std::vector<RiffNote> boxNotes;
    for (int s = 5; s >= 0; --s) {
        for (int fr = std::max(0, baseFret - 1); fr <= std::min(NUM_FRETS, baseFret + 4); ++fr) {
            if (fretboard_->isNoteInScale(STRING_TUNING[s].midi + fr)) {
                boxNotes.push_back(makeNote(s, fr, 0.5));
            }
        }
    }

    if (id == "pat_3nps") {
        for (int s = 5; s >= 0; --s) {
            int count = 0;
            for (const auto& n : boxNotes) {
                if (n.stringIdx == s && count < 3) {
                    riff.push_back(n);
                    ++count;
                }
            }
        }
    } else if (id == "pat_seq4") {
        for (size_t i = 0; i + 3 < boxNotes.size() && riff.size() < 24; ++i) {
            riff.push_back(boxNotes[i]);
            riff.push_back(boxNotes[i + 1]);
            riff.push_back(boxNotes[i + 2]);
            riff.push_back(boxNotes[i + 3]);
        }
    } else if (id == "pat_triplet") {
        for (size_t i = 0; i + 2 < boxNotes.size() && riff.size() < 24; ++i) {
            riff.push_back(boxNotes[i]);
            riff.push_back(boxNotes[i + 1]);
            riff.push_back(boxNotes[i + 2]);
        }
    } else if (id == "pat_thirds") {
        for (size_t i = 0; i + 2 < boxNotes.size() && riff.size() < 24; ++i) {
            riff.push_back(boxNotes[i]);
            riff.push_back(boxNotes[i + 2]);
        }
    } else if (id == "pat_pedal" && !boxNotes.empty()) {
        for (size_t i = 1; i < boxNotes.size() && riff.size() < 20; ++i) {
            riff.push_back(boxNotes[0]);
            riff.push_back(boxNotes[i]);
        }
    } else if (id == "pat_octaves") {
        int pairs[4][4] = {{5, baseFret, 3, baseFret + 2}, {4, aRootFret, 2, aRootFret + 2},
                           {3, baseFret + 2, 1, baseFret + 3}, {4, aRootFret + 2, 2, aRootFret + 4}};
        for (auto& pr : pairs) {
            riff.push_back(makeNote(pr[0], pr[1], 0.5));
            riff.push_back(makeNote(pr[2], pr[3], 0.5));
            riff.push_back(makeNote(pr[0], pr[1], 0.5));
            riff.push_back(makeNote(pr[2], pr[3], 0.5));
        }
    } else if (id == "pat_spider") {
        for (int s = 5; s >= 0; --s) {
            for (int d = 0; d < 4; ++d) riff.push_back(makeNote(s, baseFret + d, 0.5));
        }
    } else if (id == "rhy_blues_shuffle") {
        int fV = std::min(NUM_FRETS - 4, aRootFret + 2);
        riff = {
            makeNote(5, f, 0.65), makeNote(4, f + 2, 0.35), makeNote(5, f, 0.65), makeNote(4, f + 4, 0.35),
            makeNote(5, f, 0.65), makeNote(4, f + 2, 0.35), makeNote(5, f, 0.65), makeNote(4, f + 4, 0.35),
            makeNote(4, fA, 0.65), makeNote(3, fA + 2, 0.35), makeNote(4, fA, 0.65), makeNote(3, fA + 4, 0.35),
            makeNote(5, f, 0.65), makeNote(4, f + 2, 0.35), makeNote(4, fV, 0.65), makeNote(3, fV + 2, 0.35)
        };
    } else if (id == "rhy_rock_chug") {
        riff = {
            makeNote(5, f, 0.5), makeNote(5, f, 0.5), makeNote(4, f + 2, 0.5), makeNote(5, f, 0.5),
            makeNote(5, f, 0.5), makeNote(4, f + 2, 0.5), makeNote(5, f + 3, 0.5), makeNote(4, f + 2, 0.5),
            makeNote(5, f, 0.5), makeNote(5, f, 0.5), makeNote(4, f + 2, 0.5), makeNote(5, f, 0.5),
            makeNote(5, f + 5, 0.5), makeNote(5, f + 3, 0.5), makeNote(5, f, 1.0)
        };
    } else if (id == "rhy_gallop") {
        riff = {
            makeNote(5, f, 0.5), makeNote(5, f, 0.25), makeNote(5, f, 0.25),
            makeNote(5, f, 0.5), makeNote(5, f, 0.25), makeNote(5, f, 0.25),
            makeNote(4, f + 2, 0.5), makeNote(5, f, 0.25), makeNote(5, f, 0.25),
            makeNote(4, f + 3, 0.5), makeNote(4, f + 2, 0.5),
            makeNote(5, f + 3, 0.5), makeNote(5, f + 5, 1.0)
        };
    } else if (id == "rhy_funk_16th") {
        int fk = std::min(NUM_FRETS - 5, baseFret + 2);
        riff = {
            makeNote(2, fk, 0.5), makeNote(1, fk, 0.5), makeNote(0, fk + 3, 0.5), makeNote(1, fk, 0.5),
            makeNote(2, fk + 2, 0.5), makeNote(1, fk + 1, 0.5), makeNote(0, fk, 0.5), makeNote(2, fk, 0.5),
            makeNote(1, fk + 3, 0.5), makeNote(2, fk + 2, 0.5), makeNote(2, fk, 1.0)
        };
    } else if (id == "rhy_thrash_palm_mute") {
        riff = {
            makeNote(5, f, 0.25), makeNote(5, f, 0.25), makeNote(5, f, 0.25), makeNote(5, f + 1, 0.5),
            makeNote(5, f, 0.25), makeNote(5, f, 0.25), makeNote(5, f + 3, 0.5), makeNote(5, f + 1, 0.5),
            makeNote(4, f + 1, 0.5), makeNote(4, f + 2, 0.5), makeNote(5, f + 1, 0.5), makeNote(5, f, 1.0)
        };
    } else if (id == "solo_pent_box1") {
        riff = {
            makeNote(3, f, 0.5), makeNote(3, f + 2, 0.5), makeNote(2, f, 0.5), makeNote(2, f + 2, 0.5),
            makeNote(1, f, 0.5), makeNote(1, f + 3, 0.5), makeNote(0, f, 0.5), makeNote(0, f + 3, 1.0),
            makeNote(0, f, 0.5), makeNote(1, f + 3, 0.5), makeNote(1, f, 0.5), makeNote(2, f + 2, 0.5),
            makeNote(2, f, 0.5), makeNote(3, f + 2, 1.0)
        };
    } else if (id == "solo_bb_box") {
        int bb = std::min(NUM_FRETS - 4, baseFret + 2);
        riff = {
            makeNote(2, bb, 0.5), makeNote(1, bb, 0.75), makeNote(1, bb + 2, 0.75), makeNote(0, bb, 1.0),
            makeNote(0, bb + 3, 0.5), makeNote(0, bb, 0.5), makeNote(1, bb + 2, 0.5), makeNote(1, bb, 1.0)
        };
    } else if (id == "solo_neoclassical") {
        riff = {
            makeNote(0, f + 5, 0.5), makeNote(0, f + 3, 0.5), makeNote(0, f + 1, 0.5), makeNote(0, f, 0.5),
            makeNote(0, f + 3, 0.5), makeNote(0, f + 1, 0.5), makeNote(0, f, 0.5), makeNote(1, f + 3, 0.5),
            makeNote(1, f, 0.5), makeNote(2, f + 2, 0.5), makeNote(2, f + 1, 0.5), makeNote(2, f + 2, 1.0)
        };
    } else if (id == "solo_evh_tapping") {
        int tp = std::min(NUM_FRETS, baseFret + 8);
        riff = {
            makeNote(1, tp, 0.25), makeNote(1, f, 0.25), makeNote(1, f + 3, 0.25),
            makeNote(1, tp, 0.25), makeNote(1, f, 0.25), makeNote(1, f + 3, 0.25),
            makeNote(0, tp, 0.25), makeNote(0, f, 0.25), makeNote(0, f + 3, 0.25),
            makeNote(0, tp, 0.25), makeNote(0, f, 0.25), makeNote(0, f + 5, 1.0)
        };
    } else if (id == "solo_santana") {
        riff = {
            makeNote(2, f, 0.5), makeNote(2, f + 2, 0.5), makeNote(1, f, 1.0),
            makeNote(1, f + 2, 0.5), makeNote(1, f + 3, 0.5), makeNote(0, f, 1.0),
            makeNote(0, f + 2, 0.5), makeNote(0, f + 3, 0.5), makeNote(0, f + 5, 1.0),
            makeNote(1, f + 3, 1.0)
        };
    }

    if (!riff.empty()) {
        applyGeneratedRiff(riff);
    }
}

void MainWindow::auditionSingleNote(int stringIdx, int fret) {
    int midi = STRING_TUNING[stringIdx].midi + fret;
    synth_->playNote(midi, 0.45, stringIdx, instrument_);
    fretboard_->setActiveNote(stringIdx, fret);
    if (noteHintOverlay_) noteHintOverlay_->flashNote(NOTE_NAMES[midi % 12]);

    QTimer::singleShot(320, this, [this]() {
        if (!isPlaying_) fretboard_->clearActiveNote();
    });
}

void MainWindow::appendNoteToRiff(int stringIdx, int fret) {
    if (isTraining_) stopTraining();
    else if (isPlaying_) stopPlayback();

    generatedRiff_.push_back(makeNote(stringIdx, fret, 0.5, true));
    if (generatedRiff_.size() >= 4 && generatedRiff_.size() <= 64) {
        notesSpin_->setValue(static_cast<int>(generatedRiff_.size()));
    }
    playBtn_->setEnabled(!generatedRiff_.empty());
    copyTabBtn_->setEnabled(!generatedRiff_.empty());

    fretboard_->setRiffNotes(generatedRiff_);
    auditionSingleNote(stringIdx, fret);
    tabWidget_->setRiff(generatedRiff_, rootKey_, currentIntervals_);
}

void MainWindow::removeNoteFromRiff(int targetIndex, int stringIdx, int fret) {
    if (generatedRiff_.empty()) return;
    if (isTraining_) stopTraining();
    else if (isPlaying_) stopPlayback();

    int idx = targetIndex;
    if (idx == -1 && stringIdx >= 0 && fret >= 0) {
        for (int i = static_cast<int>(generatedRiff_.size()) - 1; i >= 0; --i) {
            if (generatedRiff_[i].stringIdx == stringIdx && generatedRiff_[i].fret == fret) {
                idx = i;
                break;
            }
        }
        if (idx == -1) idx = static_cast<int>(generatedRiff_.size()) - 1;
    }

    if (idx >= 0 && idx < static_cast<int>(generatedRiff_.size())) {
        generatedRiff_.erase(generatedRiff_.begin() + idx);
        fretboard_->setRiffNotes(generatedRiff_);
        playBtn_->setEnabled(!generatedRiff_.empty());
        copyTabBtn_->setEnabled(!generatedRiff_.empty());
        tabWidget_->setActiveStep(-1);
        tabWidget_->setRiff(generatedRiff_, rootKey_, currentIntervals_);
    }
}

void MainWindow::clearAllNotesAndSelection() {
    if (isTraining_) stopTraining();
    else stopPlayback();

    fretboard_->clearSelection();
    generatedRiff_.clear();
    fretboard_->setRiffNotes(generatedRiff_);
    patternCombo_->setCurrentIndex(0);
    playBtn_->setEnabled(false);
    copyTabBtn_->setEnabled(false);
    tabWidget_->setActiveStep(-1);
    tabScroll_->horizontalScrollBar()->setValue(0);
    tabWidget_->setRiff(generatedRiff_, rootKey_, currentIntervals_);
}

void MainWindow::clearPlaybackTimers() {
    for (auto* t : playbackTimers_) {
        t->stop();
        t->deleteLater();
    }
    playbackTimers_.clear();
    if (metronomeTimer_) {
        metronomeTimer_->stop();
        metronomeTimer_->deleteLater();
        metronomeTimer_ = nullptr;
    }
}

void MainWindow::scheduleSingleTimer(int delayMs, std::function<void()> fn) {
    auto* timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, std::move(fn));
    timer->start(std::max(0, delayMs));
    playbackTimers_.push_back(timer);
}

void MainWindow::scrollTabToStep(int stepIdx) {
    tabWidget_->setActiveStep(stepIdx);
    double cx = tabWidget_->stepX(stepIdx);
    int viewW = tabScroll_->viewport()->width();
    int curScroll = tabScroll_->horizontalScrollBar()->value();

    if (cx > curScroll + viewW * 0.82) {
        tabScroll_->horizontalScrollBar()->setValue(std::max(0, static_cast<int>(cx - viewW * 0.20)));
    } else if (cx < curScroll + viewW * 0.12 && curScroll > 0) {
        tabScroll_->horizontalScrollBar()->setValue(0);
    }
}

void MainWindow::playPreviewAt400Bpm() {
    if (generatedRiff_.empty()) return;
    stopPlayback();

    isPlaying_ = true;
    playBtn_->setEnabled(false);
    stopBtn_->setEnabled(true);

    const double beatSec = 60.0 / 400.0;
    double elapsedMs = 0.0;

    for (size_t i = 0; i < generatedRiff_.size(); ++i) {
        const auto note = generatedRiff_[i];
        double noteDurSec = note.duration * beatSec;
        int step = static_cast<int>(i);

        scheduleSingleTimer(static_cast<int>(elapsedMs), [this, note, noteDurSec, step]() {
            fretboard_->setActiveNote(note.stringIdx, note.fret);
            if (noteHintOverlay_) noteHintOverlay_->flashNote(note.noteName);
            scrollTabToStep(step);
            synth_->playNote(note.midi, noteDurSec, note.stringIdx, instrument_);
        });
        elapsedMs += noteDurSec * 1000.0;
    }

    scheduleSingleTimer(static_cast<int>(elapsedMs + 220), [this]() {
        stopPlayback();
    });
}

void MainWindow::playRiff() {
    if (generatedRiff_.empty()) return;
    stopPlayback();

    isPlaying_ = true;
    playBtn_->setEnabled(false);
    stopBtn_->setEnabled(true);

    int activeBpm = speederEnabled_ ? currentTrainBpm_ : bpm_;
    double beatSec = 60.0 / activeBpm;
    double elapsedMs = 0.0;

    for (size_t i = 0; i < generatedRiff_.size(); ++i) {
        const auto note = generatedRiff_[i];
        double noteDurSec = note.duration * beatSec;
        int step = static_cast<int>(i);

        scheduleSingleTimer(static_cast<int>(elapsedMs), [this, note, noteDurSec, step]() {
            fretboard_->setActiveNote(note.stringIdx, note.fret);
            if (noteHintOverlay_) noteHintOverlay_->flashNote(note.noteName);
            scrollTabToStep(step);
            synth_->playNote(note.midi, noteDurSec, note.stringIdx, instrument_);
        });
        elapsedMs += noteDurSec * 1000.0;
    }

    double pauseBeats = speederEnabled_ ? loopPauseSpin_->value() : 1.0;
    double pauseMs = loopEnabled_ ? (pauseBeats * beatSec * 1000.0) : 0.0;

    if (loopEnabled_) {
        scheduleSingleTimer(static_cast<int>(elapsedMs), [this]() {
            fretboard_->clearActiveNote();
            tabWidget_->setActiveStep(-1);
            tabScroll_->horizontalScrollBar()->setValue(0);
        });
        scheduleSingleTimer(static_cast<int>(elapsedMs + pauseMs), [this]() {
            if (isPlaying_ && loopEnabled_) playRiff();
            else stopPlayback();
        });
    } else {
        scheduleSingleTimer(static_cast<int>(elapsedMs + 250), [this]() {
            stopPlayback();
        });
    }
}

void MainWindow::stopPlayback() {
    clearPlaybackTimers();
    isPlaying_ = false;
    fretboard_->clearActiveNote();
    playBtn_->setEnabled(!generatedRiff_.empty());
    stopBtn_->setEnabled(false);
    tabWidget_->setActiveStep(-1);
    tabScroll_->horizontalScrollBar()->setValue(0);
}

void MainWindow::updateSpeederMetricsUi() {
    int bpmDelta = std::max(0, higherBpm_ - lowerBpm_);
    double totalTrainMs = std::max(1000.0, trainTimeSpin_->value() * 60.0 * 1000.0);
    int stepInc = 1;
    double stepDurMs = totalTrainMs;

    if (bpmDelta > 0) {
        int maxSteps = std::max(1, static_cast<int>(std::floor(totalTrainMs / 1000.0)));
        stepInc = std::max(1, static_cast<int>(std::ceil(static_cast<double>(bpmDelta) / maxSteps)));
        int numSteps = std::max(1, static_cast<int>(std::ceil(static_cast<double>(bpmDelta) / stepInc)));
        stepDurMs = totalTrainMs / numSteps;
    }

    speederRangeLabel_->setText(QString("%1 – %2 BPM").arg(lowerBpm_).arg(higherBpm_));
    speederStepLabel_->setText(QString("Step: +%1 BPM / %2s").arg(stepInc).arg(stepDurMs / 1000.0, 0, 'f', 1));

    if (!isTraining_) {
        currentTrainBpm_ = lowerBpm_;
        bpmStepInc_ = stepInc;
        pendingBpmSteps_ = 0;
        trainRemainingSec_ = trainTimeSpin_->value() * 60.0;
    }

    int rem = std::max(0, static_cast<int>(std::ceil(trainRemainingSec_)));
    speederCurrentBpmLabel_->setText(QString("Current BPM: %1 BPM").arg(currentTrainBpm_));
    speederRemainingLabel_->setText(QString("Remaining: %1:%2")
        .arg(rem / 60, 2, 10, QChar('0'))
        .arg(rem % 60, 2, 10, QChar('0')));
    speederSlider_->setCurrentBpmMarker(currentTrainBpm_);
}

void MainWindow::toggleSpeederGroup(bool enabled) {
    speederEnabled_ = enabled;
    if (!enabled && isTraining_) stopTraining();
    else if (isPlaying_) stopPlayback();

    if (speederGroupBox_) {
        speederGroupBox_->setProperty("speederActive", enabled);
        speederGroupBox_->style()->unpolish(speederGroupBox_);
        speederGroupBox_->style()->polish(speederGroupBox_);
        speederGroupBox_->update();
    }

    bpmSlider_->setEnabled(!enabled);
    speederSlider_->setEnabled(enabled);
    trainTimeSpin_->setEnabled(enabled);
    loopPauseSpin_->setEnabled(enabled);
    metronomeBtn_->setEnabled(enabled);
    metroVolSlider_->setEnabled(enabled);
    beginTrainBtn_->setEnabled(enabled);
    updateSpeederMetricsUi();
}

void MainWindow::playSpeederLoopIteration() {
    if (!isTraining_ || generatedRiff_.empty()) return;

    if (pendingBpmSteps_ > 0 && currentTrainBpm_ < higherBpm_) {
        currentTrainBpm_ = std::min(higherBpm_, currentTrainBpm_ + pendingBpmSteps_ * bpmStepInc_);
        pendingBpmSteps_ = 0;
        updateSpeederMetricsUi();
    }

    clearPlaybackTimers();
    isPlaying_ = true;
    playBtn_->setEnabled(false);
    stopBtn_->setEnabled(true);

    int activeBpm = currentTrainBpm_;
    double beatSec = 60.0 / activeBpm;
    double elapsedMs = 0.0;

    for (size_t i = 0; i < generatedRiff_.size(); ++i) {
        const auto note = generatedRiff_[i];
        double noteDurSec = note.duration * beatSec;
        int step = static_cast<int>(i);

        scheduleSingleTimer(static_cast<int>(elapsedMs), [this, note, noteDurSec, step]() {
            if (!isTraining_) return;
            fretboard_->setActiveNote(note.stringIdx, note.fret);
            if (noteHintOverlay_) noteHintOverlay_->flashNote(note.noteName);
            scrollTabToStep(step);
            synth_->playNote(note.midi, noteDurSec, note.stringIdx, instrument_);
        });
        elapsedMs += noteDurSec * 1000.0;
    }

    double pauseMs = loopPauseSpin_->value() * beatSec * 1000.0;

    if (metronomeEnabled_) {
        synth_->playMetronomeBell(metronomeVol_);
        metronomeTimer_ = new QTimer(this);
        connect(metronomeTimer_, &QTimer::timeout, this, [this]() {
            if (isPlaying_) synth_->playMetronomeBell(metronomeVol_);
        });
        metronomeTimer_->start(static_cast<int>((60.0 / activeBpm) * 1000.0));
    }

    scheduleSingleTimer(static_cast<int>(elapsedMs), [this]() {
        if (!isTraining_) return;
        fretboard_->clearActiveNote();
        tabWidget_->setActiveStep(-1);
        tabScroll_->horizontalScrollBar()->setValue(0);
    });

    scheduleSingleTimer(static_cast<int>(elapsedMs + pauseMs), [this]() {
        if (isTraining_) playSpeederLoopIteration();
    });
}

void MainWindow::startTraining() {
    if (!speederEnabled_) return;
    if (generatedRiff_.empty()) {
        generateRiff();
        if (generatedRiff_.empty()) return;
    }

    stopPlayback();
    updateSpeederMetricsUi();

    int bpmDelta = std::max(0, higherBpm_ - lowerBpm_);
    double totalTrainMs = std::max(1000.0, trainTimeSpin_->value() * 60.0 * 1000.0);
    int stepInc = 1;
    double stepDurMs = totalTrainMs;
    if (bpmDelta > 0) {
        int maxSteps = std::max(1, static_cast<int>(std::floor(totalTrainMs / 1000.0)));
        stepInc = std::max(1, static_cast<int>(std::ceil(static_cast<double>(bpmDelta) / maxSteps)));
        int numSteps = std::max(1, static_cast<int>(std::ceil(static_cast<double>(bpmDelta) / stepInc)));
        stepDurMs = totalTrainMs / numSteps;
    }

    isTraining_ = true;
    currentTrainBpm_ = lowerBpm_;
    bpmStepInc_ = stepInc;
    pendingBpmSteps_ = 0;
    trainRemainingSec_ = trainTimeSpin_->value() * 60.0;
    trainStepDurationMs_ = stepDurMs;
    trainStepElapsedMs_ = 0.0;
    trainClock_.start();
    trainLastTickMs_ = trainClock_.elapsed();

    beginTrainBtn_->setObjectName("DangerBtn");
    beginTrainBtn_->setStyleSheet("background:#ef4444; color:#ffffff; border:none; border-radius:6px; font-weight:700;");
    beginTrainBtn_->setText("■ Stop Train");

    updateSpeederMetricsUi();
    playSpeederLoopIteration();

    trainTickTimer_ = new QTimer(this);
    connect(trainTickTimer_, &QTimer::timeout, this, [this]() {
        if (!isTraining_) return;
        qint64 now = trainClock_.elapsed();
        double deltaMs = static_cast<double>(now - trainLastTickMs_);
        trainLastTickMs_ = now;

        trainRemainingSec_ = std::max(0.0, trainRemainingSec_ - deltaMs / 1000.0);
        trainStepElapsedMs_ += deltaMs;

        if (trainRemainingSec_ <= 0.0) {
            updateSpeederMetricsUi();
            stopTraining();
            return;
        }

        while (trainStepElapsedMs_ >= trainStepDurationMs_) {
            trainStepElapsedMs_ -= trainStepDurationMs_;
            pendingBpmSteps_ += 1;
        }
        updateSpeederMetricsUi();
    });
    trainTickTimer_->start(100);
}

void MainWindow::stopTraining() {
    if (trainTickTimer_) {
        trainTickTimer_->stop();
        trainTickTimer_->deleteLater();
        trainTickTimer_ = nullptr;
    }
    isTraining_ = false;
    pendingBpmSteps_ = 0;
    stopPlayback();

    beginTrainBtn_->setObjectName("EmeraldPrimary");
    beginTrainBtn_->setStyleSheet("");
    beginTrainBtn_->setText("▶ Begin Train");
    updateSpeederMetricsUi();
}

QString MainWindow::getPlainTextTab() const {
    QStringList lines;
    for (const auto& s : STRING_TUNING) {
        lines << (s.name + "|-");
    }
    for (size_t i = 0; i < generatedRiff_.size(); ++i) {
        const auto& n = generatedRiff_[i];
        QString fStr = QString::number(n.fret);
        int colW = fStr.length() + (n.duration > 0.5 ? 3 : 2);
        for (int s = 0; s < NUM_STRINGS; ++s) {
            if (s == n.stringIdx) {
                lines[s] += fStr + QString(colW - fStr.length(), '-');
            } else {
                lines[s] += QString(colW, '-');
            }
        }
        if ((i + 1) % 8 == 0 && i + 1 < generatedRiff_.size()) {
            for (int s = 0; s < NUM_STRINGS; ++s) lines[s] += "|-";
        }
    }
    for (int s = 0; s < NUM_STRINGS; ++s) lines[s] += "|";
    return lines.join("\n");
}
