// The analysis session: what the window shows and does, without the window.
//
// The session holds the file, the column mapping, the specimen and the
// procedure, says in words what to do next, and runs the analysis once
// nothing is missing. The window is a thin view of it, so these cases are
// where the behaviour is pinned; the walkthrough only drives the screen.
//
// Expected answers are those of the committed synthetic fixtures
// (tests/fixtures/synthetic/*.json: Rp0.2 300 MPa and Rm 500 MPa exactly
// for ro-continuous with S0 78.54 mm2).

#include "core/Session.h"
#include "check.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonObject>

#include <cmath>
#include <QTemporaryDir>
#include <cstdio>
#include <QJsonDocument>

using namespace ts::core;

#ifndef TS_FIXTURES
#error "TS_FIXTURES must point at tests/fixtures"
#endif

namespace {

QString fixture(const char *rel) { return QString(TS_FIXTURES) + "/" + rel; }

QString reported(const Session &s, const char *id)
{
    if (!s.analysis())
        return "no analysis";
    for (const QJsonValue &v : s.analysis()->doc.value("results").toArray())
        if (v.toObject().value("id").toString() == id)
            return v.toObject().value("reported").toObject().value("value").toString();
    return "no " + QString(id);
}

// ro-continuous, mapped and measured as its fixture JSON says.
void readySynthetic(Session &s)
{
    s.openData(fixture("synthetic/ro-continuous.csv"));
    s.specimen.shape = Specimen::Shape::GivenArea;
    s.specimen.area = 78.54e-6;
    s.specimen.gaugeLength = 50e-3;
    s.profile = "iso-6892-1-2019";
}

} // namespace

TS_CASE(a_new_session_asks_for_the_procedure_then_a_file)
{
    // The procedure comes first: its mode decides what else is asked.
    Session s;
    Step n = s.next();
    TS_CHECK(!n.ready);
    TS_CHECK(n.field == "profile");
    TS_CHECK(n.text.contains("bending"));
    s.profile = "iso-6892-1-2019";
    n = s.next();
    TS_CHECK(n.field == "data");
    TS_CHECK(n.text.contains("Open"));
}

TS_CASE(columns_units_and_geometry_are_taken_from_the_file_and_said_so)
{
    Session s;
    TS_REQUIRE(s.openData(fixture("import/quoted-preamble.txt")).isEmpty());
    TS_CHECK(s.mapping.forceColumn == "force");
    TS_CHECK(s.mapping.extensionColumn == "extensometer");
    TS_CHECK(s.mapping.forceUnit == "kN");
    TS_CHECK(s.mapping.extensionUnit == "mm");
    TS_CHECK(s.specimen.shape == Specimen::Shape::GivenArea);
    TS_NEAR(s.specimen.area.value_or(NAN), 78.5e-6, 1e-15);
    TS_NEAR(s.specimen.gaugeLength.value_or(NAN), 50e-3, 1e-15);
    TS_CHECK(!s.notes().filter("So").isEmpty());
    TS_CHECK(!s.notes().filter("Le").isEmpty());
    // Everything but the procedure is known.
    TS_CHECK(s.next().field == "profile");
}

TS_CASE(the_next_step_names_the_missing_dimension_then_the_gauge_length)
{
    Session s;
    TS_REQUIRE(s.openData(fixture("synthetic/ro-continuous.csv")).isEmpty());
    s.profile = "iso-6892-1-2019";
    s.specimen.shape = Specimen::Shape::Rectangular;
    s.specimen.width = 20e-3;
    Step n = s.next();
    TS_CHECK(n.field == "specimen");
    TS_CHECK(n.text.contains("thickness"));
    s.specimen.thickness = 4e-3;
    n = s.next();
    TS_CHECK(n.field == "gaugeLength");
    s.specimen.gaugeLength = 50e-3;
    TS_CHECK(s.next().ready);
}

TS_CASE(two_candidate_force_columns_ask_the_user_to_choose)
{
    Session s;
    s.profile = "iso-6892-1-2019";
    TS_REQUIRE(s.openData(fixture("import/two-forces.csv")).isEmpty());
    TS_CHECK(s.mapping.forceColumn.isEmpty());
    const Step n = s.next();
    TS_CHECK(n.field == "forceColumn");
    TS_CHECK(n.text.contains("force"));
    s.mapping.forceColumn = "load_cell_2_kN";
    TS_CHECK(s.next().field != "forceColumn");
}

