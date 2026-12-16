#pragma once

// Exports for other tools (ROADMAP Phase 4; docs/specs/exports-v1.md).
// Every export is made from an analysis and says, inside the file, where
// it came from and that it is derived: the test record stays the record.
//
//  - The hardening curve: true stress against true plastic strain, from
//    initial yield to the maximum force, for FreeCAD FEM's YieldPoints and
//    CalculiX's *PLASTIC. Tension only.
//  - A FreeCAD material card (.FCMat): the measured elastic and strength
//    values, nothing that was not measured.
//  - The analysed curve as VTK XML PolyData (.vtp), for VTK tools (GridForge,
//    PyVista, ParaView).
//  - The analysed curve as CSV, for spreadsheets and scripts.

#include "core/Preferences.h"
#include "core/Session.h"

#include <QString>
#include <QStringList>

#include <vector>

namespace ts::core {

struct HardeningPoint {
    double trueStress = 0;     // Pa
    double plasticStrain = 0;  // 1, true
};

struct Hardening {
    std::vector<HardeningPoint> points;
    QString yieldResult;       // the result taken as initial yield: "ReL", "Rp0.2", ...
    QStringList notes;         // how it was made, for the files' comments
    QString error;             // non-empty: no curve, and why
};

// Initial yield (ReL, or else the profile's smallest proof strength) at
// plastic strain 0, then the curve's own true plastic strains from that
// point to the maximum force, `points` in all, evenly spaced in plastic
// strain; stress kept from falling (a yield drop or noise), with a note.
Hardening hardeningCurve(const Analysis &a, int points = 20);

// "stress, plastic strain" per line, MPa and 1: FreeCAD FEM's YieldPoints.
QStringList yieldPoints(const Hardening &h);

// A CalculiX *PLASTIC block (isotropic hardening unless kinematic), MPa,
// with comment lines saying where it came from.
QString calculixPlastic(const Hardening &h, const Analysis &a, bool kinematic = false);

// A FreeCAD material card (YAML), or empty with why.
QString freecadCard(const Analysis &a, const Specimen &s, QString *error);

// The analysed curve as VTK XML PolyData, ASCII: one polyline with point
// coordinates (strain %, stress MPa, 0); point arrays in SI (strain,
// stress_Pa, force_N) and for plotting (strain_percent, stress_MPa, for
// ParaView's Line Chart View); the results as field data.
QString curveVtp(const Analysis &a);

// The analysed curve as CSV: "# " lines saying where it came from and what
// was found, then one header row and one row per analysed sample: strain
// (1), stress_Pa, force_N at full precision, strain_percent and stress_MPa
// for plotting, and t_source_s (the machine's own time) when the import
// kept one. A value that is not a finite number is an empty cell; its row
// stays, so row n is sample n. format: the separator and decimal mark (the
// preference); empty when csvFormatProblem() refuses it.
QString curveCsv(const Analysis &a, const CsvFormat &format = {});

// The test as JSON-LD for Platform MaterialDigital: PMD Core Ontology
// (PMDco 3.1.2) and the Tensile Test Ontology (TTO 3.0.0), measurement
// pattern of PMDco, units from QUDT. Tension only (PMD has no ontology for
// compression or bending results); empty with why otherwise.
QString pmdJsonLd(const Analysis &a, const Specimen &s, QString *error);

} // namespace ts::core
