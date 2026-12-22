#include <gtest/gtest.h>
#include "../../src/core/settings/settings.h"

#include <fstream>

#include <QLocale>

class SettingsTest : public ::testing::Test {
public:
    MainSettings main_settings;

protected:
    void SetUp() override {
        QLocale::setDefault(QLocale(QLocale::English));
        main_settings = MainSettings();
        main_settings.resetToDefaults();
    }

    void TearDown() override {
        QLocale::setDefault(QLocale::system());
    }
};

TEST_F(SettingsTest, DefaultLanguage_FollowsLocale) {
    QLocale::setDefault(QLocale(QLocale::Russian));
    main_settings.resetToDefaults();

    EXPECT_EQ(main_settings.getValue("Language").toString(), "ru");
}

TEST_F(SettingsTest, DefaultLanguage_IsEnglish_ForUnsupportedLanguage) {
    QLocale::setDefault(QLocale(QLocale::German));
    main_settings.resetToDefaults();

    EXPECT_EQ(main_settings.getValue("Language").toString(), "en");
}

TEST_F(SettingsTest, GetValue_ReturnsCorrectValue) {
    EXPECT_EQ(main_settings.getValue("Theme").toString(), "default");
    EXPECT_EQ(main_settings.getValue("Language").toString(), "en");
    EXPECT_EQ(main_settings.getValue("ChatMemoryLimit").toInt(), 1 * 1024 * 1024);

    EXPECT_EQ(main_settings.getValue("Window.Resolution.Width").toInt(), 1600);
    EXPECT_EQ(main_settings.getValue("Window.Resolution.Height").toInt(), 900);
    EXPECT_EQ(main_settings.getValue("Sound.Devices.InputDevice").toString(), "default");
    EXPECT_EQ(main_settings.getValue("Sound.Volume.OutputVolume").toInt(), 100);
}

TEST_F(SettingsTest, GetValue_ReturnsDefault_WhenKeyNotFound) {
    QJsonValue defaultVal = "not_found_default";

    EXPECT_EQ(main_settings.getValue("NonExisting.Key", defaultVal), defaultVal);
    EXPECT_EQ(main_settings.getValue("Window.NonExisting", defaultVal), defaultVal);
}


TEST_F(SettingsTest, SetValue_SimpleField) {
    main_settings.setValue("Theme", "dark");
    EXPECT_EQ(main_settings.getValue("Theme").toString(), "dark");
}

TEST_F(SettingsTest, SetValue_NestedField) {
    main_settings.setValue("Window.Resolution.Width", 1920);
    main_settings.setValue("Sound.Volume.OutputVolume", 75);

    EXPECT_EQ(main_settings.getValue("Window.Resolution.Width").toInt(), 1920);
    EXPECT_EQ(main_settings.getValue("Sound.Volume.OutputVolume").toInt(), 75);
}

TEST_F(SettingsTest, SetValue_CreatesIntermediateObjects) {
    main_settings.setValue("NewSection.SubSection.DeepValue", 42);

    EXPECT_EQ(main_settings.getValue("NewSection.SubSection.DeepValue").toInt(), 42);
    EXPECT_TRUE(main_settings.getValue("NewSection").isObject());
    EXPECT_TRUE(main_settings.getValue("NewSection.SubSection").isObject());
}

TEST_F(SettingsTest, SetValue_OverwritesExistingValue) {
    main_settings.setValue("Window.StartMaximized", true);
    EXPECT_TRUE(main_settings.getValue("Window.StartMaximized").toBool());
}


TEST_F(SettingsTest, MigrateSettings_UpdatesOldVersion) {
    main_settings.setValue("VersionJSON", 0);
    main_settings.setValue("Theme", "old_theme");
    main_settings.setValue("Window.Resolution.Width", 1280);

    main_settings.migrateSettings();

    EXPECT_EQ(main_settings.getValue("VersionJSON").toInt(), main_settings.getCurrentVersion());

    EXPECT_EQ(main_settings.getValue("Theme").toString(), "old_theme");
    EXPECT_EQ(main_settings.getValue("Window.Resolution.Width").toInt(), 1280);
    EXPECT_EQ(main_settings.getValue("Language").toString(), "en");
}

TEST_F(SettingsTest, MigrateSettings_AddsMissingFields) {
    main_settings.setValue("VersionJSON", 0);

    main_settings.migrateSettings();

    EXPECT_EQ(main_settings.getValue("VersionJSON").toInt(), main_settings.getCurrentVersion());
    EXPECT_TRUE(main_settings.getValue("Window").isObject());
    EXPECT_TRUE(main_settings.getValue("Sound").isObject());
    EXPECT_TRUE(main_settings.getValue("Theme").isString());
}

TEST_F(SettingsTest, MigrateSettings_AddsMissingNestedFields) {
    main_settings.setValue("VersionJSON", 0);
    main_settings.setValue("Window", QJsonObject{{"StartMaximized", true}});

    main_settings.migrateSettings();

    EXPECT_TRUE(main_settings.getValue("Window.StartMaximized").toBool());
    EXPECT_EQ(main_settings.getValue("Window.Resolution.Width").toInt(), 1600);
    EXPECT_TRUE(main_settings.getValue("Window.RememberWindowPosition").isBool());
}

TEST_F(SettingsTest, MigrateSettings_RemovesUnknownFields) {
    main_settings.setValue("VersionJSON", 0);
    main_settings.setValue("Obsolete", "value");
    main_settings.setValue("Window.Obsolete", "value");

    main_settings.migrateSettings();

    EXPECT_TRUE(main_settings.getValue("Obsolete").isNull());
    EXPECT_TRUE(main_settings.getValue("Window.Obsolete").isNull());
}

TEST_F(SettingsTest, MigrateSettings_PreservesExistingNestedValues) {
    main_settings.setValue("VersionJSON", 0);
    main_settings.setValue("Window.Resolution.Width", 1366);
    main_settings.setValue("Window.StartMaximized", true);
    main_settings.setValue("Sound.Volume.OutputVolume", 50);

    main_settings.migrateSettings();

    EXPECT_EQ(main_settings.getValue("Window.Resolution.Width").toInt(), 1366);
    EXPECT_TRUE(main_settings.getValue("Window.StartMaximized").toBool());
    EXPECT_EQ(main_settings.getValue("Sound.Volume.OutputVolume").toInt(), 50);

    EXPECT_EQ(main_settings.getValue("Sound.Devices.InputDevice").toString(), "default");
}

TEST_F(SettingsTest, GetValue_ReturnsServerAndProfileDefaults) {
    EXPECT_EQ(main_settings.getValue("Server.Host").toString(), "127.0.0.1");
    EXPECT_EQ(main_settings.getValue("Server.Port").toInt(), 12345);
    EXPECT_TRUE(main_settings.getValue("Profile.Alias").isString());
}

TEST(SettingsMigrationTest, AddsServerAndProfileToVersion1File) {
    const std::filesystem::path dir = std::filesystem::current_path() / "settings_migration_test";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    std::ofstream(dir / "main_settings.json") << R"({"VersionJSON": 1, "Theme": "dark"})";

    MainSettings settings(dir);
    settings.init();

    EXPECT_EQ(settings.getValue("VersionJSON").toInt(), settings.getCurrentVersion());
    EXPECT_EQ(settings.getValue("Theme").toString(), "dark");
    EXPECT_EQ(settings.getValue("Server.Port").toInt(), 12345);
    EXPECT_TRUE(settings.getValue("Profile.Alias").isString());
    std::filesystem::remove_all(dir);
}