TS_CASE(a_column_without_a_unit_asks_for_its_unit)
{
    Session s;
    s.profile = "iso-6892-1-2019";
    TS_REQUIRE(s.openData(fixture("import/no-units.csv")).isEmpty());
    TS_CHECK(s.mapping.forceColumn == "Force");
    TS_CHECK(s.mapping.forceUnit.isEmpty());
    TS_CHECK(s.next().field == "forceUnit");
    s.mapping.forceUnit = "kN";
    TS_CHECK(s.next().field == "extensionUnit");
}

// --- The machine's own time ---------------------------------------------------
// Negative check (2026-12-16): run against Session.cpp before it chose a time
// column, the first, third and fifth cases below failed. A first version that
// found the time through a trial import passed them all but failed
// the_time_column_is_chosen_even_while_the_force_is_still_to_be_chosen: the
// trial stopped at the undecided force and never reached the time.

TS_CASE(the_machines_time_column_is_taken_from_the_file_and_said_so)
{
    Session s;
    TS_REQUIRE(s.openData(fixture("import/time-ms.csv")).isEmpty());
    TS_CHECK(s.mapping.timeColumn == "Elapsed Time");
    TS_CHECK(s.mapping.timeUnit == "ms");
    TS_CHECK(!s.notes().filter("\"Elapsed Time\" taken as the machine's time").isEmpty());
}

TS_CASE(a_time_column_that_cannot_be_read_is_left_unchosen_and_never_blocks)
{
    // Two candidates, or one in a unit TenSense does not read: no time is
    // chosen, the note says why, and the analysis is not held up for it.
    for (const char *f : {"import/two-times.csv", "import/time-unknown-unit.csv"}) {
        Session s;
        s.profile = "iso-6892-1-2019";
        TS_REQUIRE(s.openData(fixture(f)).isEmpty());
        if (!s.mapping.timeColumn.isEmpty())
            ts::test::fail(__FILE__, __LINE__, std::string("time chosen in ") + f);
        s.specimen.shape = Specimen::Shape::GivenArea;
        s.specimen.area = 20e-6;
        s.specimen.gaugeLength = 50e-3;
        const Step n = s.next();
        if (n.field == "timeColumn" || n.field == "timeUnit")
            ts::test::fail(__FILE__, __LINE__, std::string("time blocks ") + f);
    }
}

TS_CASE(the_time_column_is_chosen_even_while_the_force_is_still_to_be_chosen)
{
    // Two force columns: the force waits for the person; the time does not.
    Session s;
    TS_REQUIRE(s.openData(fixture("import/two-forces.csv")).isEmpty());
    TS_CHECK(s.mapping.forceColumn.isEmpty());
    TS_CHECK(s.mapping.timeColumn == "time_s");
    TS_CHECK(s.mapping.timeUnit == "s");
}

TS_CASE(a_time_column_chosen_without_a_unit_asks_for_its_unit)
{
    Session s;
    s.profile = "iso-6892-1-2019";
    TS_REQUIRE(s.openData(fixture("import/time-unknown-unit.csv")).isEmpty());
    s.specimen.shape = Specimen::Shape::GivenArea;
    s.specimen.area = 20e-6;
    s.specimen.gaugeLength = 50e-3;
    s.mapping.timeColumn = "Time";
    s.mapping.timeUnit = "ticks";
    const Step n = s.next();
    TS_CHECK(n.field == "timeUnit");
    TS_CHECK(n.text.contains("no time column"));  // the way out is named
    s.mapping.timeUnit = "s";
    TS_CHECK(s.next().ready);
}

TS_CASE(a_saved_record_keeps_the_machines_time_and_opens_with_it_chosen)
{
    QTemporaryDir tmp;
    Session s;
    readySynthetic(s);
    s.specimen.id = "RO-T";
    TS_CHECK(s.mapping.timeColumn == "time_s");
    TS_REQUIRE(s.analyse());
    TS_REQUIRE(s.saveRecord(tmp.path() + "/RO-T").isEmpty());
    Session r;
    TS_REQUIRE(r.openRecord(tmp.path() + "/RO-T").isEmpty());
    TS_CHECK(r.mapping.timeColumn == "time_s");
    TS_CHECK(r.mapping.timeUnit == "s");
}

