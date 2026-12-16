// Exports for other tools: the hardening curve for FreeCAD and CalculiX,
// the FreeCAD material card, the curve as VTK XML (.vtp) and the curve as
// CSV for spreadsheets.
//
// The hardening curve's expected values come from
// tools/fixtures/make_exports.py (closed form, not TenSense's code). The
// .vtp is read back with VTK's own XML reader, the one GridForge, PyVista
// and ParaView use.
//
// The curve CSV cases were written first and seen red against a stub; each
// part was then broken in turn (see the NEGATIVE CHECKS block of
// 2026-12-16 in tests/CMakeLists.txt).

#include "core/Exports.h"
#include "core/Session.h"
#include "check.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <vtkDataArray.h>
#include <vtkFieldData.h>
#include <vtkNew.h>
#include <vtkPointData.h>
#include <vtkPolyData.h>
#include <vtkXMLPolyDataReader.h>

#include <cmath>
#include <cstdio>

using namespace ts::core;

#ifndef TS_FIXTURES
#error "TS_FIXTURES must point at tests/fixtures"
#endif

namespace {

QString fixture(const char *rel) { return QString(TS_FIXTURES) + "/" + rel; }

Session tension(const char *file = "synthetic/ro-continuous.csv", double area = 78.54e-6)
{
    Session s;
    s.profile = "iso-6892-1-2019";
    s.openData(fixture(file));
    s.specimen.shape = Specimen::Shape::GivenArea;
    s.specimen.area = area;
    s.specimen.gaugeLength = 50e-3;
    s.specimen.material = "RO test steel";
    s.analyse();
    return s;
}

QJsonArray expectedPoints()
{
    QFile f(fixture("exports/ro-hardening.json"));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object().value("points").toArray();
}

} // namespace

TS_CASE(the_hardening_curve_matches_the_closed_form)
{
    const Session s = tension();
    TS_REQUIRE(s.analysis().has_value());
    const Hardening h = hardeningCurve(*s.analysis(), 20);
    TS_REQUIRE(h.error.isEmpty());
    if (!h.error.isEmpty())
        std::printf("  %s\n", qPrintable(h.error));
    const QJsonArray want = expectedPoints();
    TS_REQUIRE(want.size() == 20);
    TS_REQUIRE(h.points.size() == 20);
    TS_CHECK(h.yieldResult == "Rp0.2");
    for (int i = 0; i < 20; ++i) {
        const QJsonObject w = want[i].toObject();
        // 0.2 MPa: the modulus is fitted, not given, and Rp0.2 is found
        // within 0.05 MPa (tension_on_synthetic_curves).
        TS_NEAR(h.points[i].trueStress * 1e-6, w.value("true_stress_MPa").toDouble(), 0.2);
        TS_NEAR(h.points[i].plasticStrain, w.value("plastic_strain").toDouble(), 2e-5);
    }
    TS_CHECK(h.points.front().plasticStrain == 0.0);
}

TS_CASE(a_yield_drop_is_kept_from_lowering_the_hardening_curve_and_said)
{
    // The discontinuous fixture: ReH, a plateau with a planted lowest point,
    // then hardening. Initial yield is ReL; stress never falls along the
    // curve, and the notes say points were raised.
    Session s;
    s.profile = "iso-6892-1-2019";
    s.openData(fixture("synthetic/discontinuous.csv"));
    s.specimen.shape = Specimen::Shape::GivenArea;
    s.specimen.area = 120.64e-6;
    s.specimen.gaugeLength = 50e-3;
    TS_REQUIRE(s.analyse());
    // 400 points: about two per wave of the fixture's plateau, so its dips
    // are sampled (at 40 the plateau gets one or two points and no dip).
    const Hardening h = hardeningCurve(*s.analysis(), 400);
    TS_REQUIRE(h.error.isEmpty());
    TS_CHECK(h.yieldResult == "ReL");
    for (std::size_t i = 1; i < h.points.size(); ++i) {
        TS_CHECK(h.points[i].trueStress >= h.points[i - 1].trueStress);
        TS_CHECK(h.points[i].plasticStrain > h.points[i - 1].plasticStrain
                 || (i == 1 && h.points[i].plasticStrain >= 0));
    }
    TS_CHECK(!h.notes.filter("raised").isEmpty());
}

