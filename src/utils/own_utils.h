#ifndef OWN_UTILS_H
#define OWN_UTILS_H

#include <chrono>
#include <filesystem>
#include <string_view>

#include <QWidget>


namespace Utils {
    void closeWindow();
    void exitFromApp();

    void showSidebars(const QWidget* main_widget);
    void hideSidebars(const QWidget* main_widget);

    std::filesystem::path getPath(const std::string_view& dir);
} // namespace Utils

namespace TimeUtils {
    enum class Format {
        TIME,       // 15:04:05
        DATE_TIME,  // 2026-11-28 15:04:05
        FILE_NAME   // 2026-11-28_15-04-05, valid on any file system
    };

    std::string timestampToString(const std::chrono::system_clock::time_point& curr_timestamp,
                                  Format format = Format::TIME);

    std::chrono::system_clock::time_point now();
    std::string nowStr(Format format = Format::TIME);
} // namespace TimeUtils

#endif // OWN_UTILS_H