TS_CASE(choosing_no_time_column_saves_a_record_without_one)
{
    QTemporaryDir tmp;
    Session s;
    readySynthetic(s);
    s.specimen.id = "RO-N";
    s.mapping.timeColumn.clear();
    TS_REQUIRE(s.analyse());
    TS_REQUIRE(s.saveRecord(tmp.path() + "/RO-N").isEmpty());
    Session r;
    TS_REQUIRE(r.openRecord(tmp.path() + "/RO-N").isEmpty());
    TS_CHECK(r.mapping.timeColumn.isEmpty());
}

TS_CASE(a_file_that_is_not_a_table_is_refused_and_nothing_changes)
{
    Session s;
    s.profile = "iso-6892-1-2019";
    TS_CHECK(!s.openData(fixture("profiles/user-polymer.json")).isEmpty());
    TS_CHECK(!s.table());
    TS_CHECK(s.next().field == "data");
}

TS_CASE(analysis_runs_only_when_ready_and_gives_the_fixtures_answers)
{
    Session s;
    TS_CHECK(!s.analyse());
    readySynthetic(s);
    TS_REQUIRE(s.next().ready);
    TS_REQUIRE(s.analyse());
    TS_CHECK(reported(s, "Rp0.2") == "300");
    TS_CHECK(reported(s, "Rm") == "500");
    TS_CHECK(s.analysis()->doc.value("conformity").toObject().value("status").toString()
             == "aligned");
}

TS_CASE(the_users_units_override_the_files)
{
    Session s;
    readySynthetic(s);
    s.mapping.forceUnit = "N";  // the file says kN: every force 1000 x smaller
    TS_REQUIRE(s.analyse());
    double rm = NAN;
    for (const QJsonValue &v : s.analysis()->doc.value("results").toArray())
        if (v.toObject().value("id").toString() == "Rm")
            rm = v.toObject().value("value").toDouble();
    TS_NEAR(rm, 0.5e6, 1e-3);
}

TS_CASE(a_saved_record_opens_to_the_same_results_with_nothing_to_report)
{
    QTemporaryDir tmp;
    Session s;
    readySynthetic(s);
    s.specimen.id = "RO-1";
    TS_REQUIRE(s.analyse());
    TS_REQUIRE(s.saveRecord(tmp.path() + "/RO-1").isEmpty());

    Session r;
    TS_REQUIRE(r.openRecord(tmp.path() + "/RO-1/manifest.tsrec").isEmpty());
    TS_CHECK(r.specimen.id == "RO-1");
    TS_CHECK(r.profile == "iso-6892-1-2019");
    TS_CHECK(r.mapping.forceColumn == "force_kN");
    TS_REQUIRE(r.analysis().has_value());  // analysed on opening
    TS_CHECK(reported(r, "Rp0.2") == "300");
    TS_CHECK(r.notices().isEmpty());
}

TS_CASE(a_record_whose_files_changed_says_which_on_opening)
{
    QTemporaryDir tmp;
    Session s;
    readySynthetic(s);
    TS_REQUIRE(s.analyse());
    TS_REQUIRE(s.saveRecord(tmp.path() + "/r").isEmpty());
    QFile f(tmp.path() + "/r/results/results.json");
    TS_REQUIRE(f.open(QIODevice::Append));
    f.write(" ");
    f.close();
    Session r;
    TS_REQUIRE(r.openRecord(tmp.path() + "/r").isEmpty());
    TS_CHECK(!r.notices().filter("results/results.json").isEmpty());
}

TS_CASE(stored_results_that_differ_from_a_fresh_analysis_are_named)
{
    QTemporaryDir tmp;
    Session s;
    readySynthetic(s);
    TS_REQUIRE(s.analyse());
    TS_REQUIRE(s.saveRecord(tmp.path() + "/r").isEmpty());
    // Edit the stored Rm, as a hand-edited file or an older version might.
    QFile f(tmp.path() + "/r/results/results.json");
    TS_REQUIRE(f.open(QIODevice::ReadOnly));
    QByteArray b = f.readAll();
    f.close();
    b.replace("\"value\": \"500\"", "\"value\": \"501\"");
    TS_REQUIRE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(b);
    f.close();
    Session r;
    TS_REQUIRE(r.openRecord(tmp.path() + "/r").isEmpty());
    const QStringList rm = r.notices().filter("Rm");
    TS_REQUIRE(!rm.isEmpty());
    TS_CHECK(rm.front().contains("501") && rm.front().contains("500"));
}