TS_CASE(bending_has_no_hardening_curve_and_says_why)
{
    Session s;
    s.profile = "iso-178-2019";
    s.openData(fixture("modes/beam-3pt.csv"));
    s.specimen.width = 10.2e-3;
    s.specimen.thickness = 4.1e-3;
    s.fixture.span = 64e-3;
    TS_REQUIRE(s.analyse());
    const Hardening h = hardeningCurve(*s.analysis());
    TS_CHECK(h.points.empty());
    TS_CHECK(h.error.contains("tension"));
    QString err;
    TS_CHECK(freecadCard(*s.analysis(), s.specimen, &err).isEmpty());
    TS_CHECK(err.contains("bending"));
}

TS_CASE(yield_points_and_the_plastic_block_are_in_mpa)
{
    const Session s = tension();
    const Hardening h = hardeningCurve(*s.analysis(), 20);
    const QStringList y = yieldPoints(h);
    TS_REQUIRE(y.size() == 20);
    TS_CHECK(y.front().startsWith("301.0") || y.front().startsWith("301.1"));
    TS_CHECK(y.front().endsWith(", 0"));
    const QString inp = calculixPlastic(h, *s.analysis());
    TS_CHECK(inp.contains("*PLASTIC\n"));
    TS_CHECK(!inp.contains("HARDENING=KINEMATIC"));
    TS_CHECK(inp.contains("** "));               // comments say where it came from
    TS_CHECK(inp.contains("ro-continuous.csv"));
    TS_CHECK(calculixPlastic(h, *s.analysis(), true).contains("*PLASTIC, HARDENING=KINEMATIC"));
    // Every data line of the block is "stress, strain".
    int data = 0;
    for (const QString &l : inp.split('\n'))
        if (!l.startsWith("*") && !l.trimmed().isEmpty())
            ++data;
    TS_CHECK(data == 20);
}

TS_CASE(the_freecad_card_holds_what_was_measured_and_nothing_else)
{
    const Session s = tension();
    QString err;
    const QString card = freecadCard(*s.analysis(), s.specimen, &err);
    TS_REQUIRE(err.isEmpty());
    TS_CHECK(card.startsWith("---\n"));
    TS_CHECK(card.contains("Name: \"RO test steel\""));
    TS_CHECK(card.contains("UUID: '7b561d1d-fb9b-44f6-9da9-56a4f74d7536'"));  // LinearElastic
    TS_CHECK(card.contains("YoungsModulus: \"199.9 GPa\""));  // as reported
    TS_CHECK(card.contains("YieldStrength: \"300 MPa\""));
    TS_CHECK(card.contains("UltimateTensileStrength: \"500 MPa\""));
    // Not measured by a tensile test: never written.
    TS_CHECK(!card.contains("PoissonRatio:"));
    TS_CHECK(!card.contains("Density:"));
    TS_CHECK(card.contains("# Aligned with ISO 6892-1:2019, not to the standard"));
}

