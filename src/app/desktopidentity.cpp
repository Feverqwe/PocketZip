#include "app/desktopidentity.h"

#include <QResource>

QIcon PocketZipIcon() {
    static const bool initialized = [] {
        Q_INIT_RESOURCE(pocketzip_app_icon);
        return true;
    }();
    Q_UNUSED(initialized)
    return QIcon(QStringLiteral(":/pocketzip/pocketzip.png"));
}