TS_CASE(known_units_cover_the_importers_table)
{
    TS_CHECK(knownUnits("force").contains("kN"));
    TS_CHECK(knownUnits("force").contains("lbf"));
    TS_CHECK(knownUnits("length").contains("mm"));
    TS_CHECK(knownUnits("strain").contains("%"));
    // The units the window offers for a machine's time column.
    TS_CHECK(knownUnits("time") == QStringList({"s", "ms", "min"}));
}

// --- Compression and bending (Phase 3) -------------------------------------------

namespace {

double fixtureNumber(const char *json, const QString &key)
{
    QFile f(fixture(json));
    if (!f.open(QIODevice::ReadOnly))
        return NAN;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    if (o.contains(key))
        return o.value(key).toDouble(NAN);
    return o.value("answers").toObject().value(key).toDouble(NAN);
}

double value(const Session &s, const char *id)
{
    if (!s.analysis())
        return NAN;
    for (const QJsonValue &v : s.analysis()->doc.value("results").toArray())
        if (v.toObject().value("id").toString() == id)
            return v.toObject().value("value").toDouble(NAN);
    return NAN;
}

QStringList reasonCodes(const Session &s)
{
    QStringList out;
    if (s.analysis())
        for (const QJsonValue &v :
             s.analysis()->doc.value("conformity").toObject().value("reasons").toArray())
            out << v.toObject().value("code").toString();
    return out;
}

} // namespace

TS_CASE(four_point_bending_asks_for_its_own_steps_and_gives_the_beams_answers)
{
    const char *meta = "modes/beam-4pt.json";
    Session s;
    s.profile = "iso-14125-1998-four-point";
    TS_REQUIRE(s.openData(fixture("modes/beam-4pt.csv")).isEmpty());
    TS_CHECK(s.mapping.extensionColumn == "deflection_mm");
    TS_CHECK(s.displacementWord() == "deflection");
    Step n = s.next();
    TS_CHECK(n.field == "specimen");
    s.specimen.width = fixtureNumber(meta, "width_mm") * 1e-3;
    s.specimen.thickness = fixtureNumber(meta, "thickness_mm") * 1e-3;
    n = s.next();
    TS_CHECK(n.field == "span");
    s.fixture.span = fixtureNumber(meta, "span_mm") * 1e-3;
    n = s.next();
    TS_CHECK(n.field == "loadingSpan");
    s.fixture.loadingSpan = fixtureNumber(meta, "loading_span_mm") * 1e-3;
    n = s.next();
    TS_CHECK(n.field == "deflectionAt");
    TS_CHECK(n.text.contains("loading points"));
    s.fixture.deflectionAt = Fixture::DeflectionAt::LoadingPoints;
    TS_REQUIRE(s.next().ready);
    TS_REQUIRE(s.analyse());
    TS_NEAR(value(s, "Ef"), fixtureNumber(meta, "Ef_Pa"), 1e-6 * fixtureNumber(meta, "Ef_Pa"));
    TS_NEAR(value(s, "sigma_fM"), fixtureNumber(meta, "sigma_fM_Pa"), 1e-6 * fixtureNumber(meta, "sigma_fM_Pa"));
    TS_CHECK(reported(s, "Ef") == "25.00");
    TS_CHECK(reported(s, "sigma_fM") == "420.0");
    // Loading span 27 of 81 mm is a third: the check is met, so it is no reason.
    TS_CHECK(!reasonCodes(s).contains("validity-not-met"));
    TS_CHECK(s.analysis()->doc.value("validity").toArray().first().toObject().value("status").toString() == "met");
    // The curve the window draws is the one analysed.
    TS_CHECK(s.analysis()->stress.size() == s.analysis()->imported.input.force.size());
}

