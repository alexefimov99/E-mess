#include <gtest/gtest.h>
#include <QApplication>

int main(int argc, char** argv) {
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }

    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    // The main window runs a network thread, and fork() of a multithreaded process is unsafe
    GTEST_FLAG_SET(death_test_style, "threadsafe");

    return RUN_ALL_TESTS();
}
