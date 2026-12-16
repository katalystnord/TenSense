#pragma once

// Reading a testing machine's export: a delimited text file of columns.
//
// Machines write these in many dialects: comma or semicolon or tab, decimal
// point or comma, a preamble of key;value lines, a units row under the
// names or units inside the names. readTable() finds all of that by itself
// and keeps the file's own names; nothing is renamed or resampled
// (tenet 10). toTension() then maps two of its columns to force and
// extension, in SI, as the analysis expects.

#include "analysis/Tension.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace ts::core {

struct PreambleEntry {
    QString key;
    QString value;
    QString unit;
};

// A result the machine's software wrote into its export (Bluehill's
// "Results Table"), kept exactly as written: the file's own result, never
// TenSense's, and never used by the analysis.
struct FileResult {
    QString table;   // the block's title, e.g. "Results Table 1"
    QString row;     // the row's first cell: the specimen number, "Mean", ...
    QString name;    // the column's name, e.g. "Maximum Force"
    QString unit;    // as written, brackets removed; empty when none
    QString value;   // as written: "285.30", "-----", a label
};

struct Table {
    QString path;
    QByteArray sha256;                         // of the file as read, hex
    QStringList names;                         // one per column, as written
    QStringList units;                         // one per column; empty when none given
    std::vector<std::vector<double>> columns;  // NaN for an empty cell
    std::vector<PreambleEntry> preamble;       // key;value[;unit] lines above the header
    std::vector<FileResult> results;           // the software's own results tables
    QStringList notes;                         // what reading the file decided, in words
    QChar delimiter;
    QChar decimal;
    // A file of several specimens side by side (Shimadzu Trapezium): their
    // titles as written, and the one this table holds. Both empty when the
    // file holds one.
    QStringList fileSpecimens;
    QString fileSpecimen;
};

struct TableOrError {
    std::optional<Table> table;
    QString error;
};

// fileSpecimen: which of a file's specimens side by side to read, by its
// title; empty reads the first. A title the file does not have is an error.
TableOrError readTable(const QString &path, const QString &fileSpecimen = {});

// A value with its unit, e.g. "120.6 mm2" or "50mm". The unit is required.
std::optional<double> parseQuantity(const QString &text, const QString &dimension);

// The SI factor for a unit of a dimension ("force", "length", "area"), or
// nothing when the unit is not known for that dimension.
std::optional<double> siFactor(const QString &unit, const QString &dimension);

struct TensionMapping {
    QString force;            // column name; empty: found by name
    QString extension;
    QString forceUnit;        // overrides the file's; empty: from the file
    QString extensionUnit;
    std::optional<double> area;         // m^2; empty: from the preamble (So)
    std::optional<double> gaugeLength;  // m; empty: from the preamble (Le)
    // False for the curve modes, whose geometry is not an area and a gauge
    // length: the columns and units are mapped and the geometry left at 0
    // (the gauge length at 1 for a strain column).
    bool needsGeometry = true;
    // The machine's own time column, kept beside the record's channels as
    // t_source_s (test record spec, section 4). Optional: a file without one
    // imports exactly as before. Empty: found by name, and left out (with a
    // note) when the name finds several or the unit is not a time; named
    // here, a missing column or an unreadable unit is an error instead.
    QString time;
    QString timeUnit;     // overrides the file's; empty: from the file
    bool noTime = false;  // the person chose no time column
};

struct TensionImport {
    ts::analysis::TensionInput input;
    QString forceColumn, extensionColumn;
    QString forceUnit, extensionUnit;  // as used, from the file or the mapping
    bool extensionIsStrain = false;    // the column was a strain (%): gauge length 1
    // The machine's time, one per sample, in seconds as the machine counted
    // them: its own zero, never shifted. Empty when no time column was used.
    QString timeColumn, timeUnit;
    std::vector<double> time;
    QStringList notes;   // how each choice was made, for the report
    QString error;       // non-empty: nothing usable was produced
};

TensionImport toTension(const Table &table, const TensionMapping &mapping);

// The pieces of toTension() a person confirms one by one in the window.
//
// The column whose name says it is force (or extension), by the same rule
// toTension() uses; empty when no column or several fit, with why.
QString guessForceColumn(const Table &table, QString *why = nullptr);
QString guessExtensionColumn(const Table &table, QString *why = nullptr);
QString guessTimeColumn(const Table &table, QString *why = nullptr);
// The unit the file states for a column (units row, or a known unit after
// the last underscore of its name); empty when it states none.
QString columnUnit(const Table &table, const QString &column);
// A quantity the file's preamble states under one of keys, in SI; key is
// set to the key found.
std::optional<double> preambleQuantity(const Table &table, const QStringList &keys,
                                       const QString &dimension, QString *key = nullptr);
// A result the file's software states (FileResult) under one of names, in
// SI; nothing when absent, not a number ("-----") or in an unknown unit.
std::optional<double> fileResultQuantity(const Table &table, const QStringList &names,
                                         const QString &dimension, const FileResult **found = nullptr);
// The units TenSense reads for a dimension ("force", "length", "strain"),
// most common first.
QStringList knownUnits(const QString &dimension);

} // namespace ts::core