TS_CASE(iso_178_takes_its_conventional_deflection_from_the_specimen)
{
    const char *meta = "modes/beam-3pt.json";
    Session s;
    s.profile = "iso-178-2019";
    TS_REQUIRE(s.openData(fixture("modes/beam-3pt.csv")).isEmpty());
    s.specimen.width = fixtureNumber(meta, "width_mm") * 1e-3;
    s.specimen.thickness = fixtureNumber(meta, "thickness_mm") * 1e-3;
    s.fixture.span = fixtureNumber(meta, "span_mm") * 1e-3;
    TS_REQUIRE(s.next().ready);
    TS_REQUIRE(s.analyse());
    // L/h = 15.6, so 1.5 h is at 3.69 % strain, not 3.5 %.
    TS_NEAR(value(s, "sigma_fC"), fixtureNumber(meta, "sigma_at_1.5h_Pa"),
            1e-6 * fixtureNumber(meta, "sigma_at_1.5h_Pa"));
    TS_NEAR(value(s, "sigma_fB"), fixtureNumber(meta, "sigma_fB_Pa"), 1e-6 * fixtureNumber(meta, "sigma_fB_Pa"));
    TS_CHECK(!reasonCodes(s).contains("validity-not-met"));

    // A span outside 16 h +/- h is reported, and is a reason the results
    // are not to the standard.
    s.fixture.span = 80e-3;
    TS_REQUIRE(s.analyse());
    TS_CHECK(reasonCodes(s).contains("validity-not-met"));
}

TS_CASE(compression_recorded_negative_is_analysed_positive_and_says_so)
{
    const char *meta = "modes/compression.json";
    Session s;
    s.profile = "iso-604-2002";
    TS_REQUIRE(s.openData(fixture("modes/compression.csv")).isEmpty());
    TS_CHECK(s.mapping.extensionColumn == "compression_mm");
    Step n = s.next();
    TS_CHECK(n.field == "specimen");
    s.specimen.width = fixtureNumber(meta, "width_mm") * 1e-3;
    s.specimen.thickness = fixtureNumber(meta, "thickness_mm") * 1e-3;
    n = s.next();
    TS_CHECK(n.field == "gaugeLength");
    TS_CHECK(n.text.contains("platens"));
    s.specimen.gaugeLength = fixtureNumber(meta, "length_mm") * 1e-3;
    TS_REQUIRE(s.analyse());
    for (const char *k : {"Ec", "sigma_y", "sigma_M"})
        TS_NEAR(value(s, k), fixtureNumber(meta, QString(k) + "_Pa"),
                1e-6 * fixtureNumber(meta, QString(k) + "_Pa"));
    TS_NEAR(value(s, "epsilon_y"), fixtureNumber(meta, "epsilon_y_1"), 1e-8);
    TS_CHECK(reported(s, "sigma_M") == "150.0");
    const QJsonArray notes =
        s.analysis()->doc.value("source").toObject().value("notes").toArray();
    bool said = false;
    for (const QJsonValue &v : notes)
        said = said || v.toString().contains("force is negative");
    TS_CHECK(said);
}

TS_CASE(foam_strength_and_modulus_are_reported_in_kilopascals)
{
    const char *meta = "modes/foam.json";
    Session s;
    s.profile = "iso-844-2021";
    TS_REQUIRE(s.openData(fixture("modes/foam.csv")).isEmpty());
    s.specimen.width = fixtureNumber(meta, "width_mm") * 1e-3;
    s.specimen.thickness = fixtureNumber(meta, "thickness_mm") * 1e-3;
    s.specimen.gaugeLength = fixtureNumber(meta, "height_mm") * 1e-3;
    TS_REQUIRE(s.analyse());
    TS_CHECK(reported(s, "E") == "11500");
    TS_CHECK(reported(s, "sigma_m") == "290.0");
    TS_NEAR(value(s, "sigma_10"), fixtureNumber(meta, "sigma_10_Pa"), 1e-6 * fixtureNumber(meta, "sigma_10_Pa"));
    TS_NEAR(s.analysis()->result.strainOrigin, fixtureNumber(meta, "zero_point_1"), 1e-8);
}

