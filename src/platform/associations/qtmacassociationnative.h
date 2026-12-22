#pragma once
#include <QString>

// Objective-C++ boundary contains no upstream MyWindows BOOL typedef.
struct QtMacAssociationState {
    QString type;
    QString bundle;
    QString path;
};
QString QtMacOwnBundlePath();
QString QtMacOwnBundleIdentifier();
QString QtMacCurrentUserName();
bool QtMacCanSetAssociation();
long QtMacReadAssociation(const QString &extension, QtMacAssociationState &state);
QString QtMacReplacementApplication(const QString &typeIdentifier, const QString &previousPath);
long QtMacSetAssociation(const QString &extension, const QString &applicationPath);