TS_CASE(the_curve_reads_back_in_vtk_with_its_arrays_and_results)
{
    const Session s = tension();
    QTemporaryDir dir;
    const QString path = dir.filePath("curve.vtp");
    QFile f(path);
    TS_REQUIRE(f.open(QIODevice::WriteOnly));
    f.write(curveVtp(*s.analysis()).toUtf8());
    f.close();

    vtkNew<vtkXMLPolyDataReader> r;
    r->SetFileName(path.toLocal8Bit().constData());
    r->Update();
    vtkPolyData *pd = r->GetOutput();
    TS_REQUIRE(pd != nullptr);
    const vtkIdType n = vtkIdType(s.analysis()->stress.size());
    TS_CHECK(pd->GetNumberOfPoints() == n);
    TS_CHECK(pd->GetNumberOfLines() == 1);
    vtkDataArray *stress = pd->GetPointData()->GetArray("stress_Pa");
    vtkDataArray *force = pd->GetPointData()->GetArray("force_N");
    TS_REQUIRE(stress && force);
    const vtkIdType k = n / 2;
    // The SI data exactly as computed (written with 17 digits).
    TS_CHECK(stress->GetTuple1(k) == s.analysis()->stress[std::size_t(k)]);
    // Ready for a line chart, in the units a reader expects.
    vtkDataArray *pct = pd->GetPointData()->GetArray("strain_percent");
    vtkDataArray *mpa = pd->GetPointData()->GetArray("stress_MPa");
    TS_REQUIRE(pct && mpa);
    // Plotting arrays to 8 significant digits.
    TS_NEAR(mpa->GetTuple1(k), s.analysis()->stress[std::size_t(k)] * 1e-6,
            1e-7 * std::fabs(s.analysis()->stress[std::size_t(k)] * 1e-6));
    TS_NEAR(pct->GetTuple1(k), s.analysis()->strain[std::size_t(k)] * 100.0,
            1e-7 * std::fabs(s.analysis()->strain[std::size_t(k)] * 100.0));
    vtkDataArray *rm = pd->GetFieldData()->GetArray("Rm_Pa");
    TS_REQUIRE(rm != nullptr);
    TS_NEAR(rm->GetTuple1(0), 500e6, 1e3);
}

TS_CASE(the_pmd_json_ld_carries_each_result_with_its_class_and_unit)
{
    const Session s = tension();
    QString err;
    const QString text = pmdJsonLd(*s.analysis(), s.specimen, &err);
    TS_REQUIRE(err.isEmpty());
    const QJsonObject doc = QJsonDocument::fromJson(text.toUtf8()).object();
    TS_CHECK(doc.value("@context").toObject().value("tto").toString() == "https://w3id.org/pmd/tto/");
    // Index the graph by type.
    QJsonObject rm, rmDatum, process;
    for (const QJsonValue &v : doc.value("@graph").toArray()) {
        const QJsonObject o = v.toObject();
        if (o.value("@type").toString() == "pmd:PMD_0000974")
            process = o;
        if (o.value("@type").toString() == "tto:TTO_0000053")
            rm = o;
    }
    TS_REQUIRE(!process.isEmpty() && !rm.isEmpty());
    for (const QJsonValue &v : doc.value("@graph").toArray()) {
        const QJsonObject o = v.toObject();
        if (o.value("obo:IAO_0000221").toObject().value("@id") == rm.value("@id"))
            rmDatum = o;
    }
    TS_REQUIRE(!rmDatum.isEmpty());
    const QJsonObject spec = rmDatum.value("obo:OBI_0001938").toObject();
    TS_NEAR(spec.value("obo:OBI_0001937").toObject().value("@value").toDouble(), 500.0, 1e-3);
    TS_CHECK(spec.value("obo:IAO_0000039").toObject().value("@id").toString() == "unit:MegaPA");
    TS_CHECK(process.value("rdfs:comment").toString().contains("not to the standard"));
    // The QUDT IRIs PMD's own example gets wrong (they do not resolve).
    TS_CHECK(!text.contains("unit:MegaPa\"") && !text.contains("unit:GigaPa\""));
    // Rp0.1 is not in the profile; At has no class: named as left out.
    TS_CHECK(process.value("rdfs:comment").toString().contains("At"));
}

TS_CASE(compression_and_bending_are_not_exported_to_pmd_and_say_why)
{
    Session s;
    s.profile = "iso-178-2019";
    s.openData(fixture("modes/beam-3pt.csv"));
    s.specimen.width = 10.2e-3;
    s.specimen.thickness = 4.1e-3;
    s.fixture.span = 64e-3;
    TS_REQUIRE(s.analyse());
    QString err;
    TS_CHECK(pmdJsonLd(*s.analysis(), s.specimen, &err).isEmpty());
    TS_CHECK(err.contains("tensile"));
}