TS_CASE(a_compliance_table_is_taken_out_and_must_cover_the_test)
{
    const char *meta = "modes/beam-3pt.json";
    Session s;
    s.profile = "iso-178-2019";
    TS_REQUIRE(s.openData(fixture("modes/beam-3pt.csv")).isEmpty());
    s.specimen.width = fixtureNumber(meta, "width_mm") * 1e-3;
    s.specimen.thickness = fixtureNumber(meta, "thickness_mm") * 1e-3;
    s.fixture.span = fixtureNumber(meta, "span_mm") * 1e-3;
    TS_REQUIRE(s.analyse());
    const double plain = value(s, "Ef");
    TS_REQUIRE(s.setCompliance(fixture("modes/compliance.csv")).isEmpty());
    TS_REQUIRE(s.analyse());
    // The machine's share of the deflection is gone: the beam is stiffer.
    TS_CHECK(value(s, "Ef") > 1.01 * plain);
    bool said = false;
    for (const QJsonValue &v : s.analysis()->doc.value("source").toObject().value("notes").toArray())
        said = said || v.toString().contains("compliance");
    TS_CHECK(said);

    // The beam reaches 164 N; a table that stops at 100 N cannot correct it.
    QTemporaryDir dir;
    QFile f(dir.filePath("short.csv"));
    TS_REQUIRE(f.open(QIODevice::WriteOnly));
    f.write("force_N,displacement_mm\n0,0\n100,0.02\n");
    f.close();
    TS_REQUIRE(s.setCompliance(dir.filePath("short.csv")).isEmpty());
    const Step n = s.next();
    TS_CHECK(n.field == "compliance");
    TS_CHECK(n.text.contains("100 N"));
    TS_CHECK(!s.analyse());
}

TS_CASE(a_bending_record_opens_to_the_same_results_and_fixture)
{
    const char *meta = "modes/beam-4pt.json";
    Session s;
    s.profile = "iso-14125-1998-four-point";
    TS_REQUIRE(s.openData(fixture("modes/beam-4pt.csv")).isEmpty());
    s.specimen.width = fixtureNumber(meta, "width_mm") * 1e-3;
    s.specimen.thickness = fixtureNumber(meta, "thickness_mm") * 1e-3;
    s.fixture.span = fixtureNumber(meta, "span_mm") * 1e-3;
    s.fixture.loadingSpan = fixtureNumber(meta, "loading_span_mm") * 1e-3;
    s.fixture.deflectionAt = Fixture::DeflectionAt::LoadingPoints;
    TS_REQUIRE(s.setCompliance(fixture("modes/compliance.csv")).isEmpty());
    TS_REQUIRE(s.analyse());
    QTemporaryDir dir;
    const QString rec = dir.filePath("beam");
    TS_REQUIRE(s.saveRecord(rec).isEmpty());
    TS_CHECK(QFile::exists(rec + "/channels/deflection.csv"));

    Session r;
    TS_REQUIRE(r.openRecord(rec).isEmpty());
    TS_CHECK(r.notices().isEmpty());
    if (!r.notices().isEmpty())
        std::printf("  notices: %s\n", qPrintable(r.notices().join(" | ")));
    TS_CHECK(r.mode() == "flexure");
    TS_NEAR(r.fixture.span.value_or(NAN), s.fixture.span.value_or(0), 1e-15);
    TS_CHECK(r.fixture.deflectionAt == Fixture::DeflectionAt::LoadingPoints);
    TS_CHECK(!r.compliance().isEmpty());
    TS_CHECK(reported(r, "Ef") == reported(s, "Ef"));
}

TS_CASE(a_real_foam_export_is_analysed_from_its_own_columns)
{
    // Universidade de Sao Paulo's PU foam to ASTM D1621 (CC BY 4.0): a
    // French machine export, no reference results published. This shows
    // the importer and the ISO 844 profile run on real, noisy data with a
    // toe: every result found or refused with a reason, and the zero point
    // after the recorded zero.
    Session s;
    s.profile = "iso-844-2021";
    TS_REQUIRE(s.openData(fixture("puf-d1621/1BAT-DIR1-1.TRA")).isEmpty());
    TS_CHECK(s.mapping.forceUnit == "N");
    TS_CHECK(s.mapping.extensionUnit == "mm");
    // 1BAT-DIM.txt, first row; the archive does not say which of its three
    // columns is the height, so all three are about 50 mm here.
    s.specimen.width = 50.4e-3;
    s.specimen.thickness = 50.8e-3;
    s.specimen.gaugeLength = 50.0e-3;
    TS_REQUIRE(s.analyse());
    for (const QJsonValue &v : s.analysis()->doc.value("results").toArray()) {
        const QJsonObject r = v.toObject();
        TS_CHECK(r.value("status").toString() == "determined"
                 || !r.value("reason").toString().isEmpty());
    }
    TS_CHECK(std::isfinite(value(s, "E")));
    TS_CHECK(std::isfinite(value(s, "sigma_10")));
    TS_CHECK(s.analysis()->result.strainOrigin >= 0);
}

