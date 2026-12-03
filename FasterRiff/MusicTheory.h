#ifndef MUSICTHEORY_H
#define MUSICTHEORY_H

#include <QString>
#include <QStringList>
#include <vector>

static const QStringList NOTE_NAMES = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

struct StringInfo {
    QString name;
    int midi;
};

static const std::vector<StringInfo> STRING_TUNING = {
    {"e", 64}, // High e (String 1, index 0)
    {"B", 59}, // B3
    {"G", 55}, // G3
    {"D", 50}, // D3
    {"A", 45}, // A2
    {"E", 40}  // Low E (String 6, index 5)
};

struct ScaleDef {
    QString id;
    QString label;
    std::vector<int> intervals;
};

static const std::vector<ScaleDef> MAIN_SCALES = {
    {"minor_pentatonic", "Minor Pentatonic",        {0, 3, 5, 7, 10}},
    {"major_pentatonic", "Major Pentatonic",        {0, 2, 4, 7, 9}},
    {"blues",            "Blues Scale",             {0, 3, 5, 6, 7, 10}},
    {"natural_minor",    "Natural Minor (Aeolian)", {0, 2, 3, 5, 7, 8, 10}},
    {"major",            "Major (Ionian)",          {0, 2, 4, 5, 7, 9, 11}},
    {"dorian",           "Dorian",                  {0, 2, 3, 5, 7, 9, 10}},
    {"mixolydian",       "Mixolydian",              {0, 2, 4, 5, 7, 9, 10}}
};

static const std::vector<ScaleDef> WORLD_SCALES = {
    {"scl_major",             "Major (Ionian)",                  {0, 2, 4, 5, 7, 9, 11}},
    {"scl_natural_minor",     "Natural Minor (Aeolian)",         {0, 2, 3, 5, 7, 8, 10}},
    {"scl_harmonic_minor",    "Harmonic Minor",                  {0, 2, 3, 5, 7, 8, 11}},
    {"scl_melodic_minor",     "Melodic Minor (Jazz Minor)",      {0, 2, 3, 5, 7, 9, 11}},
    {"scl_major_pentatonic",  "Major Pentatonic",                {0, 2, 4, 7, 9}},
    {"scl_minor_pentatonic",  "Minor Pentatonic",                {0, 3, 5, 7, 10}},
    {"scl_blues",             "Blues Scale",                     {0, 3, 5, 6, 7, 10}},
    {"scl_dorian",            "Dorian Mode",                     {0, 2, 3, 5, 7, 9, 10}},
    {"scl_phrygian",          "Phrygian Mode",                   {0, 1, 3, 5, 7, 8, 10}},
    {"scl_lydian",            "Lydian Mode",                     {0, 2, 4, 6, 7, 9, 11}},
    {"scl_mixolydian",        "Mixolydian Mode",                 {0, 2, 4, 5, 7, 9, 10}},
    {"scl_locrian",           "Locrian Mode",                    {0, 1, 3, 5, 6, 8, 10}},
    {"scl_phrygian_dominant", "Spanish / Phrygian Dominant",     {0, 1, 4, 5, 7, 8, 10}},
    {"scl_hungarian_minor",   "Hungarian Gypsy Minor",           {0, 2, 3, 6, 7, 8, 11}},
    {"scl_double_harmonic",   "Arabic / Hijaz Kar",              {0, 1, 4, 5, 7, 8, 11}},
    {"scl_persian",           "Persian Scale",                   {0, 1, 4, 5, 6, 8, 11}},
    {"scl_hirajoshi",         "Japanese Hirajoshi",              {0, 2, 3, 7, 8}},
    {"scl_in_sen",            "Japanese In-Sen",                 {0, 1, 5, 7, 10}},
    {"scl_yo",                "Japanese Yo Scale",               {0, 2, 5, 7, 9}},
    {"scl_chinese",           "Chinese Pentatonic (Gong)",       {0, 4, 6, 7, 11}},
    {"scl_pelog",             "Balinese Pelog",                  {0, 1, 3, 7, 8}},
    {"scl_bhairav",           "Indian Raga Bhairav",             {0, 1, 4, 5, 7, 8, 11}},
    {"scl_klezmer",           "Jewish Klezmer (Freygish)",       {0, 1, 4, 5, 7, 8, 10}},
    {"scl_whole_tone",        "Whole Tone Scale",                {0, 2, 4, 6, 8, 10}},
    {"scl_diminished",        "Diminished (Half-Whole)",         {0, 1, 3, 4, 6, 7, 9, 10}}
};

static constexpr int NUM_FRETS = 22;
static constexpr int NUM_STRINGS = 6;
static const std::vector<int> INLAY_FRETS = {3, 5, 7, 9, 12, 15, 17, 19, 21};
static const std::vector<int> HIGHLIGHT_FRET_NUMBERS = {5, 7, 9, 12, 16};

struct RiffNote {
    int stringIdx = 0;
    int fret = 0;
    int midi = 64;
    QString noteName;
    bool isRoot = false;
    double duration = 0.5;
    bool isCustom = false;
};

struct FretSelection {
    int minString = 0;
    int maxString = 5;
    int minFret = 0;
    int maxFret = 22;
};

#endif // MUSICTHEORY_H