TS_CASE(a_saved_record_carries_its_curve_as_vtp)
{
    Session s = tension();
    QTemporaryDir dir;
    TS_REQUIRE(s.saveRecord(dir.filePath("r")).isEmpty());
    const QString vtp = dir.filePath("r/results/curve.vtp");
    TS_REQUIRE(QFile::exists(vtp));
    QFile m(dir.filePath("r/manifest.tsrec"));
    TS_REQUIRE(m.open(QIODevice::ReadOnly));
    const QByteArray manifest = m.readAll();
    TS_CHECK(manifest.contains("results/curve.vtp"));
    vtkNew<vtkXMLPolyDataReader> r;
    r->SetFileName(vtp.toLocal8Bit().constData());
    r->Update();
    TS_CHECK(r->GetOutput()->GetNumberOfPoints() == vtkIdType(s.analysis()->stress.size()));
    // Reopened, the record reports nothing changed or added.
    Session o;
    TS_REQUIRE(o.openRecord(dir.filePath("r")).isEmpty());
    TS_CHECK(o.notices().isEmpty());
}

// --- The curve as CSV, for spreadsheets (exports-v1 section 3a) -------------

namespace {

struct CsvCurve {
    QStringList comments;  // the "# " lines, without the marker
    QStringList header;
    std::vector<QStringList> rows;
};

CsvCurve readCsv(const QString &text)
{
    CsvCurve c;
    const QStringList lines = text.split('\n', Qt::SkipEmptyParts);
    for (const QString &l : lines) {
        if (c.header.isEmpty() && l.startsWith("# "))
            c.comments << l.mid(2);
        else if (c.header.isEmpty())
            c.header = l.split(',');
        else
            c.rows.push_back(l.split(',', Qt::KeepEmptyParts));
    }
    return c;
}

} // namespace

TS_CASE(the_curve_csv_holds_every_sample_in_si_and_for_plotting)
{
    Session s = tension();
    TS_REQUIRE(s.analysis().has_value());
    const Analysis &a = *s.analysis();
    const CsvCurve c = readCsv(curveCsv(a));
    TS_CHECK(c.header == QStringList({"strain", "stress_Pa", "force_N", "strain_percent",
                                      "stress_MPa", "t_source_s"}));
    TS_REQUIRE(c.rows.size() == a.stress.size());
    bool exact = true, plot = true, time = true, widths = true;
    for (std::size_t i = 0; i < c.rows.size(); ++i) {
        const QStringList &r = c.rows[i];
        if (r.size() != c.header.size()) {
            widths = false;
            continue;
        }
        // The SI columns read back to the very double analysed.
        exact = exact && r[0].toDouble() == a.strain[i] && r[1].toDouble() == a.stress[i]
                && r[2].toDouble() == a.imported.input.force[i];
        plot = plot && std::abs(r[3].toDouble() - a.strain[i] * 100) <= 1e-7 * std::abs(a.strain[i] * 100) + 1e-12
               && std::abs(r[4].toDouble() - a.stress[i] * 1e-6) <= 1e-7 * std::abs(a.stress[i] * 1e-6) + 1e-12;
        time = time && r[5].toDouble() == a.imported.time[i];
    }
    TS_CHECK(widths);
    TS_CHECK(exact);
    TS_CHECK(plot);
    TS_CHECK(time);
    // The fixture's own time column (time_s), every 0.05 s from 0.
    TS_CHECK(c.rows[1][5].toDouble() == 0.05);
}

