# One executable per subject, each registered with CTest. Test names are for
# the CASE, not the function: a named red test is evidence, a design note is
# not.
#
# NEGATIVE CHECKS, 2026-11-11 (each property broken on purpose, test seen red,
# then restored):
#   - a Qt include added to analysis/Version.h: red, but caught FIRST by
#     ts_analysis's own compile (its sources include the header and it has no
#     Qt path), so this test is the second guard for that header, and the
#     first only for a future header no ts_analysis source includes;
#   - Qt6::Core added to ts_analysis's link line: configure refuses
#     (src/CMakeLists.txt guard);
#   - empty engine version, wrong CLI version: each turned its own test red;
#   - window title without the subtitle, empty state without "release 0.1",
#     chart widget hidden: each turned main_window_walkthrough red.
#
# NEGATIVE CHECKS, 2026-11-12, Phase 1:
#   - engine and importer tests were written first and seen red against
#     stubs (12 of 14 primitive cases, all tension and import cases);
#   - profiles_and_results_documents was written after its code, so each
#     property was broken instead: primitive check removed, rounding
#     truncating, every parameter treated as confirmed, a missing result
#     written as 0, a user profile left unlabelled, the profile's modulus
#     window ignored. Each turned at least one case red.
#   - TENSTAND: the profile's yield rule loosened (max_plastic 0.005 under
#     the first rule) turned 6 comparisons red (false yield points on 38, 46,
#     63); the modulus window widened to 0.10..0.80 turned 5 red (Rp on 17,
#     22, 42).
#   - BAM S355 was red before it was green: under the first yield rule
#     (max_plastic 0.001, tuned on TENSTAND alone) no specimen's ReH was
#     found. The rule was re-measured on both datasets (Tension.h).
#   - the CLI refusals are each checked twice (message, and WILL_FAIL for
#     the exit code), since a crash also exits non-zero.
#   - Phase 2: specimen_geometry_and_json, test_record_written_and_opened
#     and analysis_session_guides_and_analyses were written first and seen
#     red against stubs (8 of 9, abort, 12 of 12). Then one real defect
#     caught: a notice capitalised its leading path ("Results/...").
#   - report_carries_results_conformity_and_provenance: written first, red
#     against a stub (5 of 6; the no-dashes case passes on an empty page).
#   - main_window_walkthrough, Phase 2: first run red on its own (no
#     procedure named "ISO 6892-1" was offered: the list showed only
#     titles, a real UX defect, fixed). Then broken on purpose, each red:
#     chart left out of the HTML report; gauge length edits not read;
#     conformity not stated; the unlisted-files button never shown.
#   - gui_reports_its_version_without_a_display: the build id dropped from
#     the output turned it red.
#   NOT exercised: the chart's render-size assertion was not separately
#   broken (no clean way to deny the widget a GL context in the test); it
#   rests on VTK reporting zero size without one.
#
# NEGATIVE CHECKS, 2026-11-13, Phase 3:
#   - compression_and_bending_models: red against stubs (abort on the
#     first missing factor). One fixture defect then found: the foam's
#     maximum was too flat to resolve at the file's 9 decimals (fixed in
#     make_modes.py, which says why).
#   - import_machine_exports, Phase 3 cases: red against the old importer
#     (abort: no spaced preamble, no tiered displacement names).
#   - profiles_and_results_documents, Phase 3 cases: written before the
#     loader but not run red alone (the new fields did not compile yet), so
#     broken instead: deflection_per_thickness dropped, red here and in
#     the session's ISO 178 case; unknown validity quantities accepted, red.
#   - analysis_session_guides_and_analyses: the compliance case was first
#     red for a test-setup reason (table too stiff to move Ef by 1 %, and
#     too short for the four-point beam); the code was right.
#   - braunschweig_14125_agrees_with_testxpert: deflection read at
#     mid-span, 138 of 161 red; modulus window to 0.30 %, 67 red; an
#     exclusion whose reason no longer held, refused.
#   - main_window_walkthrough, Phase 3: the "Deflection unit" label left
#     as "Extension unit", red; the loading span not read, red. The
#     panel-width check was red on first run (389 px needed, 378 shown,
#     and 415 in bending): a real defect, fixed.
#   - chart_regions_labels_notes_and_modulus_window: red against stubs
#     (10 of 10) before the code. Then the sanitizer build found a use after
#     free in three of its own cases (a pointer into a temporary vector),
#     fixed in the test.
#   - main_window_walkthrough, figures: green on first run, so broken on
#     purpose: the dragged edge not reported (red); SVG text as outlines
#     (red); the report's chart rasterised (red: an image in the PDF);
#     the SVG post-processing removed (red: clipped transformed group).
#     Looking at the exported SVG found what no assertion had: VTK 9.5's
#     exporter clips the plots away in spec-following renderers, stretches
#     strokes and markers, names a different font, writes text anchors SVG
#     lacks and angles of the wrong sign. Each is rewritten in
#     ChartExport.cpp and guarded by an assertion on the SVG.
#
# NEGATIVE CHECKS, 2026-11-13, Phase 4:
#   - exports_for_freecad_calculix_and_paraview (now ..._and_vtk): the hardening-curve cases
#     red against stubs (6 of 6) before the code.
#   - pmd_jsonld_uses_only_terms_of_the_released_ontologies: red when one
#     IRI in the export was changed.
#   - paraview_opens_a_record_and_refuses_a_changed_one: red with the
#     plugin's SHA-256 check switched off.
#   - reference_curves_from_plottracer: a gap read as a zero instead of
#     left out, red (a_reference_curve_is_read_in_si_without_its_gaps).
#   NOT recorded: a deliberate break of
#   freecad_loads_the_card_and_calculix_runs_the_yield_points.
#
# NEGATIVE CHECKS, 2026-11-13, machine exports (Instron):
#   - import_machine_exports, 7 Instron cases: written first, red against
#     stubs (each for its own reason: no results table, keys behind a
#     section prefix, unit before value, units in names, Italian names).
#   - analysis_session_guides_and_analyses, 3 cases (area from the results
#     table and the mismatch note, area behind a prefix, source_results):
#     red against stubs. report_carries_results_conformity_and_provenance,
#     the file's own results section: red against the stub.
#   - main_window_walkthrough, Instron case: written after the code, so
#     broken instead: the window's section for the file's own results
#     switched off, red.
#   Considered and rejected as validation: Bluehill's tensile strength on
#   six composite specimens (tests/fixtures/instron/SOURCE.md says why).
#
# NEGATIVE CHECKS, 2026-11-13, machine exports (MTS):
#   - import_machine_exports, 5 MTS cases: written first; the run aborted
#     at the chunked 793 case (read only to row 1024), so the four after it
#     were not seen red then. Then each fix undone on its own, test_import
#     run, restored:
#       no 793 reader, or only the first block joined: the chunked case red
#       (out of range at row 1025);
#       the second acquisition dropped: the German 793 case red;
#       "Key: value" lines not read: all three TestSuite cases red;
#       set points kept as force candidates: the German 793 case red;
#       French "allongement" unknown: the French case red (2 candidates);
#       "LVDT" and "Weg" unknown: both 793 cases red.
#     The decimal-comma TestSuite case has no fix of its own: its comma and
#     exponents were read before; it is red only on its "Test: ..." line.
#   Did not catch: stripping a byte order mark, because Qt's UTF-8
#   decoder already drops it; the strip was dead code and was removed.
#
# NEGATIVE CHECKS, 2026-11-13, machine exports (Shimadzu):
#   - import_machine_exports, 3 Shimadzu cases written first and seen red
#     (Shift-JIS, side by side, one name twice);
#     a_file_of_one_specimen_names_none is a guard and passed before.
#   - analysis_session_guides_and_analyses (the side-by-side case), the two
#     cli_*specimen* tests: written after the code; broken instead, below.
#   - main_window_walkthrough, side-by-side case: written first, red (no
#     specimen list).
#   Each fix then undone on its own, the test run, restored:
#     no Shift-JIS, no NFKC matching, or the trailing empty column kept:
#       the Japanese case red;
#     Shift-JIS taken without a lead byte of 0x81 to 0x9F: the French
#       PU-foam case red (that Latin-1 file was read as Japanese);
#     no side-by-side reading, or the empty rows below a specimen kept:
#       the side-by-side case red;
#     a repeated name counted twice: the one-name-twice case red;
#     no specimen step: the session case and cli_asks_which_specimen red;
#     the record not keeping the specimen, or reopening ignoring it: the
#       session case red;
#     the window listing a repeated name twice, or hiding the specimen
#       list: the walkthrough case red.

