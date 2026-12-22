#include "own_utils.h"

#include <ctime>
#include <iomanip>
#include <sstream>
#include <QApplication>
#include <QDir>

#include "../ui/sidebar/sidebar.h"
#include "../utils/logger.h"


static std::shared_ptr<Logger> logger = Logger::getInstance();

QList<Sidebar*> findAllSidebars(const QWidget* widget) {
    QList<Sidebar*> sidebars = widget->findChildren<Sidebar*>();
    return sidebars;
}

namespace Utils {
    void closeWindow() {
        // TODO: Close the application window
        exitFromApp();
    }

    void exitFromApp() {
        logger->info("Exit from app");
        // TODO: Quit from the application
        exit(0);
    }

    void showSidebars(const QWidget* main_widget) {
        for (Sidebar* sidebar : findAllSidebars(main_widget)) {
            sidebar->show();
        }
    }

    void hideSidebars(const QWidget* main_widget) {
        for (Sidebar* sidebar : findAllSidebars(main_widget)) {
            sidebar->hide();
        }
    }

    std::filesystem::path getPath(const std::string_view& dir) {
        std::filesystem::path curr_path;
        try {
            curr_path = std::filesystem::current_path() / dir;
        } catch(const std::filesystem::filesystem_error& err) {
            logger->warning("Can't take path to application. Check rights");
            curr_path = std::filesystem::path(QDir::homePath().toStdU16String()) / dir;
        }

        return curr_path;
    }
} // namespace Utils

namespace TimeUtils {
    static const char* formatPattern(const Format format) {
        switch (format) {
        case Format::DATE_TIME:
            return "%Y-%m-%d %H:%M:%S";
        case Format::FILE_NAME:
            return "%Y-%m-%d_%H-%M-%S";
        case Format::TIME:
        default:
            return "%H:%M:%S";
        }
    }

    std::string timestampToString(const std::chrono::system_clock::time_point& curr_timestamp,
                                  const Format format) {
        std::time_t time = std::chrono::system_clock::to_time_t(curr_timestamp);

        std::tm tm;
#ifdef _WIN32
        localtime_s(&tm, &time);
#else
        localtime_r(&time, &tm);
#endif

        std::ostringstream oss;
        oss << std::put_time(&tm, formatPattern(format));

        return oss.str();
    }

    std::chrono::system_clock::time_point now() {
        return std::chrono::system_clock::now();
    }

    std::string nowStr(const Format format) {
        return timestampToString(now(), format);
    }

} // namespace TimeUtils