TS_CASE(the_area_in_a_files_results_table_wins_over_header_dimensions_that_disagree)
{
    // Bluehill Universal (tests/fixtures/instron): the header's width and
    // thickness (0.39 in x 0.04 in = 10.06 mm2) are the method's defaults;
    // the results table holds the area Bluehill used, 30.42 mm2.
    Session s;
    s.profile = "iso-527-1-2019";
    TS_REQUIRE(s.openData(fixture("instron/bluehill-universal-composite.csv")).isEmpty());
    TS_CHECK(s.specimen.shape == Specimen::Shape::GivenArea);
    TS_NEAR(s.specimen.area.value_or(NAN), 30.42e-6, 1e-15);
    TS_CHECK(!s.notes().filter("30.42").isEmpty());
    TS_CHECK(!s.notes().filter("do not match").isEmpty());
}

TS_CASE(an_area_behind_a_section_prefix_is_taken_from_the_header)
{
    // Bluehill 2/3: "Dimension : Area,"181.17160",mm^2".
    Session s;
    s.profile = "iso-604-2002";
    TS_REQUIRE(s.openData(fixture("instron/bluehill2-dimensions.csv")).isEmpty());
    TS_NEAR(s.specimen.area.value_or(NAN), 181.1716e-6, 1e-15);
}

TS_CASE(the_files_own_results_travel_with_the_analysis_as_written)
{
    Session s;
    s.profile = "iso-527-1-2019";
    TS_REQUIRE(s.openData(fixture("instron/bluehill-universal-results.csv")).isEmpty());
    s.specimen.shape = Specimen::Shape::GivenArea;
    s.specimen.area = 122.5e-6;
    TS_REQUIRE(s.analyse());
    const QJsonArray own = s.analysis()->doc.value("source_results").toArray();
    TS_REQUIRE(own.size() == 8);
    const QJsonObject fm = own.at(0).toObject();
    TS_CHECK(fm.value("table").toString() == "Results Table 1");
    TS_CHECK(fm.value("row").toString() == "1");
    TS_CHECK(fm.value("name").toString() == "Maximum Force");
    TS_CHECK(fm.value("unit").toString() == "N");
    TS_CHECK(fm.value("value").toString() == "285.30");
    // Never among TenSense's own results.
    for (const QJsonValue &v : s.analysis()->doc.value("results").toArray())
        TS_CHECK(v.toObject().value("id").toString() != "Maximum Force");
}

TS_CASE(a_file_of_specimens_side_by_side_asks_which_and_the_record_keeps_it)
{
    // Shimadzu Trapezium (tests/fixtures/shimadzu): three specimens side by
    // side. TenSense must not pick one silently.
    const QString path = fixture("shimadzu/trapezium-side-by-side.csv");
    Session s;
    s.profile = "iso-527-1-2019";
    TS_REQUIRE(s.openData(path).isEmpty());
    TS_CHECK(s.next().field == "fileSpecimen");
    TS_CHECK(s.next().text.contains("1- 1, 1- 2, 1- 3"));
    TS_CHECK(!s.analyse());

    TS_REQUIRE(s.openData(path, "1- 2").isEmpty());
    TS_CHECK(s.next().field != "fileSpecimen");
    TS_CHECK(s.table()->columns[0].size() == 4579);
    s.mapping.extensionColumn = "Strain";
    s.mapping.extensionUnit = "%";
    s.specimen.shape = Specimen::Shape::GivenArea;
    s.specimen.area = 20.4e-6;  // the file's Force (N) over its Stress (N/mm2)
    TS_REQUIRE(s.analyse());
    TS_CHECK(s.analysis()->doc.value("source").toObject().value("specimen_in_file").toString()
             == "1- 2");

    QTemporaryDir tmp;
    TS_REQUIRE(s.saveRecord(tmp.path() + "/r").isEmpty());
    Session r;
    TS_REQUIRE(r.openRecord(tmp.path() + "/r").isEmpty());
    TS_CHECK(r.table()->fileSpecimen == "1- 2");
    TS_CHECK(r.table()->columns[0].size() == 4579);
    TS_CHECK(r.next().field != "fileSpecimen");
    TS_REQUIRE(r.analysis().has_value());
    TS_CHECK(r.notices().isEmpty());
}

int main() { return ts::test::run(); }