# NEGATIVE CHECKS, 2026-11-15, the rename from TenForge to TenSense:
#   - a_record_written_under_the_old_name_tenforge_still_opens and
#     a_profile_written_under_the_old_name_tenforge_still_loads: written
#     first, seen red after the rename with only the new names read
#     (with them, a_user_profile_is_labelled_as_not_shipped and
#     a_profile_naming_the_wrong_primitive went red, since
#     tests/fixtures/profiles/ keep the old name on purpose).
#   - a_manifest_of_another_format_is_still_refused and
#     the_shipped_profiles_say_tensense: guards, green before the fix.
#   Then the prefix (tf to ts, manifest.tfrec to manifest.tsrec):
#   - a_record_saved_before_the_rename_with_manifest_tfrec_still_opens:
#     written first, red (no manifest found; files could not be added).
#   - paraview_opens_a_record_and_refuses_a_changed_one, the old-record
#     copy: added after the reader took both extensions; with "tfrec"
#     taken out again it went red ("No reader found"), and green restored.
#   (The ParaView record reader and its test were removed on 2026-12-16;
#   see the block below.)

# NEGATIVE CHECKS, 2026-12-16, the curve as CSV (exports-v1 section 3a):
#   - test_exports' four curve CSV cases and cli_writes_the_curve_as_csv:
#     written first, red against a stub that wrote nothing (4 of 4) and
#     against a ts-analyse without --curve-csv.
#   - main_window_walkthrough: red before the menu item existed.
#   Then each part broken in turn, and put back:
#   - not-a-number written as "0": red, a_sample_with_no_stress_or_strain_
#     is_an_empty_cell_and_keeps_its_row.
#   - a row dropped where stress or strain is not finite: red, the same case
#     (the row count).
#   - the machine's time never written: red, the_curve_csv_holds_every_
#     sample_in_si_and_for_plotting. Always written: red, the_curve_csv_has_
#     no_time_column_when_the_machine_gave_none.
#   - the "TenSense" provenance line removed: red, the_curve_csv_says_where_
#     it_came_from_and_what_was_found.
#   - the SI columns at 8 digits instead of round-trip: red, both the SI
#     case (exact read-back) and the empty-cell case.
# NEGATIVE CHECKS, 2026-12-16, the CSV style as a preference (File > Options):
#   - test_exports' four style cases, test_preferences (6 of 7; the no-file
#     case passes against a stub, which is its point), the two CLI style
#     cases and the walkthrough's three Options cases: written first, red.
#     (The first run of the semicolon case also caught a real fault: the
#     "# " description used semicolons, which split it across cells.)
#   Then each part broken in turn, and put back:
#   - the comma between columns left on offer with a decimal comma, the
#     export ignoring the preference, a damaged file not said on screen:
#     each red, main_window_walkthrough.
#   - a newer preferences version accepted, the separator and decimal
#     swapped on load: each red, preferences_kept_between_sessions.
#   - the decimal comma not written, a comma always between columns: each
#     red, exports_for_freecad_calculix_and_vtk.
# The ParaView record reader (tools/paraview/) and its flatpak test,
# paraview_opens_a_record_and_refuses_a_changed_one, were removed the same
# day (David): nobody opens testing-machine data in ParaView. The curve's
# .vtp stays, read back with VTK in exports_for_freecad_calculix_and_vtk.

