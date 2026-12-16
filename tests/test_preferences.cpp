// Preferences: kept between sessions in one JSON file, never touching an
// analysis or a record. Every case points the file into a temporary folder;
// none touches the real one.

#include "core/Preferences.h"
#include "check.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

using namespace ts::core;

namespace {

void writeText(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(bytes);
}

} // namespace

TS_CASE(with_no_file_the_preferences_are_tensenses_own)
{
    QTemporaryDir dir;
    setPreferencesPathForTesting(dir.filePath("preferences.json"));
    const LoadedPreferences l = loadPreferences();
    TS_CHECK(l.problem.isEmpty());
    TS_CHECK(l.preferences.csv.separator == ',');
    TS_CHECK(l.preferences.csv.decimal == '.');
}

TS_CASE(saved_preferences_are_read_back_by_the_next_session)
{
    QTemporaryDir dir;
    // In a folder that does not exist yet: the first save makes it.
    const QString path = dir.filePath("config/TenSense/preferences.json");
    setPreferencesPathForTesting(path);
    Preferences p;
    p.csv = {';', ','};
    TS_REQUIRE(savePreferences(p).isEmpty());
    TS_REQUIRE(QFile::exists(path));
    const LoadedPreferences l = loadPreferences();
    TS_CHECK(l.problem.isEmpty());
    TS_CHECK(l.preferences.csv.separator == ';');
    TS_CHECK(l.preferences.csv.decimal == ',');
    // Written in words, so the file can be read and edited by hand.
    QFile f(path);
    TS_REQUIRE(f.open(QIODevice::ReadOnly));
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    TS_CHECK(o.value("format").toString() == "tensense-preferences");
    TS_CHECK(o.value("csv").toObject().value("separator").toString() == "semicolon");
    TS_CHECK(o.value("csv").toObject().value("decimal").toString() == "comma");
    // A tab, the other separator, the same way.
    p.csv = {'\t', '.'};
    TS_REQUIRE(savePreferences(p).isEmpty());
    TS_CHECK(loadPreferences().preferences.csv.separator == '\t');
}

TS_CASE(a_damaged_preferences_file_is_said_and_not_used)
{
    QTemporaryDir dir;
    const QString path = dir.filePath("preferences.json");
    setPreferencesPathForTesting(path);
    writeText(path, "{ not json");
    const LoadedPreferences l = loadPreferences();
    TS_CHECK(l.problem.contains(path));
    TS_CHECK(l.preferences == Preferences{});
}

TS_CASE(a_preferences_file_from_a_newer_tensense_is_said_and_not_used)
{
    QTemporaryDir dir;
    const QString path = dir.filePath("preferences.json");
    setPreferencesPathForTesting(path);
    writeText(path, R"({"format": "tensense-preferences", "version": 2,
                        "csv": {"separator": "semicolon", "decimal": "comma"}})");
    const LoadedPreferences l = loadPreferences();
    TS_CHECK(l.problem.contains("newer"));
    TS_CHECK(l.preferences == Preferences{});
}

TS_CASE(a_comma_for_both_written_by_hand_is_refused_not_used)
{
    QTemporaryDir dir;
    const QString path = dir.filePath("preferences.json");
    setPreferencesPathForTesting(path);
    writeText(path, R"({"format": "tensense-preferences", "version": 1,
                        "csv": {"separator": "comma", "decimal": "comma"}})");
    const LoadedPreferences l = loadPreferences();
    TS_CHECK(!l.problem.isEmpty());
    TS_CHECK(l.preferences == Preferences{});
    // A word TenSense does not know is refused the same way.
    writeText(path, R"({"format": "tensense-preferences", "version": 1,
                        "csv": {"separator": "pipe", "decimal": "point"}})");
    TS_CHECK(loadPreferences().problem.contains("pipe"));
}

TS_CASE(saving_a_refused_style_writes_nothing_and_says_why)
{
    QTemporaryDir dir;
    const QString path = dir.filePath("preferences.json");
    setPreferencesPathForTesting(path);
    Preferences p;
    p.csv = {',', ','};
    TS_CHECK(!savePreferences(p).isEmpty());
    TS_CHECK(!QFile::exists(path));
}

TS_CASE(the_real_preferences_file_is_in_the_users_configuration_folder)
{
    setPreferencesPathForTesting({});
    const QString path = preferencesPath();
    TS_CHECK(path.endsWith("/preferences.json"));
    TS_CHECK(path.contains("TenSense", Qt::CaseInsensitive));
    // Only asked, never written: no case writes the real file.
}

int main() { return ts::test::run(); }