TS_CASE(the_curve_csv_says_where_it_came_from_and_what_was_found)
{
    Session s = tension();
    TS_REQUIRE(s.analysis().has_value());
    const Analysis &a = *s.analysis();
    const CsvCurve c = readCsv(curveCsv(a));
    const QString said = c.comments.join('\n');
    const QString sha = a.doc.value("source").toObject().value("sha256").toString();
    TS_REQUIRE(!sha.isEmpty());
    TS_CHECK(said.contains(sha));
    TS_CHECK(said.contains("ro-continuous.csv"));
    TS_CHECK(said.contains("TenSense "));
    TS_CHECK(said.contains("iso-6892-1-2019"));
    // Nothing is to the standard before Phase 7 (results-v1 section 5).
    TS_CHECK(said.contains("Aligned with"));
    TS_CHECK(said.contains("Derived"));
    // The reported results, as the results document gives them.
    TS_CHECK(said.contains("Rm = "));
    TS_CHECK(said.contains("MPa"));
    // The data start right after the comments: a reader skipping "#" lines
    // finds the header first.
    TS_CHECK(!c.header.isEmpty() && c.header.first() == "strain");
}

TS_CASE(the_curve_csv_has_no_time_column_when_the_machine_gave_none)
{
    Session s;
    s.profile = "iso-6892-1-2019";
    TS_REQUIRE(s.openData(fixture("synthetic/ro-continuous.csv")).isEmpty());
    s.mapping.timeColumn.clear();
    s.specimen.shape = Specimen::Shape::GivenArea;
    s.specimen.area = 78.54e-6;
    s.specimen.gaugeLength = 50e-3;
    TS_REQUIRE(s.analyse());
    TS_REQUIRE(s.analysis()->imported.time.empty());
    const CsvCurve c = readCsv(curveCsv(*s.analysis()));
    // Absent, not present and empty: an empty column reads as a time that
    // was lost.
    TS_CHECK(c.header == QStringList({"strain", "stress_Pa", "force_N", "strain_percent", "stress_MPa"}));
    TS_CHECK(!c.rows.empty() && c.rows.front().size() == 5);
}

TS_CASE(a_sample_with_no_stress_or_strain_is_an_empty_cell_and_keeps_its_row)
{
    Session s = tension();
    TS_REQUIRE(s.analysis().has_value());
    Analysis a = *s.analysis();
    TS_REQUIRE(a.stress.size() > 10);
    a.stress[3] = NAN;
    a.strain[7] = INFINITY;
    const CsvCurve c = readCsv(curveCsv(a));
    // Rows stay one per sample, so row n is still sample n beside the
    // record's channels: dropped, every later row would shift.
    TS_REQUIRE(c.rows.size() == a.stress.size());
    TS_CHECK(c.rows[3][1].isEmpty() && c.rows[3][4].isEmpty());
    TS_CHECK(!c.rows[3][0].isEmpty());  // its strain was measured
    TS_CHECK(c.rows[7][0].isEmpty() && c.rows[7][3].isEmpty());
    // Never a zero, never "nan" or "inf" for a spreadsheet to misread.
    bool words = false;
    for (const QStringList &r : c.rows)
        for (const QString &cell : r)
            words = words || cell.contains("nan", Qt::CaseInsensitive)
                    || cell.contains("inf", Qt::CaseInsensitive);
    TS_CHECK(!words);
    TS_CHECK(c.rows[8][1].toDouble() == a.stress[8]);
}

// --- The CSV style, a preference (2026-12-16) -------------------------------

namespace {

// Read a curve CSV of a given style. Written for the test, not shared with
// TenSense's importer, so the importer cannot agree with a wrong writer.
CsvCurve readCsvAs(const QString &text, QChar sep)
{
    CsvCurve c;
    for (const QString &l : text.split('\n', Qt::SkipEmptyParts)) {
        if (c.header.isEmpty() && l.startsWith("# "))
            c.comments << l.mid(2);
        else if (c.header.isEmpty())
            c.header = l.split(sep);
        else
            c.rows.push_back(l.split(sep, Qt::KeepEmptyParts));
    }
    return c;
}

double decimalComma(QString cell) { return cell.replace(',', '.').toDouble(); }

} // namespace