# --- The engine stands alone ------------------------------------------------
# Every public header of ts_analysis, included into one translation unit and
# compiled with ONLY ts_analysis's own include path and link line: Eigen, no
# Qt, no VTK. A header that reaches for Qt fails to compile here, which the
# configure-time guard in src/CMakeLists.txt cannot see.
file(GLOB TS_ANALYSIS_HEADERS CONFIGURE_DEPENDS
     ${CMAKE_SOURCE_DIR}/src/analysis/*.h)
set(ts_headers_tu "${CMAKE_CURRENT_BINARY_DIR}/analysis_headers_tu.cpp")
set(ts_headers_body "// Generated: every ts_analysis header, nothing else.\n")
foreach(h IN LISTS TS_ANALYSIS_HEADERS)
    string(APPEND ts_headers_body "#include \"${h}\"\n")
endforeach()
string(APPEND ts_headers_body
    "#include <cstdio>\n"
    "int main() { const char *v = ts::analysis::version();\n"
    "  if (!v || !*v) { std::puts(\"empty engine version\"); return 1; }\n"
    "  std::printf(\"ts_analysis %s, built with no Qt\\n\", v); return 0; }\n")
file(GENERATE OUTPUT ${ts_headers_tu} CONTENT "${ts_headers_body}")
add_executable(test_analysis_stands_alone ${ts_headers_tu})
target_link_libraries(test_analysis_stands_alone PRIVATE ts_analysis)
add_test(NAME analysis_headers_compile_without_qt
         COMMAND test_analysis_stands_alone)

# --- The engine's primitives and the tension model ---------------------------
# Built with ts_analysis's own dependencies only (tests/check.h, no Qt), so
# the engine's tests prove it stands alone too.
add_executable(test_primitives test_primitives.cpp)
target_link_libraries(test_primitives PRIVATE ts_analysis)
add_test(NAME engine_primitives COMMAND test_primitives)

add_executable(test_statistics test_statistics.cpp)
target_link_libraries(test_statistics PRIVATE ts_analysis)
add_test(NAME engine_statistics_and_energy COMMAND test_statistics)

add_executable(test_tension_synthetic test_tension_synthetic.cpp)
target_link_libraries(test_tension_synthetic PRIVATE ts_analysis)
target_compile_definitions(test_tension_synthetic PRIVATE
    TS_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME tension_on_synthetic_curves COMMAND test_tension_synthetic)

add_executable(test_curve test_curve.cpp)
target_link_libraries(test_curve PRIVATE ts_analysis)
target_compile_definitions(test_curve PRIVATE
    TS_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME compression_and_bending_models COMMAND test_curve)

# --- Reading machine exports (ts_core) ---------------------------------------
add_executable(test_import test_import.cpp)
target_link_libraries(test_import PRIVATE ts_core)
target_compile_definitions(test_import PRIVATE
    TS_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME import_machine_exports COMMAND test_import)

# --- Profiles in, results documents out (ts_core) ----------------------------
add_executable(test_profiles_results test_profiles_results.cpp)
target_link_libraries(test_profiles_results PRIVATE ts_core)
target_compile_definitions(test_profiles_results PRIVATE
    TS_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME profiles_and_results_documents COMMAND test_profiles_results)

# --- The specimen and the test record (ts_core) ------------------------------
add_executable(test_specimen test_specimen.cpp)
target_link_libraries(test_specimen PRIVATE ts_core)
add_test(NAME specimen_geometry_and_json COMMAND test_specimen)

add_executable(test_record test_record.cpp)
target_link_libraries(test_record PRIVATE ts_core)
target_compile_definitions(test_record PRIVATE
    TS_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME test_record_written_and_opened COMMAND test_record)

# --- What the chart shows besides the curve (ts_core) -----------------------
add_executable(test_annotations test_annotations.cpp)
target_link_libraries(test_annotations PRIVATE ts_core)
target_compile_definitions(test_annotations PRIVATE
    TS_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME chart_regions_labels_notes_and_modulus_window COMMAND test_annotations)

# --- Exports for FreeCAD, CalculiX, VTK and CSV (ts_core) --------------------
# The .vtp is read back with VTK's XML reader, as GridForge and PyVista do.
add_executable(test_exports test_exports.cpp)
target_link_libraries(test_exports PRIVATE ts_core VTK::IOXML VTK::CommonDataModel)
target_compile_definitions(test_exports PRIVATE
    TS_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME exports_for_freecad_calculix_and_vtk COMMAND test_exports)

# --- Preferences: how exports are written, kept between sessions ------------
add_executable(test_preferences test_preferences.cpp)
target_link_libraries(test_preferences PRIVATE ts_core)
add_test(NAME preferences_kept_between_sessions COMMAND test_preferences)

# --- Reference curves from PlotTracer (ts_core) -----------------------------
add_executable(test_references test_references.cpp)
target_link_libraries(test_references PRIVATE ts_core)
target_compile_definitions(test_references PRIVATE
    TS_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME reference_curves_from_plottracer COMMAND test_references)

# --- The analysis session behind the window (ts_core) -----------------------
add_executable(test_session test_session.cpp)
target_link_libraries(test_session PRIVATE ts_core)
target_compile_definitions(test_session PRIVATE
    TS_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME analysis_session_guides_and_analyses COMMAND test_session)

add_executable(test_report test_report.cpp)
target_link_libraries(test_report PRIVATE ts_core)
target_compile_definitions(test_report PRIVATE
    TS_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME report_carries_results_conformity_and_provenance COMMAND test_report)

# --- Validation: NPL TENSTAND (Phase 1 exit criterion) -----------------------
# The 15 Premium Quality files carry no licence statement, so they are not
# committed: a setup test fetches them into the build tree (or the cache
# directory below), pinned by SHA-256. The agreed values are facts from
# NPL's public report and are committed (tests/validation/).
option(TS_VALIDATION_DOWNLOADS "Fetch validation datasets that cannot be committed" ON)
set(TS_VALIDATION_CACHE "${CMAKE_BINARY_DIR}/validation-data" CACHE PATH
    "Where fetched validation datasets are kept between builds")
add_executable(validate_tenstand validate_tenstand.cpp)
target_link_libraries(validate_tenstand PRIVATE ts_core)
if(TS_VALIDATION_DOWNLOADS)
    file(READ ${CMAKE_CURRENT_SOURCE_DIR}/validation/tenstand-agreed.json ts_tenstand_json)
    string(JSON ts_tenstand_url GET "${ts_tenstand_json}" data url)
    string(JSON ts_tenstand_sha GET "${ts_tenstand_json}" data sha256)
    add_test(NAME fetch_tenstand
             COMMAND ${CMAKE_COMMAND} -DURL=${ts_tenstand_url} -DSHA256=${ts_tenstand_sha}
                     -DDEST=${TS_VALIDATION_CACHE}/tenstand
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/validation/fetch.cmake)
    set_tests_properties(fetch_tenstand PROPERTIES FIXTURES_SETUP tenstand)
    add_test(NAME tenstand_within_en10002_annex_a5
             COMMAND validate_tenstand
                     ${CMAKE_CURRENT_SOURCE_DIR}/validation/tenstand-agreed.json
                     ${TS_VALIDATION_CACHE}/tenstand/data
                     ${CMAKE_BINARY_DIR}/tenstand-report.md)
    set_tests_properties(tenstand_within_en10002_annex_a5 PROPERTIES FIXTURES_REQUIRED tenstand)
else()
    message(STATUS "TS_VALIDATION_DOWNLOADS is OFF: the TENSTAND validation is not run")
endif()

# --- Validation: TU Braunschweig ISO 14125 (Phase 3 exit criterion) ---------
# CC BY 4.0, so it could be committed, but the 25 exports are 7.3 MB: they
# are fetched like TENSTAND (the archive pinned by SHA-256), and one file is
# committed as the importer's fixture for testXpert's dialect. testXpert's
# own results for each specimen are committed as transcribed facts.
add_executable(validate_braunschweig_14125 validate_braunschweig_14125.cpp)
target_link_libraries(validate_braunschweig_14125 PRIVATE ts_core)
if(TS_VALIDATION_DOWNLOADS)
    file(READ ${CMAKE_CURRENT_SOURCE_DIR}/validation/braunschweig-14125-agreed.json ts_bs_json)
    string(JSON ts_bs_url GET "${ts_bs_json}" data url)
    string(JSON ts_bs_sha GET "${ts_bs_json}" data sha256)
    add_test(NAME fetch_braunschweig_14125
             COMMAND ${CMAKE_COMMAND} -DURL=${ts_bs_url} -DSHA256=${ts_bs_sha}
                     -DDEST=${TS_VALIDATION_CACHE}/braunschweig-14125
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/validation/fetch.cmake)
    set_tests_properties(fetch_braunschweig_14125 PROPERTIES FIXTURES_SETUP braunschweig)
    add_test(NAME braunschweig_14125_agrees_with_testxpert
             COMMAND validate_braunschweig_14125
                     ${CMAKE_CURRENT_SOURCE_DIR}/validation/braunschweig-14125-agreed.json
                     ${TS_VALIDATION_CACHE}/braunschweig-14125/data
                     ${CMAKE_BINARY_DIR}/braunschweig-14125-report.md)
    set_tests_properties(braunschweig_14125_agrees_with_testxpert PROPERTIES
        FIXTURES_REQUIRED braunschweig)
endif()

# --- The PMD JSON-LD names only what the released ontologies define --------
# PMDco 3.1.2 and TTO 3.0.0 (CC BY 4.0), fetched as released, pinned by
# SHA-256; a generated export's every class and property must be in them.
find_package(Python3 COMPONENTS Interpreter)
if(TS_VALIDATION_DOWNLOADS AND Python3_Interpreter_FOUND)
    set(ts_pmd ${TS_VALIDATION_CACHE}/pmd)
    add_test(NAME fetch_pmd_ontologies
             COMMAND ${CMAKE_COMMAND}
                     -DURL=https://raw.githubusercontent.com/materialdigital/core-ontology/v3.1.2/pmdco-full.ttl
                     -DSHA256=bd5093e354c553b0fcca264c78d7048660ccd443637e1933cd7b6cffe779a862
                     -DDEST=${ts_pmd}/pmdco-3.1.2-full.ttl
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/validation/fetch_file.cmake)
    add_test(NAME fetch_tto_ontology
             COMMAND ${CMAKE_COMMAND}
                     -DURL=https://raw.githubusercontent.com/materialdigital/tensile-test-ontology/v3.0.0/tto-full.ttl
                     -DSHA256=27fb9a790fca56c472ce65da1053438101145e765e7c75076d549bb1852d28ae
                     -DDEST=${ts_pmd}/tto-3.0.0-full.ttl
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/validation/fetch_file.cmake)
    set_tests_properties(fetch_pmd_ontologies fetch_tto_ontology PROPERTIES FIXTURES_SETUP pmd)
    add_test(NAME pmd_export_writes_pmd_jsonld
             COMMAND ts-analyse --profile iso-6892-1-2019 --area "120.64 mm2"
                     --gauge-length "50 mm" --pmd ${CMAKE_BINARY_DIR}/pmd-export.jsonld
                     ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/synthetic/discontinuous.csv)
    set_tests_properties(pmd_export_writes_pmd_jsonld PROPERTIES FIXTURES_SETUP pmd_export)
    add_test(NAME pmd_jsonld_uses_only_terms_of_the_released_ontologies
             COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/validation/check_pmd_iris.py
                     ${CMAKE_BINARY_DIR}/pmd-export.jsonld
                     ${ts_pmd}/pmdco-3.1.2-full.ttl ${ts_pmd}/tto-3.0.0-full.ttl)
    set_tests_properties(pmd_jsonld_uses_only_terms_of_the_released_ontologies
                         PROPERTIES FIXTURES_REQUIRED "pmd;pmd_export")
endif()

# --- Validation: BAM S355 (committed, CC BY 4.0) -----------------------------
add_executable(validate_bam_s355 validate_bam_s355.cpp)
target_link_libraries(validate_bam_s355 PRIVATE ts_core)
target_compile_definitions(validate_bam_s355 PRIVATE
    TS_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME bam_s355_matches_reported_results COMMAND validate_bam_s355)

# --- FreeCAD and CalculiX take TenSense's exports (Phase 4 exit) -------------
# Runs only where FreeCAD's flatpak is installed (not in CI): an external
# program cannot be a dependency of the suite, but where it is present the
# check is real, end to end.
find_program(TS_FLATPAK flatpak)
set(ts_have_freecad FALSE)
if(TS_FLATPAK)
    execute_process(COMMAND ${TS_FLATPAK} info org.freecad.FreeCAD
                    RESULT_VARIABLE ts_fc_rc OUTPUT_QUIET ERROR_QUIET)
    if(ts_fc_rc EQUAL 0)
        set(ts_have_freecad TRUE)
    endif()
endif()
if(ts_have_freecad)
    add_test(NAME freecad_loads_the_card_and_calculix_runs_the_yield_points
             COMMAND ${CMAKE_COMMAND}
                     -DTS_ANALYSE=$<TARGET_FILE:ts-analyse>
                     -DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/synthetic/ro-continuous.csv
                     -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/freecad/check_exports.py
                     -DWORK=${CMAKE_BINARY_DIR}/freecad-check
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/freecad/run_check.cmake)
    set_tests_properties(freecad_loads_the_card_and_calculix_runs_the_yield_points
                         PROPERTIES TIMEOUT 900)
else()
    message(STATUS "FreeCAD (flatpak org.freecad.FreeCAD) not found: the FreeCAD and "
                   "CalculiX export check is not run")
endif()

# --- The command line says what it is and what it cannot do yet -------------
add_test(NAME cli_reports_its_version
         COMMAND ts-analyse --version)
set_tests_properties(cli_reports_its_version PROPERTIES
    PASS_REGULAR_EXPRESSION "^ts-analyse ${PROJECT_VERSION}")

# The window's program answers --version with no display (packaging needs it).
add_test(NAME gui_reports_its_version_without_a_display COMMAND TenSense --version)
set_tests_properties(gui_reports_its_version_without_a_display PROPERTIES
    PASS_REGULAR_EXPRESSION "^TenSense ${PROJECT_VERSION} \\(build "
    ENVIRONMENT "DISPLAY=;WAYLAND_DISPLAY=;QT_QPA_PLATFORM=")

# The analysis from the command line, on a committed synthetic curve with a
# known answer (Rp0.2 = 300 MPa exactly, Rm = 500 MPa).
set(TS_SYN ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/synthetic)
add_test(NAME cli_analyses_a_file_with_a_shipped_profile
         COMMAND ts-analyse --profile iso-6892-1-2019 --area "78.54 mm2"
                 --gauge-length "50 mm" ${TS_SYN}/ro-continuous.csv)
set_tests_properties(cli_analyses_a_file_with_a_shipped_profile PROPERTIES
    PASS_REGULAR_EXPRESSION "Rp0\\.2 +300 MPa .*Rm +500 MPa")

# Conformity is said on screen, not only in the file (tenet 9).
add_test(NAME cli_says_the_results_are_aligned_not_to_standard
         COMMAND ts-analyse --profile iso-6892-1-2019 --area "78.54 mm2"
                 --gauge-length "50 mm" ${TS_SYN}/ro-continuous.csv)
set_tests_properties(cli_says_the_results_are_aligned_not_to_standard PROPERTIES
    PASS_REGULAR_EXPRESSION "Conformity: ALIGNED.*force calibration")

add_test(NAME cli_writes_results_json_to_standard_output
         COMMAND ts-analyse --profile iso-527-1-2019 --area "40 mm2"
                 --gauge-length "75 mm" --json - ${TS_SYN}/polymer.csv)
set_tests_properties(cli_writes_results_json_to_standard_output PROPERTIES
    PASS_REGULAR_EXPRESSION "\"format\": \"tensense-results\".*\"id\": \"Et\"")

# The analysed curve as CSV (exports-v1 section 3a), on standard output: the
# provenance lines, then the header with the machine's time, then samples.
add_test(NAME cli_writes_the_curve_as_csv
         COMMAND ts-analyse --profile iso-6892-1-2019 --area "78.54 mm2" --gauge-length "50 mm"
                 --curve-csv - ${TS_SYN}/ro-continuous.csv)
set_tests_properties(cli_writes_the_curve_as_csv PROPERTIES
    PASS_REGULAR_EXPRESSION "^# TenSense [^\n]*ro-continuous\.csv.*\nstrain,stress_Pa,force_N,strain_percent,stress_MPa,t_source_s\n0,0,0,0,0,0\n"
    FAIL_REGULAR_EXPRESSION "Profile:  ")

# The CSV style from the command line (exports-v1 section 3a): the window's
# preference is not read here, so a script writes the same file on every
# machine. A comma for both is refused, and says why.
add_test(NAME cli_writes_the_curve_csv_with_semicolons_and_decimal_commas
         COMMAND ts-analyse --profile iso-6892-1-2019 --area "78.54 mm2" --gauge-length "50 mm"
                 --csv-separator semicolon --csv-decimal comma
                 --curve-csv - ${TS_SYN}/ro-continuous.csv)
set_tests_properties(cli_writes_the_curve_csv_with_semicolons_and_decimal_commas PROPERTIES
    PASS_REGULAR_EXPRESSION "\nstrain;stress_Pa;force_N;strain_percent;stress_MPa;t_source_s\n0;0;0;0;0;0\n2,4999999999999998e-06;499999,99999999994;39,269999999999996;0,00025;0,5;0,05\n")
add_test(NAME cli_refuses_a_comma_for_decimals_and_columns
         COMMAND ts-analyse --profile iso-6892-1-2019 --area "78.54 mm2" --gauge-length "50 mm"
                 --csv-decimal comma --curve-csv - ${TS_SYN}/ro-continuous.csv)
set_tests_properties(cli_refuses_a_comma_for_decimals_and_columns PROPERTIES
    PASS_REGULAR_EXPRESSION "semicolon or a tab between columns")
add_test(NAME cli_refuses_a_comma_for_decimals_and_columns_exits_non_zero
         COMMAND ts-analyse --profile iso-6892-1-2019 --area "78.54 mm2" --gauge-length "50 mm"
                 --csv-decimal comma --curve-csv - ${TS_SYN}/ro-continuous.csv)
set_tests_properties(cli_refuses_a_comma_for_decimals_and_columns_exits_non_zero PROPERTIES WILL_FAIL TRUE)

# ts-analyse --record writes a record a reader can open: its manifest lists
# the curve as .vtp.
add_test(NAME cli_saves_a_record
         COMMAND ${CMAKE_COMMAND} -E rm -rf ${CMAKE_BINARY_DIR}/cli-record)
add_test(NAME cli_saves_a_record_with_its_curve
         COMMAND ts-analyse --profile iso-6892-1-2019 --area "78.54 mm2" --gauge-length "50 mm"
                 --record ${CMAKE_BINARY_DIR}/cli-record ${TS_SYN}/ro-continuous.csv)
add_test(NAME cli_record_manifest_lists_the_curve
         COMMAND ${CMAKE_COMMAND} -E cat ${CMAKE_BINARY_DIR}/cli-record/manifest.tsrec)
set_tests_properties(cli_saves_a_record PROPERTIES FIXTURES_SETUP cli_record_clean)
set_tests_properties(cli_saves_a_record_with_its_curve PROPERTIES
    FIXTURES_REQUIRED cli_record_clean FIXTURES_SETUP cli_record)
set_tests_properties(cli_record_manifest_lists_the_curve PROPERTIES
    FIXTURES_REQUIRED cli_record PASS_REGULAR_EXPRESSION "results/curve\\.vtp")

# The machine's own time travels into the record (test record spec, section
# 4, t_source_s): found by its name, or chosen, or turned off with "none".
add_test(NAME cli_record_keeps_the_machines_time
         COMMAND ${CMAKE_COMMAND} -E cat ${CMAKE_BINARY_DIR}/cli-record/test.json)
set_tests_properties(cli_record_keeps_the_machines_time PROPERTIES
    FIXTURES_REQUIRED cli_record PASS_REGULAR_EXPRESSION "\"time_column\": \"time_s\"")
add_test(NAME cli_record_without_time_clean
         COMMAND ${CMAKE_COMMAND} -E rm -rf ${CMAKE_BINARY_DIR}/cli-record-no-time)
add_test(NAME cli_saves_a_record_with_no_time_column
         COMMAND ts-analyse --profile iso-6892-1-2019 --area "78.54 mm2" --gauge-length "50 mm"
                 --time none --record ${CMAKE_BINARY_DIR}/cli-record-no-time
                 ${TS_SYN}/ro-continuous.csv)
add_test(NAME cli_record_with_no_time_column_says_none
         COMMAND ${CMAKE_COMMAND} -E cat ${CMAKE_BINARY_DIR}/cli-record-no-time/test.json)
set_tests_properties(cli_record_without_time_clean PROPERTIES FIXTURES_SETUP cli_no_time_clean)
set_tests_properties(cli_saves_a_record_with_no_time_column PROPERTIES
    FIXTURES_REQUIRED cli_no_time_clean FIXTURES_SETUP cli_no_time)
set_tests_properties(cli_record_with_no_time_column_says_none PROPERTIES
    FIXTURES_REQUIRED cli_no_time PASS_REGULAR_EXPRESSION "\"timestamps\": \"none\""
    FAIL_REGULAR_EXPRESSION "time_column")
add_test(NAME cli_names_a_time_column_that_is_not_in_the_file
         COMMAND ts-analyse --profile iso-6892-1-2019 --area "78.54 mm2" --gauge-length "50 mm"
                 --time Clock ${TS_SYN}/ro-continuous.csv)
set_tests_properties(cli_names_a_time_column_that_is_not_in_the_file PROPERTIES
    PASS_REGULAR_EXPRESSION "time column \"Clock\" is not in the file")

# PASS_REGULAR_EXPRESSION ignores the exit code, so each refusal is checked
# twice: once for what it says, once (WILL_FAIL) that it exits non-zero.
add_test(NAME cli_without_a_profile_says_which_exist
         COMMAND ts-analyse ${TS_SYN}/polymer.csv)
set_tests_properties(cli_without_a_profile_says_which_exist PROPERTIES
    PASS_REGULAR_EXPRESSION "--profile.*iso-527-1-2019")
add_test(NAME cli_without_a_profile_exits_non_zero
         COMMAND ts-analyse ${TS_SYN}/polymer.csv)
set_tests_properties(cli_without_a_profile_exits_non_zero PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli_without_an_area_names_what_is_missing
         COMMAND ts-analyse --profile iso-527-1-2019 ${TS_SYN}/polymer.csv)
set_tests_properties(cli_without_an_area_names_what_is_missing PROPERTIES
    PASS_REGULAR_EXPRESSION "give --area, or --width and --thickness")
add_test(NAME cli_without_an_area_exits_non_zero
         COMMAND ts-analyse --profile iso-527-1-2019 ${TS_SYN}/polymer.csv)
set_tests_properties(cli_without_an_area_exits_non_zero PROPERTIES WILL_FAIL TRUE)
set(TS_SBS ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/shimadzu/trapezium-side-by-side.csv)
add_test(NAME cli_asks_which_specimen_of_several_in_a_file
         COMMAND ts-analyse --profile iso-527-1-2019 --area "20.4 mm2" ${TS_SBS})
set_tests_properties(cli_asks_which_specimen_of_several_in_a_file PROPERTIES
    PASS_REGULAR_EXPRESSION "give --specimen: .*1- 1, 1- 2, 1- 3")
add_test(NAME cli_analyses_the_named_specimen_of_several
         COMMAND ts-analyse --profile iso-527-1-2019 --area "20.4 mm2" --specimen "1- 3"
                 --extension Strain --json - ${TS_SBS})
set_tests_properties(cli_analyses_the_named_specimen_of_several PROPERTIES
    PASS_REGULAR_EXPRESSION "\"specimen_in_file\": \"1- 3\"")

# --- Walkthrough: the real window -------------------------------------------
add_executable(test_main_window_walkthrough test_main_window_walkthrough.cpp)
target_link_libraries(test_main_window_walkthrough PRIVATE ts_gui Qt6::Test)
target_compile_definitions(test_main_window_walkthrough PRIVATE
    TS_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
vtk_module_autoinit(TARGETS test_main_window_walkthrough MODULES ${VTK_LIBRARIES})

# HEADLESS BY CONSTRUCTION, not by how the suite is invoked (SurView's
# lesson): the test shows a real window, so it carries its own private X
# server. It cannot run offscreen: QT_QPA_PLATFORM=offscreen crashes VTK's
# OpenGL widget. -a picks a free display; 24-bit because xvfb-run's default
# depth is too shallow for the GL context.
option(TS_TESTS_HEADLESS
       "Run the walkthrough tests on a private X server instead of your desktop" ON)
find_program(TS_XVFB_RUN xvfb-run)
if(TS_TESTS_HEADLESS AND TS_XVFB_RUN)
    add_test(NAME main_window_walkthrough
             COMMAND ${TS_XVFB_RUN} -a -s "-screen 0 1600x1000x24"
                     $<TARGET_FILE:test_main_window_walkthrough>)
else()
    if(TS_TESTS_HEADLESS)
        message(WARNING "xvfb-run not found: the walkthrough tests will open "
                        "windows on the current display. Install xvfb.")
    endif()
    add_test(NAME main_window_walkthrough COMMAND test_main_window_walkthrough)
endif()
# Software GL, so the result does not depend on this machine's graphics card
# (and never touches it); WAYLAND_DISPLAY cleared so Qt uses the X server
# above rather than reaching past it to a compositor.
# A file dialog nobody answers would wait for ever: the timeout ends it.
set_tests_properties(main_window_walkthrough PROPERTIES TIMEOUT 120
    ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;QT_QPA_PLATFORM=xcb;WAYLAND_DISPLAY=;TS_WALKTHROUGH_XVFB=1")
# The test binary also puts itself under xvfb-run when started any other
# way (ensureHeadless() in the test), so a direct run never reaches the
# desktop either.
