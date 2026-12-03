#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "MusicTheory.h"
#include "AudioSynthEngine.h"
#include "CustomWidgets.h"
#include "ScorePlayerWidget.h"

#include <QMainWindow>
#include <QTabWidget>
#include <QMenu>
#include <QAction>
#include <QLabel>
#include <QComboBox>
#include <QPushButton>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QSlider>
#include <QScrollArea>
#include <QFrame>
#include <QResizeEvent>
#include <QTimer>
#include <QElapsedTimer>
#include <vector>
#include <random>
#include <functional>

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    static constexpr int MAX_RECENT_FILES = 10;

    AudioSynthEngine* synth_ = nullptr;
    std::mt19937 rng_;

    QString currentFilePath_;
    QMenu* recentFilesMenu_ = nullptr;
    QAction* saveAction_ = nullptr;
    QAction* saveAsAction_ = nullptr;
    QAction* openAction_ = nullptr;

    int rootKey_ = 7; // G
    QString instrument_ = "classic_guitar";
    std::vector<int> currentIntervals_ = {0, 3, 5, 7, 10};
    int bpm_ = 120;
    std::vector<RiffNote> generatedRiff_;

    bool isPlaying_ = false;
    bool loopEnabled_ = false;
    bool previewMode_ = false;
    bool viewNotesMode_ = false;
    bool addNotesMode_ = false;
    bool hintMode_ = false;
    bool speederEnabled_ = false;
    bool isTraining_ = false;
    bool metronomeEnabled_ = false;
    double metronomeVol_ = 1.0;

    int lowerBpm_ = 80;
    int higherBpm_ = 140;
    int currentTrainBpm_ = 80;
    int bpmStepInc_ = 1;
    int pendingBpmSteps_ = 0;
    double trainRemainingSec_ = 300.0;
    double trainStepDurationMs_ = 5000.0;
    double trainStepElapsedMs_ = 0.0;
    qint64 trainLastTickMs_ = 0;

    std::vector<QTimer*> playbackTimers_;
    QTimer* metronomeTimer_ = nullptr;
    QTimer* trainTickTimer_ = nullptr;
    QElapsedTimer trainClock_;

    QTabWidget* mainTabs_ = nullptr;
    QWidget* riffTabPage_ = nullptr;
    ScorePlayerTab* scorePlayerTab_ = nullptr;

    QLabel* selectionBadgeLabel_ = nullptr;
    QPushButton* clearSelectionTopBtn_ = nullptr;

    QComboBox* keyCombo_ = nullptr;
    QComboBox* instrumentCombo_ = nullptr;
    QComboBox* scaleCombo_ = nullptr;
    QSpinBox* notesSpin_ = nullptr;
    QSlider* bpmSlider_ = nullptr;
    QLabel* bpmValueLabel_ = nullptr;
    QComboBox* patternCombo_ = nullptr;

    QPushButton* generateRiffBtn_ = nullptr;
    QPushButton* generateScaleBtn_ = nullptr;
    QPushButton* scaleDescBtn_ = nullptr;
    QPushButton* scaleLoopBtn_ = nullptr;
    QPushButton* clearAllBtn_ = nullptr;
    QPushButton* previewBtn_ = nullptr;
    QPushButton* viewNotesBtn_ = nullptr;

    QFrame* speederGroupBox_ = nullptr;
    QPushButton* speederEnableBtn_ = nullptr;
    QLabel* speederCurrentBpmLabel_ = nullptr;
    QLabel* speederRemainingLabel_ = nullptr;
    QLabel* speederStepLabel_ = nullptr;
    QLabel* speederRangeLabel_ = nullptr;
    DualRangeSlider* speederSlider_ = nullptr;
    QSpinBox* trainTimeSpin_ = nullptr;
    QDoubleSpinBox* loopPauseSpin_ = nullptr;
    QPushButton* metronomeBtn_ = nullptr;
    QSlider* metroVolSlider_ = nullptr;
    QPushButton* beginTrainBtn_ = nullptr;

    QLabel* fretboardHintLabel_ = nullptr;
    QPushButton* hideNotesBtn_ = nullptr;
    FretboardWidget* fretboard_ = nullptr;
    QLabel* selectionInfoLabel_ = nullptr;

    QPushButton* addNotesBtn_ = nullptr;
    QPushButton* hintBtn_ = nullptr;
    QFrame* fretCard_ = nullptr;
    QFrame* tabCard_ = nullptr;
    NoteHintOverlay* noteHintOverlay_ = nullptr;
    QPushButton* clearRiffNotesBtn_ = nullptr;
    QPushButton* playBtn_ = nullptr;
    QPushButton* loopBtn_ = nullptr;
    QPushButton* stopBtn_ = nullptr;
    QPushButton* copyTabBtn_ = nullptr;
    QScrollArea* tabScroll_ = nullptr;
    TablatureWidget* tabWidget_ = nullptr;
    QLabel* footerHelpLabel_ = nullptr;

    void applyDarkStylesheet();
    void setupMenus();
    void buildUi();
    void repositionHintOverlay();
    QLabel* makeFieldLabel(const QString& text);
    void populatePatternCombo();
    void connectSignals();

    void updateWindowTitle();
    void updateRecentFilesMenu();
    void addRecentFile(const QString& filePath);
    void openFileDialog();
    bool loadGhtbFile(const QString& filePath);
    void saveFile();
    void saveFileAs();
    bool writeGhtbFile(const QString& filePath);
    void showAboutDialog();

    RiffNote makeNote(int stringIdx, int fret, double duration = 0.5, bool isCustom = false) const;
    std::vector<RiffNote> getCandidateNotes() const;
    void applyGeneratedRiff(const std::vector<RiffNote>& riff);
    void generateRiff();
    void generateScaleInSelection();
    void generatePresetPattern(const QString& id);

    void auditionSingleNote(int stringIdx, int fret);
    void appendNoteToRiff(int stringIdx, int fret);
    void removeNoteFromRiff(int targetIndex, int stringIdx, int fret);
    void clearAllNotesAndSelection();

    void clearPlaybackTimers();
    void scheduleSingleTimer(int delayMs, std::function<void()> fn);
    void scrollTabToStep(int stepIdx);

    void playPreviewAt400Bpm();
    void playRiff();
    void stopPlayback();

    void updateSpeederMetricsUi();
    void toggleSpeederGroup(bool enabled);
    void playSpeederLoopIteration();
    void startTraining();
    void stopTraining();

    QString getPlainTextTab() const;
};

#endif // MAINWINDOW_H