TS_CASE(the_curve_csv_in_the_european_style_has_semicolons_and_decimal_commas)
{
    Session s = tension();
    TS_REQUIRE(s.analysis().has_value());
    const Analysis &a = *s.analysis();
    const QString text = curveCsv(a, CsvFormat{';', ','});
    const CsvCurve c = readCsvAs(text, ';');
    TS_CHECK(c.header == QStringList({"strain", "stress_Pa", "force_N", "strain_percent",
                                      "stress_MPa", "t_source_s"}));
    TS_REQUIRE(c.rows.size() == a.stress.size());
    bool exact = true, noPoint = true, widths = true;
    for (std::size_t i = 0; i < c.rows.size(); ++i) {
        const QStringList &r = c.rows[i];
        widths = widths && r.size() == 6;
        if (r.size() != 6)
            continue;
        for (const QString &cell : r)
            noPoint = noPoint && !cell.contains('.');
        exact = exact && decimalComma(r[0]) == a.strain[i] && decimalComma(r[1]) == a.stress[i]
                && decimalComma(r[5]) == a.imported.time[i];
    }
    TS_CHECK(noPoint);
    TS_CHECK(exact);
    TS_REQUIRE(widths);
    TS_CHECK(c.rows[1][5] == "0,05");
    // The "# " lines hold no semicolon, so a spreadsheet keeps each one in a
    // single cell; and they say which style the file is in.
    TS_CHECK(!c.comments.join('\n').contains(';'));
    TS_CHECK(c.comments.join('\n').contains("semicolon between columns, comma for decimals"));
}

TS_CASE(the_curve_csv_with_tabs_keeps_the_decimal_mark_it_was_given)
{
    Session s = tension();
    TS_REQUIRE(s.analysis().has_value());
    const Analysis &a = *s.analysis();
    // Lopsided on purpose: a writer that swapped the two would put the
    // comma between columns here and pass a semicolon case.
    const CsvCurve comma = readCsvAs(curveCsv(a, CsvFormat{'\t', ','}), '\t');
    TS_REQUIRE(comma.rows.size() == a.stress.size() && comma.rows[1].size() == 6);
    TS_CHECK(comma.rows[1][5] == "0,05");
    TS_CHECK(decimalComma(comma.rows[1][1]) == a.stress[1]);
    const CsvCurve point = readCsvAs(curveCsv(a, CsvFormat{'\t', '.'}), '\t');
    TS_REQUIRE(point.rows.size() == a.stress.size() && point.rows[1].size() == 6);
    TS_CHECK(point.rows[1][5] == "0.05");
    TS_CHECK(point.rows[1][1].toDouble() == a.stress[1]);
}

TS_CASE(a_decimal_comma_between_comma_columns_is_refused_and_says_why)
{
    TS_CHECK(csvFormatProblem(CsvFormat{',', ','}).contains("comma"));
    TS_CHECK(!csvFormatProblem(CsvFormat{'|', '.'}).isEmpty());
    TS_CHECK(!csvFormatProblem(CsvFormat{';', ';'}).isEmpty());
    TS_CHECK(csvFormatProblem(CsvFormat{',', '.'}).isEmpty());
    TS_CHECK(csvFormatProblem(CsvFormat{';', ','}).isEmpty());
    TS_CHECK(csvFormatProblem(CsvFormat{'\t', ','}).isEmpty());
    Session s = tension();
    TS_REQUIRE(s.analysis().has_value());
    TS_CHECK(curveCsv(*s.analysis(), CsvFormat{',', ','}).isEmpty());
}

TS_CASE(each_csv_style_is_said_in_words)
{
    TS_CHECK(csvFormatInWords({',', '.'}) == "comma between columns, point for decimals");
    TS_CHECK(csvFormatInWords({';', ','}) == "semicolon between columns, comma for decimals");
    TS_CHECK(csvFormatInWords({'\t', '.'}) == "tab between columns, point for decimals");
    TS_CHECK(csvFormatInWords({'\t', ','}) == "tab between columns, comma for decimals");
}

int main() { return ts::test::run(); }
