#pragma once

// Preferences: how TenSense writes the files it exports, kept between
// sessions in one small JSON file. They never change an analysis, and
// never a record: a record's files keep the one format their
// specification gives, so any program reads every record alike.
//
// Now: the CSV style of exports (2026-12-16, David). A spreadsheet set to
// Swedish, German, French and many other languages expects a comma for
// decimals and a semicolon between columns, and reads a point-and-comma
// file into one column.

#include <QChar>
#include <QString>

namespace ts::core {

struct CsvFormat {
    QChar separator = ',';  // ',', ';' or '\t'
    QChar decimal = '.';    // '.' or ','
    bool operator==(const CsvFormat &o) const = default;
};

// Why a format cannot be written, or empty: a separator or decimal mark
// TenSense does not offer, or a comma for both (a cell 1,5 would read as
// two cells).
QString csvFormatProblem(const CsvFormat &f);
// In words, for the screen and the status bar: "comma between columns,
// point for decimals".
QString csvFormatInWords(const CsvFormat &f);

struct Preferences {
    CsvFormat csv;
    bool operator==(const Preferences &o) const = default;
};

struct LoadedPreferences {
    Preferences preferences;  // TenSense's own when there is a problem
    QString problem;          // a file that is damaged, newer or holds a refused value: said, not used
};

// The preferences file: preferences.json in the user's configuration
// folder for TenSense.
QString preferencesPath();
// Tests point this elsewhere so they never touch the real file.
void setPreferencesPathForTesting(const QString &path);

// No file yet: TenSense's own preferences, and no problem.
LoadedPreferences loadPreferences();
// Empty on success, else why the file could not be written.
QString savePreferences(const Preferences &p);

} // namespace ts::core
